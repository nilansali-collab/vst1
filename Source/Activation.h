#pragma once

#include "ActivationPublicKey.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <Windows.h>
 #include <bcrypt.h>
#elif defined(__APPLE__)
 #include <CommonCrypto/CommonDigest.h>
 #include <CoreFoundation/CoreFoundation.h>
 #include <IOKit/IOKitLib.h>
 #include <Security/Security.h>
 #include <limits>
#endif

namespace evolune_activation
{
inline constexpr char signingContext[] = "HeavenCode|VstActivator|V1|";

inline std::string toUpper (std::string value)
{
    std::transform (value.begin(), value.end(), value.begin(),
                    [] (unsigned char c) { return (char) std::toupper (c); });
    return value;
}

inline std::string toLower (std::string value)
{
    std::transform (value.begin(), value.end(), value.begin(),
                    [] (unsigned char c) { return (char) std::tolower (c); });
    return value;
}

inline bool normalizeProductId (const std::string& value, std::string& productId)
{
    productId = toLower (value);
    if (productId.empty() || productId.size() > 96)
        return false;

    for (const unsigned char character : productId)
        if (! std::isalnum (character) && character != '.' && character != '-' && character != '_')
            return false;

    return true;
}

#if defined(_WIN32)
inline bool sha256 (const std::string& value, std::array<UCHAR, 32>& digest)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD objectLength = 0;
    ULONG resultLength = 0;
    std::vector<UCHAR> hashObject;
    bool success = false;

    if (BCryptOpenAlgorithmProvider (&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0
        && BCryptGetProperty (algorithm, BCRYPT_OBJECT_LENGTH, (PUCHAR) &objectLength,
                              sizeof (objectLength), &resultLength, 0) >= 0)
    {
        hashObject.resize (objectLength);
        if (BCryptCreateHash (algorithm, &hash, hashObject.data(), objectLength, nullptr, 0, 0) >= 0
            && BCryptHashData (hash, (PUCHAR) value.data(), (ULONG) value.size(), 0) >= 0
            && BCryptFinishHash (hash, digest.data(), (ULONG) digest.size(), 0) >= 0)
            success = true;
    }

    if (hash != nullptr) BCryptDestroyHash (hash);
    if (algorithm != nullptr) BCryptCloseAlgorithmProvider (algorithm, 0);
    return success;
}

inline bool getMachineCopyId (std::string& copyId, std::string& error)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0,
                       KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
    {
        error = "Could not read the Windows machine ID.";
        return false;
    }

    DWORD type = 0, bytes = 0;
    if (RegQueryValueExW (key, L"MachineGuid", nullptr, &type, nullptr, &bytes) != ERROR_SUCCESS
        || type != REG_SZ || bytes < sizeof (wchar_t))
    {
        RegCloseKey (key);
        error = "The Windows machine ID is unavailable.";
        return false;
    }

    std::vector<wchar_t> wideValue (bytes / sizeof (wchar_t) + 1, L'\0');
    const auto queryValue = RegQueryValueExW (key, L"MachineGuid", nullptr, &type,
                                               (BYTE*) wideValue.data(), &bytes);
    RegCloseKey (key);
    if (queryValue != ERROR_SUCCESS)
    {
        error = "Could not read the Windows machine ID.";
        return false;
    }

    std::wstring machineGuid (wideValue.data());
    for (auto& character : machineGuid)
        character = (wchar_t) std::towupper (character);
    if (machineGuid.empty())
    {
        error = "The Windows machine ID is empty.";
        return false;
    }

    const int utf8Length = WideCharToMultiByte (CP_UTF8, 0, machineGuid.data(),
                                                 (int) machineGuid.size(), nullptr, 0, nullptr, nullptr);
    if (utf8Length <= 0)
    {
        error = "Could not encode the Windows machine ID.";
        return false;
    }

    std::string input ("HCPS96|");
    const auto start = input.size();
    input.resize (start + (size_t) utf8Length);
    if (WideCharToMultiByte (CP_UTF8, 0, machineGuid.data(), (int) machineGuid.size(),
                             input.data() + start, utf8Length, nullptr, nullptr) != utf8Length)
    {
        error = "Could not encode the Windows machine ID.";
        return false;
    }

    std::array<UCHAR, 32> digest {};
    if (! sha256 (input, digest))
    {
        error = "Could not create the machine activation ID.";
        return false;
    }

    static constexpr char hex[] = "0123456789ABCDEF";
    copyId.clear();
    copyId.reserve (digest.size() * 2);
    for (const auto byte : digest)
    {
        copyId.push_back (hex[byte >> 4]);
        copyId.push_back (hex[byte & 0x0f]);
    }
    return true;
}

