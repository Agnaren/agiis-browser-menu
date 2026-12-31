// HTTPS for the internet port, with Windows' own TLS (Schannel) and a certificate made on this PC.
#pragma once
#define SECURITY_WIN32
#include <winsock2.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>
#include <ncrypt.h>
#include <wincrypt.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

class Certificate {
public:
    // Loads the certificate from `file`, or makes one. The private key stays in Windows' key store, not in a file.
    bool load(const std::wstring& file, const std::wstring& keyName) {
        cert_ = read(file, keyName);
        if (!cert_) cert_ = make(file, keyName);
        if (!cert_) return false;
        SCHANNEL_CRED c{};
        c.dwVersion = SCHANNEL_CRED_VERSION;
        c.cCreds = 1;
        c.paCred = &cert_;
        c.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;  // Windows 10 has no TLS 1.3 for servers
        c.dwFlags = SCH_CRED_NO_SYSTEM_MAPPER | SCH_USE_STRONG_CRYPTO;
        return AcquireCredentialsHandleW(nullptr, const_cast<LPWSTR>(UNISP_NAME_W), SECPKG_CRED_INBOUND, nullptr, &c, nullptr, nullptr, &cred, nullptr) == SEC_E_OK;
    }
    CredHandle cred{};

private:
    static bool link(PCCERT_CONTEXT c, const std::wstring& keyName) {
        CRYPT_KEY_PROV_INFO k{};
        k.pwszContainerName = const_cast<LPWSTR>(keyName.c_str());
        k.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
        return CertSetCertificateContextProperty(c, CERT_KEY_PROV_INFO_PROP_ID, 0, &k);
    }
    static PCCERT_CONTEXT read(const std::wstring& file, const std::wstring& keyName) {
        std::ifstream f(file, std::ios::binary);
        const std::vector<char> b((std::istreambuf_iterator<char>(f)), {});
        const auto c = b.empty() ? nullptr : CertCreateCertificateContext(X509_ASN_ENCODING, reinterpret_cast<const BYTE*>(b.data()), DWORD(b.size()));
        if (!c) return nullptr;
        NCRYPT_PROV_HANDLE prov = 0;
        NCRYPT_KEY_HANDLE key = 0;
        const bool ok = !NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0) && !NCryptOpenKey(prov, &key, keyName.c_str(), 0, 0)
            && CertVerifyTimeValidity(nullptr, c->pCertInfo) == 0 && link(c, keyName);
        if (key) NCryptFreeObject(key);
        if (prov) NCryptFreeObject(prov);
        if (ok) return c;
        CertFreeCertificateContext(c);
        return nullptr;
    }
    static PCCERT_CONTEXT make(const std::wstring& file, const std::wstring& keyName) {
        NCRYPT_PROV_HANDLE prov = 0;
        NCRYPT_KEY_HANDLE key = 0;
        if (NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0)) return nullptr;
        PCCERT_CONTEXT cert = nullptr;
        if (!NCryptCreatePersistedKey(prov, &key, BCRYPT_ECDSA_P256_ALGORITHM, keyName.c_str(), 0, NCRYPT_OVERWRITE_KEY_FLAG) && !NCryptFinalizeKey(key, 0)) {
            BYTE name[64], alt[64], use[64];
            DWORD nameSize = sizeof name, altSize = sizeof alt, useSize = sizeof use;
            CERT_ALT_NAME_ENTRY dns{CERT_ALT_NAME_DNS_NAME};
            dns.pwszDNSName = const_cast<LPWSTR>(L"carlink.local");
            CERT_ALT_NAME_INFO names{1, &dns};
            LPSTR server = const_cast<LPSTR>(szOID_PKIX_KP_SERVER_AUTH);
            CERT_ENHKEY_USAGE usage{1, &server};
            if (CertStrToNameW(X509_ASN_ENCODING, L"CN=CarLink", CERT_X500_NAME_STR, nullptr, name, &nameSize, nullptr)
                && CryptEncodeObject(X509_ASN_ENCODING, X509_ALTERNATE_NAME, &names, alt, &altSize) && CryptEncodeObject(X509_ASN_ENCODING, X509_ENHANCED_KEY_USAGE, &usage, use, &useSize)) {
                CERT_EXTENSION ext[] = {{const_cast<LPSTR>(szOID_SUBJECT_ALT_NAME2), FALSE, {altSize, alt}}, {const_cast<LPSTR>(szOID_ENHANCED_KEY_USAGE), FALSE, {useSize, use}}};
                CERT_EXTENSIONS exts{2, ext};
                CERT_NAME_BLOB subject{nameSize, name};
                CRYPT_ALGORITHM_IDENTIFIER alg{const_cast<LPSTR>(szOID_ECDSA_SHA256)};
                SYSTEMTIME from, to;  // iPhones want at most 825 days
                FILETIME ft;
                GetSystemTimeAsFileTime(&ft);
                ULARGE_INTEGER u{{ft.dwLowDateTime, ft.dwHighDateTime}};
                const uint64_t DAY = 864'000'000'000ull;
                const auto day = [&](uint64_t t, SYSTEMTIME* out) { FILETIME x{DWORD(t), DWORD(t >> 32)}; FileTimeToSystemTime(&x, out); };
                day(u.QuadPart - DAY, &from);
                day(u.QuadPart + 800 * DAY, &to);
                CRYPT_KEY_PROV_INFO info{};
                info.pwszContainerName = const_cast<LPWSTR>(keyName.c_str());
                info.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
                cert = CertCreateSelfSignCertificate(key, &subject, 0, &info, &alg, &from, &to, &exts);
            }
        }
        if (key) NCryptFreeObject(key);
        NCryptFreeObject(prov);
        if (cert) {
            std::ofstream f(file, std::ios::binary | std::ios::trunc);
            f.write(reinterpret_cast<const char*>(cert->pbCertEncoded), cert->cbCertEncoded);
        }
        return cert;
    }
    PCCERT_CONTEXT cert_ = nullptr;
};

