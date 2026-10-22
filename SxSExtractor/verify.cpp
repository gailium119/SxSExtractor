#include "verify.h"
#include <Windows.h>
#include <vector>
#include <wincrypt.h>
#include <mscat.h>
#include <WinTrust.h>
#include <sstream>
#include <iomanip>
#include <map>
#include <set>
#include <fstream>
#include "include/libsxsexp.h"
#include "sha1.h"
#include "sha256.h"
#pragma comment(lib, "wintrust")
#pragma comment(lib, "crypt32")

std::string ToHexString(const BYTE* data, DWORD size) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (DWORD i = 0; i < size; ++i)
        oss << std::setw(2) << static_cast<int>(data[i]);
    return oss.str();
}
std::map<std::wstring, std::set<std::string>> g_catalogcache;
void get_all_digests_from_catalog_and_cache(std::wstring catalogname) {
    if (g_catalogcache.find(catalogname) != g_catalogcache.end()) {
        return;
    }

    // 1. 打开目录文件
    HANDLE hCat = CryptCATOpen((LPWSTR)catalogname.c_str(), CRYPTCAT_OPEN_EXISTING, NULL, CRYPTCAT_VERSION_2, NULL);
    if (hCat == INVALID_HANDLE_VALUE) {
        hCat = CryptCATOpen((LPWSTR)catalogname.c_str(), CRYPTCAT_OPEN_EXISTING, NULL, CRYPTCAT_VERSION_1, NULL);
        if (hCat == INVALID_HANDLE_VALUE) {
            return;
        }
    }

    // 2. 加载目录文件
    if (!CryptCATStoreFromHandle(hCat)) {
        //std::cerr << "CryptCATStoreFromHandle failed: " << GetLastError() << std::endl;
        CryptCATClose(hCat);
        return;
    }
    std::set<std::string> hashes;
    // 3. 遍历所有成员
    CRYPTCATMEMBER* pMember = NULL;
    for (pMember = CryptCATEnumerateMember(hCat, pMember);
        NULL != pMember;
        pMember = CryptCATEnumerateMember(hCat, pMember))
    {

        //std::wcout << L"\nMember: "
        //    << (memberInfo.pwszReferenceTag ? memberInfo.pwszReferenceTag : L"(no tag)")
        //    << std::endl;

        // 4. 解码主间接数据（若存在）
        if (pMember->sEncodedIndirectData.cbData > 0) {
            std::string algoOID;
            std::vector<BYTE> digest;
            DWORD cbStruct = 0;
            SIP_INDIRECT_DATA* pIndirectData = nullptr;
            if (!CryptDecodeObjectEx(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                SPC_INDIRECT_DATA_OBJID,
                pMember->sEncodedIndirectData.pbData, pMember->sEncodedIndirectData.cbData,
                CRYPT_DECODE_ALLOC_FLAG, nullptr,
                &pIndirectData, &cbStruct)) {
                return;
            }
            // 提取算法 OID 和哈希
            if (pIndirectData->DigestAlgorithm.pszObjId)
                algoOID = pIndirectData->DigestAlgorithm.pszObjId;
            else
                algoOID.clear();

            digest.assign(pIndirectData->Digest.pbData,
                pIndirectData->Digest.pbData + pIndirectData->Digest.cbData);

            LocalFree(pIndirectData);
            //printf("  [Primary Digest] Algorithm: (%s), Hash: %s\n",
            //    (algoOID == szOID_NIST_sha256 ? "SHA256" : (algoOID == szOID_OIWSEC_sha1 ? "SHA1" : "Other")),
            //    ToHexString(digest.data(), (DWORD)digest.size()).c_str()
            //);
            hashes.emplace(ToHexString(digest.data(), (DWORD)digest.size()));
        }

    }
    g_catalogcache.emplace(catalogname, hashes);
}
inline std::vector<BYTE> read_file_bin(const std::wstring& path) {
    // Not going to explicitly check these.
    // The use of gcount() below will compensate for a failure here.
    std::ifstream is(path, std::ios::binary);
    is.seekg(0, SEEK_END);
    size_t length = is.tellg();
    is.seekg(0, SEEK_SET);

    std::vector<BYTE> data(length);
    is.read(reinterpret_cast<char*>(data.data()), length);

    // We have to check that reading from the stream actually worked.
    // If any of the stream operation above failed then `gcount()`
    // will return zero indicating that zero data was read from the
    // stream.
    data.resize(is.gcount());

    // Simply return the vector to allow move semantics take over.
    return data;
}
inline std::vector<BYTE> read_maybe_compressed_file_bin(const std::wstring& path) {
    void* buffer = NULL; size_t buffer_size;
    if (ProcessTargetFile(path.c_str(), &buffer, &buffer_size, NULL) && buffer) {
        std::vector<BYTE> data(buffer_size);
        std::memcpy(data.data(), buffer, buffer_size);
        free(buffer);
        return data;
    }
    else {
        return read_file_bin(path);
    }
}
bool verify_file_against_catalog(std::wstring filename, std::wstring catalogname) {
    get_all_digests_from_catalog_and_cache(catalogname);
    auto file_bytes = read_maybe_compressed_file_bin(filename);
    unsigned char sha256[32] = {};
    sha256_calcubuf(file_bytes.data(), file_bytes.size(), sha256, 32);
    unsigned char sha1[20] = {};
    sha1_calcubuf(file_bytes.data(), file_bytes.size(), sha1, 20);
    std::string sha256_str = ToHexString(sha256, 32);
    std::string sha1_str = ToHexString(sha1, 32);
    if (g_catalogcache[catalogname].find(sha256_str) != g_catalogcache[catalogname].end() ||
        g_catalogcache[catalogname].find(sha1_str) != g_catalogcache[catalogname].end()) {
        return true;
    }
    return false;
}