inline bool decodeHex (const std::string& value, std::vector<UCHAR>& bytes)
{
    if (value.empty() || value.size() % 2 != 0)
        return false;

    auto nibble = [] (unsigned char c) -> int
    {
        if (c >= '0' && c <= '9') return c - '0';
        c = (unsigned char) std::toupper (c);
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    bytes.clear();
    bytes.reserve (value.size() / 2);
    for (size_t i = 0; i < value.size(); i += 2)
    {
        const int high = nibble ((unsigned char) value[i]);
        const int low = nibble ((unsigned char) value[i + 1]);
        if (high < 0 || low < 0)
            return false;
        bytes.push_back ((UCHAR) ((high << 4) | low));
    }
    return true;
}

inline bool verifyCode (const std::string& product, const std::string& copyId,
                        const std::string& code, std::string& error)
{
    std::string productId;
    std::vector<UCHAR> copyIdBytes;
    const auto normalizedId = toUpper (copyId);
    if (! normalizeProductId (product, productId)
        || normalizedId.size() != 64 || ! decodeHex (normalizedId, copyIdBytes)
        || copyIdBytes.size() != 32)
    {
        error = "Plugin ID or Copy ID is invalid.";
        return false;
    }

    std::vector<UCHAR> signature;
    if (! decodeHex (code, signature) || signature.size() != 64)
    {
        error = "Invalid activation code.";
        return false;
    }

    std::array<UCHAR, 32> digest {};
    if (! sha256 (std::string (signingContext) + productId + "|" + normalizedId, digest))
    {
        error = "Could not verify the activation code.";
        return false;
    }

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE publicKey = nullptr;
    const auto openStatus = BCryptOpenAlgorithmProvider (&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (openStatus < 0
        || BCryptImportKeyPair (algorithm, nullptr, BCRYPT_ECCPUBLIC_BLOB, &publicKey,
                                (PUCHAR) publicKeyBlob, (ULONG) publicKeyBlobSize, 0) < 0)
    {
        if (publicKey != nullptr) BCryptDestroyKey (publicKey);
        if (algorithm != nullptr) BCryptCloseAlgorithmProvider (algorithm, 0);
        error = "Could not load the activation verification key.";
        return false;
    }

    const auto status = BCryptVerifySignature (publicKey, nullptr, digest.data(), (ULONG) digest.size(),
                                                signature.data(), (ULONG) signature.size(), 0);
    BCryptDestroyKey (publicKey);
    BCryptCloseAlgorithmProvider (algorithm, 0);
    if (status < 0)
    {
        error = "Invalid activation code.";
        return false;
    }
    return true;
}
#elif defined(__APPLE__)
inline bool sha256 (const std::string& value, std::array<std::uint8_t, 32>& digest)
{
    if (value.size() > (size_t) std::numeric_limits<CC_LONG>::max())
        return false;

    return CC_SHA256 (value.data(), (CC_LONG) value.size(), digest.data()) != nullptr;
}

inline bool getMachineCopyId (std::string& copyId, std::string& error)
{
    const auto platformExpert = IOServiceGetMatchingService (
        kIOMasterPortDefault, IOServiceMatching ("IOPlatformExpertDevice"));
    if (platformExpert == IO_OBJECT_NULL)
    {
        error = "Could not read the Mac machine ID.";
        return false;
    }

    const auto uuid = (CFStringRef) IORegistryEntryCreateCFProperty (
        platformExpert, CFSTR ("IOPlatformUUID"), kCFAllocatorDefault, 0);
    IOObjectRelease (platformExpert);
    if (uuid == nullptr || CFGetTypeID (uuid) != CFStringGetTypeID())
    {
        if (uuid != nullptr)
            CFRelease (uuid);
        error = "The Mac machine ID is unavailable.";
        return false;
    }

    char machineUuid[256] {};
    const bool encoded = CFStringGetCString (uuid, machineUuid, sizeof (machineUuid),
                                              kCFStringEncodingUTF8);
    CFRelease (uuid);
    if (! encoded || machineUuid[0] == '\0')
    {
        error = "Could not encode the Mac machine ID.";
        return false;
    }

    std::string input ("HCPS96|");
    input += toUpper (machineUuid);
    std::array<std::uint8_t, 32> digest {};
    if (! sha256 (input, digest))
    {
        error = "Could not create the machine activation ID.";
        return false;
    }

    static constexpr char hex[] = "0123456789ABCDEF";
    copyId.clear();
    copyId.reserve (digest.size() * 2);
    for (const auto byte : digest)
    {
        copyId.push_back (hex[byte >> 4]);
        copyId.push_back (hex[byte & 0x0f]);
    }
    return true;
}

inline bool decodeHex (const std::string& value, std::vector<std::uint8_t>& bytes)
{
    if (value.empty() || value.size() % 2 != 0)
        return false;

    auto nibble = [] (unsigned char c) -> int
    {
        if (c >= '0' && c <= '9') return c - '0';
        c = (unsigned char) std::toupper (c);
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    bytes.clear();
    bytes.reserve (value.size() / 2);
    for (size_t i = 0; i < value.size(); i += 2)
    {
        const int high = nibble ((unsigned char) value[i]);
        const int low = nibble ((unsigned char) value[i + 1]);
        if (high < 0 || low < 0)
            return false;
        bytes.push_back ((std::uint8_t) ((high << 4) | low));
    }
    return true;
}

inline bool verifyCode (const std::string& product, const std::string& copyId,
                        const std::string& code, std::string& error)
{
    std::string productId;
    std::vector<std::uint8_t> copyIdBytes, signature;
    const auto normalizedId = toUpper (copyId);
    if (! normalizeProductId (product, productId)
        || normalizedId.size() != 64 || ! decodeHex (normalizedId, copyIdBytes)
        || copyIdBytes.size() != 32)
    {
        error = "Plugin ID or Copy ID is invalid.";
        return false;
    }

    if (! decodeHex (code, signature) || signature.size() != 64)
    {
        error = "Invalid activation code.";
        return false;
    }

    std::array<std::uint8_t, 32> digest {};
    if (! sha256 (std::string (signingContext) + productId + "|" + normalizedId, digest))
    {
        error = "Could not verify the activation code.";
        return false;
    }

    if (publicKeyBlobSize != 8 + 32 + 32)
    {
        error = "Could not load the activation verification key.";
        return false;
    }

    std::vector<std::uint8_t> publicKeyBytes;
    publicKeyBytes.reserve (65);
    publicKeyBytes.push_back (0x04);
    publicKeyBytes.insert (publicKeyBytes.end(), publicKeyBlob + 8,
                           publicKeyBlob + publicKeyBlobSize);

    std::vector<std::uint8_t> derSignature;
    derSignature.reserve (72);
    std::vector<std::uint8_t> derIntegers;
    const size_t signatureOffsets[] = { 0, 32 };
    for (const auto offset : signatureOffsets)
    {
        size_t start = offset;
        size_t length = 32;
        while (length > 1 && signature[start] == 0)
        {
            ++start;
            --length;
        }

        const bool needsPadding = (signature[start] & 0x80) != 0;
        derIntegers.push_back (0x02);
        derIntegers.push_back ((std::uint8_t) (length + (needsPadding ? 1 : 0)));
        if (needsPadding)
            derIntegers.push_back (0);
        derIntegers.insert (derIntegers.end(), signature.begin() + start,
                            signature.begin() + start + length);
    }
    derSignature.push_back (0x30);
    derSignature.push_back ((std::uint8_t) derIntegers.size());
    derSignature.insert (derSignature.end(), derIntegers.begin(), derIntegers.end());

    int keySizeBits = 256;
    const auto keySize = CFNumberCreate (kCFAllocatorDefault, kCFNumberIntType, &keySizeBits);
    const void* attributeKeys[] = { kSecAttrKeyType, kSecAttrKeyClass, kSecAttrKeySizeInBits };
    const void* attributeValues[] = { kSecAttrKeyTypeECSECPrimeRandom, kSecAttrKeyClassPublic, keySize };
    const auto attributes = keySize != nullptr
        ? CFDictionaryCreate (kCFAllocatorDefault, attributeKeys, attributeValues, 3,
                              &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks)
        : nullptr;
    if (keySize != nullptr)
        CFRelease (keySize);

    const auto keyData = CFDataCreate (kCFAllocatorDefault, publicKeyBytes.data(),
                                       (CFIndex) publicKeyBytes.size());
    if (attributes == nullptr || keyData == nullptr)
    {
        if (attributes != nullptr) CFRelease (attributes);
        if (keyData != nullptr) CFRelease (keyData);
        error = "Could not load the activation verification key.";
        return false;
    }

    CFErrorRef keyError = nullptr;
    const auto publicKey = SecKeyCreateWithData (keyData, attributes, &keyError);
    CFRelease (keyData);
    CFRelease (attributes);
    if (keyError != nullptr)
        CFRelease (keyError);
    if (publicKey == nullptr)
    {
        error = "Could not load the activation verification key.";
        return false;
    }

    const auto digestData = CFDataCreate (kCFAllocatorDefault, digest.data(), (CFIndex) digest.size());
    const auto signatureData = CFDataCreate (kCFAllocatorDefault, derSignature.data(),
                                              (CFIndex) derSignature.size());
    if (digestData == nullptr || signatureData == nullptr)
    {
        if (digestData != nullptr) CFRelease (digestData);
        if (signatureData != nullptr) CFRelease (signatureData);
        CFRelease (publicKey);
        error = "Could not verify the activation code.";
        return false;
    }

    CFErrorRef verificationError = nullptr;
    const bool valid = SecKeyVerifySignature (publicKey,
        kSecKeyAlgorithmECDSASignatureDigestX962SHA256, digestData, signatureData,
        &verificationError);
    if (verificationError != nullptr)
        CFRelease (verificationError);
    CFRelease (signatureData);
    CFRelease (digestData);
    CFRelease (publicKey);

    if (! valid)
    {
        error = "Invalid activation code.";
        return false;
    }
    return true;
}
#else
inline bool getMachineCopyId (std::string&, std::string& error)
{
    error = "Evolune activation is not supported on this platform.";
    return false;
}

inline bool verifyCode (const std::string&, const std::string&, const std::string&, std::string& error)
{
    error = "Evolune activation is not supported on this platform.";
    return false;
}
#endif
}