inline bool sendAll(SOCKET s, const char* p, size_t n) {
    while (n) {
        const int k = ::send(s, p, int(n < 65536 ? n : 65536), 0);
        if (k <= 0) return false;
        p += k, n -= size_t(k);
    }
    return true;
}

// One encrypted connection. Used by one thread.
class Tls {
public:
    Tls(SOCKET s, CredHandle* cred) : s_(s), cred_(cred) {}
    Tls(const Tls&) = delete;
    ~Tls() { if (has_) DeleteSecurityContext(&ctx_); }

    bool handshake(uint64_t deadline) {
        const DWORD flags = ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM | ASC_REQ_CONFIDENTIALITY | ASC_REQ_REPLAY_DETECT | ASC_REQ_SEQUENCE_DETECT;
        for (bool more = true;;) {
            if (more && (GetTickCount64() > deadline || in_.size() > 65536 || !receive())) return false;
            SecBuffer ib[2] = {{ULONG(in_.size()), SECBUFFER_TOKEN, in_.data()}, {0, SECBUFFER_EMPTY, nullptr}}, ob{0, SECBUFFER_TOKEN, nullptr};
            SecBufferDesc id{SECBUFFER_VERSION, 2, ib}, od{SECBUFFER_VERSION, 1, &ob};
            DWORD got = 0;
            const SECURITY_STATUS r = AcceptSecurityContext(cred_, has_ ? &ctx_ : nullptr, &id, flags, 0, has_ ? nullptr : &ctx_, &od, &got, nullptr);
            if (r == SEC_E_INCOMPLETE_MESSAGE) { more = true; continue; }
            if (r != SEC_E_OK && r != SEC_I_CONTINUE_NEEDED) return false;
            has_ = true;
            bool sent = true;
            if (ob.pvBuffer) sent = !ob.cbBuffer || sendAll(s_, static_cast<char*>(ob.pvBuffer), ob.cbBuffer), FreeContextBuffer(ob.pvBuffer);
            if (!sent) return false;
            keepExtra(ib, 2);
            if (r == SEC_E_OK) return QueryContextAttributesW(&ctx_, SECPKG_ATTR_STREAM_SIZES, &sizes_) == SEC_E_OK;
            more = in_.empty();
        }
    }

    bool read(std::string* out) {  // some bytes, or false: closed, broken or too slow
        for (;;) {
            if (!in_.empty()) {
                SecBuffer b[4] = {{ULONG(in_.size()), SECBUFFER_DATA, in_.data()}, {}, {}, {}};
                SecBufferDesc d{SECBUFFER_VERSION, 4, b};
                const SECURITY_STATUS r = DecryptMessage(&ctx_, &d, 0, nullptr);
                if (r == SEC_E_OK) {
                    bool data = false;
                    for (const auto& x : b) if (x.BufferType == SECBUFFER_DATA && x.cbBuffer) out->append(static_cast<char*>(x.pvBuffer), x.cbBuffer), data = true;
                    keepExtra(b, 4);
                    if (data) return true;
                    continue;
                }
                if (r != SEC_E_INCOMPLETE_MESSAGE || in_.size() > 65536) return false;  // closed, damaged, or asks to start over
            }
            if (!receive()) return false;
        }
    }

    bool write(const char* p, size_t n) {
        std::string buf;
        while (n) {
            const size_t k = n < sizes_.cbMaximumMessage ? n : sizes_.cbMaximumMessage;
            buf.assign(sizes_.cbHeader + k + sizes_.cbTrailer, 0);
            memcpy(buf.data() + sizes_.cbHeader, p, k);
            SecBuffer b[4] = {{sizes_.cbHeader, SECBUFFER_STREAM_HEADER, buf.data()}, {ULONG(k), SECBUFFER_DATA, buf.data() + sizes_.cbHeader},
                              {sizes_.cbTrailer, SECBUFFER_STREAM_TRAILER, buf.data() + sizes_.cbHeader + k}, {}};
            SecBufferDesc d{SECBUFFER_VERSION, 4, b};
            if (EncryptMessage(&ctx_, 0, &d, 0) != SEC_E_OK || !sendAll(s_, buf.data(), size_t(b[0].cbBuffer) + b[1].cbBuffer + b[2].cbBuffer)) return false;
            p += k, n -= k;
        }
        return true;
    }

private:
    bool receive() {
        char b[8192];
        const int k = recv(s_, b, sizeof b, 0);
        if (k <= 0) return false;
        in_.append(b, size_t(k));
        return true;
    }
    void keepExtra(const SecBuffer* b, int n) {  // bytes of the next message that came along
        for (int i = 0; i < n; i++)
            if (b[i].BufferType == SECBUFFER_EXTRA && b[i].cbBuffer) { in_.erase(0, in_.size() - b[i].cbBuffer); return; }
        in_.clear();
    }
    SOCKET s_;
    CredHandle* cred_;
    CtxtHandle ctx_{};
    SecPkgContext_StreamSizes sizes_{};
    std::string in_;
    bool has_ = false;
};
