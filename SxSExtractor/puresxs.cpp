#include "puresxs.h"
#include "include/libsxsexp.h"
#include <set>
#include "verify.h"
std::set<std::wstring> g_MumfilesToCopy;
std::set<std::wstring> g_CatalogfilesToCopy;
std::set<std::wstring> g_ManifestfilesToCopy;
std::set<std::wstring> g_FilesToCopy;
std::set<std::wstring> g_DirectoriesToCreate;
std::set<std::wstring> g_MumIdentities;
std::set<std::wstring> g_ManifestIdentities;
std::set<std::wstring> g_DeploymentIdentities;
inline void PrintSpaces(int num) {
    if (!num) return;
    char buffer[MAX_PATH] = "";
    memset(buffer, 0, MAX_PATH - 1);
    memset(buffer, ' ', num);
    printf("%s", buffer);

}
void CopyHelper(std::wstring filepath, std::wstring srcdir, std::wstring destdir, bool maybeDecompress) {
    if (!(filepath.find_first_of(srcdir) == 0)) {
        throw std::invalid_argument("filepath must start with srcdir");
    }
    std::wstring filename = filepath.substr(srcdir.length());
    while (filename.length() > 0 && filename[0] == '\\') {
        filename = filename.substr(1);
    }
    std::wstring destpath = destdir;
    if (destpath[destpath.length() - 1] != '\\') {
        destpath += L'\\';
    }
    destpath += filename;
    if (maybeDecompress) {
        DecompressOrCopy(filepath.c_str(), destpath.c_str());
    }
    else {
        CopyFileW(filepath.c_str(), destpath.c_str(), FALSE);
    }
}
static bool isAsciiHex(wchar_t c) {
    return (c >= L'0' && c <= L'9') ||
        (c >= L'a' && c <= L'f') ||
        (c >= L'A' && c <= L'F');
}

static wchar_t asciiToLower(wchar_t c) {
    if (c >= L'A' && c <= L'Z') {
        return c + (L'a' - L'A');
    }
    return c;
}

static bool equalsIgnoreCaseAscii(wchar_t a, wchar_t b) {
    return asciiToLower(a) == asciiToLower(b);
}

bool isDeploymentHexOrHex(const std::wstring& s) {
    constexpr size_t HEX_LEN = 32;
    const std::wstring prefix = L"deployment-"; // 11 个字符

    // 情况1：纯 32 位十六进制
    if (s.size() == HEX_LEN) {
        for (wchar_t c : s) {
            if (!isAsciiHex(c)) return false;
        }
        return true;
    }

    // 情况2：deployment- + 32 位十六进制，前缀不区分大小写
    if (s.size() == prefix.size() + HEX_LEN) {
        for (size_t i = 0; i < prefix.size(); ++i) {
            if (!equalsIgnoreCaseAscii(s[i], prefix[i])) {
                return false;
            }
        }

        for (size_t i = prefix.size(); i < s.size(); ++i) {
            if (!isAsciiHex(s[i])) {
                return false;
            }
        }
        return true;
    }

    return false;
}

int start_package(std::wstring path, std::wstring destdir, std::wstring manifestdir, std::wstring filesdir) {
    g_MumfilesToCopy.clear();
    g_CatalogfilesToCopy.clear();
    g_ManifestfilesToCopy.clear();
    g_FilesToCopy.clear();
    //CreateDirectoryRecursiveW(destdir.c_str());
    std::wstring::size_type pos = path.find_last_of(L"\\");
    std::wstring destpath = destdir + L"\\" + path.substr(pos, path.length() - pos);
    std::wstring filename = path.substr(pos + 1);
    std::wstring filedir = path.substr(0, pos);
    std::wstring namewithoutext = filename.substr(0, filename.rfind(L"."));
    if (manifestdir.length() == 0) manifestdir = filedir;
    if (!(g_flags & FLAG_IDENTITYONLY)) wprintf(L"Taking %ls as manifest path\n", manifestdir.c_str());
    g_MumfilesToCopy.emplace(path);
    g_CatalogfilesToCopy.emplace(filedir + L"\\" + namewithoutext + L".cat");
    //CopyFileW(path.c_str(), destpath.c_str(), FALSE);
    //CopyFileW((filedir + namewithoutext + L".cat").c_str(), (destdir + L"\\" + namewithoutext + L".cat").c_str(), FALSE);
    //CopyFileW((filedir + namewithoutext + L".cat").c_str(), (destdir + L"\\" + L"update.cat").c_str(), FALSE);
    //CopyFileW(path.c_str(), (destdir + L"\\" + L"update.mum").c_str(), FALSE);
    if (g_flags & FLAG_VERBOSE) {
        wprintf(L"Processing Package %ls\n", namewithoutext.c_str());
    }
    parse_package(path, destdir, manifestdir, filesdir, 0);
    if (!(g_flags & FLAG_DRY_RUN)) {
        CreateDirectoryRecursiveW(destdir.c_str());
        for (const auto& dir : g_DirectoriesToCreate) {
            CreateDirectoryRecursiveW(dir.c_str());
        }
        CopyFileW((filedir + L"\\" + namewithoutext + L".cat").c_str(), (destdir + L"\\" + L"update.cat").c_str(), FALSE);
        CopyFileW(path.c_str(), (destdir + L"\\" + L"update.mum").c_str(), FALSE);
        for (const auto& mumFile : g_MumfilesToCopy) {
            CopyHelper(mumFile, filedir, destdir, false);
        }
        for (const auto& catFile : g_CatalogfilesToCopy) {
            CopyHelper(catFile, filedir, destdir, false);
        }
        for (const auto& manifestFile : g_ManifestfilesToCopy) {
            CopyHelper(manifestFile, manifestdir, destdir, true);
        }
        for (const auto& file : g_FilesToCopy) {
            CopyHelper(file, filesdir, destdir, true);
        }
    }
    else {
        if (g_flags & FLAG_VERBOSE) {
            wprintf(L"\n\n\nFileList:\n");
            for (const auto& mumFile : g_MumfilesToCopy) {
                wprintf(L"%ws\n", mumFile.c_str());
            }
            for (const auto& catFile : g_CatalogfilesToCopy) {
                wprintf(L"%ws\n", catFile.c_str());
            }
            for (const auto& manifestFile : g_ManifestfilesToCopy) {
                wprintf(L"%ws\n", manifestFile.c_str());
            }
            for (const auto& file : g_FilesToCopy) {
                wprintf(L"%ws\n", file.c_str());
            }
            wprintf(L"\n\n\n");
        }
        else if (g_flags & FLAG_IDENTITYONLY) {
            if (g_identityPrintFlags & FLAG_PRINT_MANIFEST) {
                for (const auto& manifestIdentity : g_ManifestIdentities) {
                    wprintf(L"%ws\n", manifestIdentity.c_str());
                }
            }
            if (g_identityPrintFlags & FLAG_PRINT_DEPLOYMENT) {
                for (const auto& deploymentIdentity : g_DeploymentIdentities) {
                    wprintf(L"%ws\n", deploymentIdentity.c_str());
                }
            }
            if (g_identityPrintFlags & FLAG_PRINT_MUM) {
                for (const auto& mumIdentity : g_MumIdentities) {
                    wprintf(L"%ws\n", mumIdentity.c_str());
                }
            }
        }
    }

    if (g_flags & FLAG_VERIFY) {
        int result = 0;
        for (const auto& mumFile : g_MumfilesToCopy) {
            if (!verify_file_against_catalog(mumFile, filedir + L"\\" + namewithoutext + L".cat")) {
                wprintf(L"Warning: Verification of %ws failed\n", mumFile.c_str());
            }
            else {
                if (g_flags & FLAG_VERBOSE) wprintf(L"Verification of %ws succeeded\n", mumFile.c_str());
            }
        }
        for (const auto& manifestFile : g_ManifestfilesToCopy) {
            if (!verify_file_against_catalog(manifestFile, filedir + L"\\" + namewithoutext + L".cat")) {
                wprintf(L"Error: Verification of %ws failed\n", manifestFile.c_str());
                result = -1;
            }
            else {
                if (g_flags & FLAG_VERBOSE) wprintf(L"Verification of %ws succeeded\n", manifestFile.c_str());
            }
        }
        return result;
    }
    return 0;
}

SxSPackage package_name(rapidxml::xml_node<>* node) {
    SxSPackage pkg;
    auto get_attr = [node](const char* name) -> std::wstring {
        rapidxml::xml_attribute<>* attr = node->first_attribute(name);
        if (!attr) return L"";
        // 假设属性值是 ASCII/UTF-8，转换为宽字符串
        std::string val(attr->value(), attr->value_size());
        return std::wstring(val.begin(), val.end());
        };
    pkg.name = get_attr("name");
    pkg.publicKeyToken = get_attr("publicKeyToken");
    pkg.processorArchitecture = get_attr("processorArchitecture");
    pkg.lang = get_attr("language");
    pkg.version = get_attr("version");
    if (_wcsicmp(pkg.lang.c_str(), L"neutral") == 0) pkg.lang = L"";
    if (_wcsicmp(pkg.processorArchitecture.c_str(), L"neutral") == 0) pkg.processorArchitecture = L"";
    return pkg;
}

bool assembly_is_wildcard(rapidxml::xml_node<>* node) {
    auto get_attr = [node](const char* name) -> std::wstring {
        rapidxml::xml_attribute<>* attr = node->first_attribute(name);
        if (!attr) return L"";
        std::string val(attr->value(), attr->value_size());
        return std::wstring(val.begin(), val.end());
        };
    std::wstring version = get_attr("version");
    std::wstring culture = get_attr("language");
    std::wstring processorArchitecture = get_attr("processorArchitecture");
    if (_wcsicmp(version.c_str(), L"*") == 0) return true;
    if (_wcsicmp(version.c_str(), L"none") == 0) return true;
    if (_wcsicmp(version.c_str(), L"") == 0) return true;
    if (_wcsicmp(culture.c_str(), L"*") == 0) return true;
    if (_wcsicmp(processorArchitecture.c_str(), L"*") == 0) return true;
    return false;
}

bool assembly_is_servicingstack(rapidxml::xml_node<>* node) {
    auto get_attr = [node](const char* name) -> std::wstring {
        rapidxml::xml_attribute<>* attr = node->first_attribute(name);
        if (!attr) return L"";
        std::string val(attr->value(), attr->value_size());
        return std::wstring(val.begin(), val.end());
        };
    std::wstring dependencyType = get_attr("dependencyType");
    if (_wcsicmp(dependencyType.c_str(), L"prerequisite") == 0) return true;
    return false;
}

SxSAssembly assembly_name(rapidxml::xml_node<>* node) {
    SxSAssembly assembly;
    auto get_attr = [node](const char* name) -> std::wstring {
        rapidxml::xml_attribute<>* attr = node->first_attribute(name);
        if (!attr) return L"";
        std::string val(attr->value(), attr->value_size());
        return std::wstring(val.begin(), val.end());
        };
    assembly.name = get_attr("name");
    assembly.publicKeyToken = get_attr("publicKeyToken");
    assembly.processorArchitecture = get_attr("processorArchitecture");
    assembly.culture = get_attr("language");
    assembly.version = get_attr("version");
    assembly.versionScope = get_attr("versionScope");
    assembly.type = get_attr("type");
    if (_wcsicmp(assembly.culture.c_str(), L"") == 0) assembly.culture = L"none";
    if (_wcsicmp(assembly.type.c_str(), L"") == 0) assembly.type = L"none";
    if (_wcsicmp(assembly.culture.c_str(), L"neutral") == 0) assembly.culture = L"none";
    if (_wcsicmp(assembly.culture.c_str(), L"*") == 0) assembly.culture = L"none";
    if (_wcsicmp(assembly.version.c_str(), L"") == 0) assembly.version = L"none";
    if (_wcsicmp(assembly.processorArchitecture.c_str(), L"neutral") == 0) assembly.processorArchitecture = L"none";
    if (_wcsicmp(assembly.processorArchitecture.c_str(), L"*") == 0) assembly.processorArchitecture = L"none";
    if (_wcsicmp(assembly.processorArchitecture.c_str(), L"") == 0) assembly.processorArchitecture = L"none";
    if (_wcsicmp(assembly.versionScope.c_str(), L"") == 0) assembly.versionScope = L"none";
    return assembly;
}

// 辅助函数：从宽字符串路径读取整个文件到 std::string（UTF-8）
inline std::string read_file_utf8(const std::wstring& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return "";

    // 获取文件大小
    file.seekg(0, std::ios::end);
    std::streamsize size = file.tellg();
    if (size < 0) return "";
    file.seekg(0, std::ios::beg);

    std::string result;
    result.resize(static_cast<size_t>(size));

    if (size > 0) {
        file.read(&result[0], size);
        // 若读到字节数不足，按实际读取量收缩
        if (file.gcount() < size) {
            result.resize(static_cast<size_t>(file.gcount()));
        }
    }
    return result;
}

inline std::string read_maybe_compressed_file_utf8(const std::wstring& path) {
    void* buffer = NULL; size_t buffer_size;
    if (ProcessTargetFile(path.c_str(), &buffer, &buffer_size, NULL) && buffer) {
        std::string str((const char*)buffer, buffer_size);
        free(buffer);
        return str;
    }
    else {
        return read_file_utf8(path);
    }
}


// 移除宏，直接使用 GetFileAttributesW
inline bool PathFileExistsW(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

inline bool PathDirExistsW(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
}

inline void CreateDirectoryRecursiveW(const std::wstring& path) {
    if (PathDirExistsW(path)) return;
    size_t pos = 0;
    do {
        pos = path.find(L'\\', pos + 1);
        std::wstring subdir = path.substr(0, pos);
        CreateDirectoryW(subdir.c_str(), NULL);
    } while (pos != std::wstring::npos);
}

int parse_package(std::wstring path, std::wstring destdir, std::wstring manifestdir, std::wstring filesdir, int depth) {
    // 读取 XML 文件内容
    std::string xml_content = read_file_utf8(path);
    if (xml_content.empty()) {
        wprintf(L"Failed to read file: %ls\n", path.c_str());
        return -1;
    }

    // 使用 rapidxml 解析（需要可修改的缓冲区）
    rapidxml::xml_document<> doc;
    try {
        doc.parse<0>(&xml_content[0]);
    }
    catch (...) {
        wprintf(L"XML parse error in: %ls\n", path.c_str());
        return -1;
    }

    rapidxml::xml_node<>* root = doc.first_node();
    if (!root) return -1;

    if (g_flags & FLAG_IDENTITYONLY) {
        rapidxml::xml_node<>* node = root->first_node("assemblyIdentity");
        SxSPackage package = package_name(node);
        g_MumIdentities.emplace(package.genidentity());
    }

    std::wstring::size_type pos = path.find_last_of(L"\\");
    std::wstring filedir = path.substr(0, pos);

    // 获取默认命名空间（通常为 "urn:schemas-microsoft-com:asm.v3"）
    const char* default_ns = root->first_attribute("xmlns") ? root->first_attribute("xmlns")->value() : nullptr;
    std::string ns_prefix = default_ns ? std::string(default_ns) : "";

    // 查找所有 <update> 节点（位于 package 下）
    // 由于有默认命名空间，节点名需带前缀，但 rapidxml 不自动处理，我们直接用完整名称比较
    for (rapidxml::xml_node<>* node = root->first_node("package"); node; node = node->next_sibling("package")) {
        for (rapidxml::xml_node<>* update = node->first_node("update"); update; update = update->next_sibling("update")) {
            // 处理 <package> 下的 <assemblyIdentity>
            if (!(g_flags & FLAG_NO_RECURSIVE)) {
                for (rapidxml::xml_node<>* pkgNode = update->first_node("package"); pkgNode; pkgNode = pkgNode->next_sibling("package")) {
                    for (rapidxml::xml_node<>* ident = pkgNode->first_node("assemblyIdentity"); ident; ident = ident->next_sibling("assemblyIdentity")) {
                        process_package(package_name(ident), filedir, destdir, manifestdir, filesdir, depth + 2);
                    }
                }
            }
            // 处理 <component> 下的 <assemblyIdentity>
            for (rapidxml::xml_node<>* compNode = update->first_node("component"); compNode; compNode = compNode->next_sibling("component")) {
                for (rapidxml::xml_node<>* ident = compNode->first_node("assemblyIdentity"); ident; ident = ident->next_sibling("assemblyIdentity")) {
                    process_component(assembly_name(ident), manifestdir, destdir, filesdir, depth + 2);
                }
            }
            // 处理 <driver> 下的 <assemblyIdentity>
            for (rapidxml::xml_node<>* drvNode = update->first_node("driver"); drvNode; drvNode = drvNode->next_sibling("driver")) {
                for (rapidxml::xml_node<>* ident = drvNode->first_node("assemblyIdentity"); ident; ident = ident->next_sibling("assemblyIdentity")) {
                    process_component(assembly_name(ident), manifestdir, destdir, filesdir, depth + 2);
                }
            }
        }
    }
    return 0;
}

int parse_assembly(std::wstring path, std::wstring destdir, std::wstring filesdir, int depth) {
    std::wstring::size_type pos = path.find_last_of(L"\\");
    std::wstring destpath = destdir + L"\\" + path.substr(pos, path.length() - pos);
    std::wstring filedir = path.substr(0, pos);
    std::wstring assemblyfilename = path.substr(pos, path.length() - pos);
    std::wstring assemblynamewithoutExt = assemblyfilename.substr(0, assemblyfilename.rfind(L"."));
    if (PathFileExistsW(destpath)) {
        // wprintf(L"Already exists: %ls\n", destpath.c_str());
        // Already processed, skip to avoid infinite recursion
        return 0;
    }
    if (g_ManifestfilesToCopy.find(path) != g_ManifestfilesToCopy.end()) {
        if (g_flags & FLAG_VERBOSE) {
            PrintSpaces(depth);
            wprintf(L"Assembly manifest %ls already processed, skipping.\n", path.c_str());
        }
        return 0; // Already processed, skip to avoid infinite recursion
    }
    g_ManifestfilesToCopy.emplace(path);
    //DecompressOrCopy(path.c_str(), destpath.c_str());

    std::string xml_content = read_maybe_compressed_file_utf8(path);
    if (xml_content.empty()) {
        wprintf(L"Failed to read assembly manifest: %ls\n", destpath.c_str());
        return -1;
    }

    rapidxml::xml_document<> doc;
    try {
        doc.parse<rapidxml::parse_non_destructive>(&xml_content[0]);
    }
    catch (...) {
        wprintf(L"XML parse error in: %ls\n", path.c_str());
        return -1;
    }

    rapidxml::xml_node<>* root = doc.first_node();
    if (!root) return -1;

    if (g_flags & FLAG_IDENTITYONLY) {
        rapidxml::xml_node<>* node = root->first_node("assemblyIdentity");
        SxSAssembly assembly = assembly_name(node);
        std::wstring assemblyIdentityStr = assembly.genidentity();
        // Check if the name contain a hash
        if (isDeploymentHexOrHex(assembly.name)) {
            g_DeploymentIdentities.emplace(assemblyIdentityStr);
        }
        else {
            g_ManifestIdentities.emplace(assemblyIdentityStr);
        }
    }
    // 查找所有 <dependency>/<dependentAssembly>/<assemblyIdentity>
    for (rapidxml::xml_node<>* dep = root->first_node("dependency"); dep; dep = dep->next_sibling("dependency")) {
        for (rapidxml::xml_node<>* depAsm = dep->first_node("dependentAssembly"); depAsm; depAsm = depAsm->next_sibling("dependentAssembly")) {
            for (rapidxml::xml_node<>* ident = depAsm->first_node("assemblyIdentity"); ident; ident = ident->next_sibling("assemblyIdentity")) {
                if (assembly_is_wildcard(ident)) {
                    process_assembly(assembly_name(ident), filedir, destdir, filesdir, false, depth + 2);
                }
				else if (!assembly_is_servicingstack(depAsm)) { // skip prerequisite servicing stack assemblies
                    process_assembly(assembly_name(ident), filedir, destdir, filesdir, true, depth + 2);
                }
            }
        }
    }
    if (filesdir == L"") {
        return 0; // No files directory specified, skip file processing
    }

    // 查找所有 <file> 节点
    for (rapidxml::xml_node<>* fileNode = root->first_node("file"); fileNode; fileNode = fileNode->next_sibling("file")) {
        rapidxml::xml_attribute<>* nameAttr = fileNode->first_attribute("name");
        if (!nameAttr) continue;
        std::string filename(nameAttr->value(), nameAttr->value_size());
        std::wstring wfilename(filename.begin(), filename.end());
        std::wstring srcFilePath = filesdir + L"\\" + assemblynamewithoutExt + L"\\" + wfilename;
        std::wstring destFilePath = destdir + L"\\" + assemblynamewithoutExt + L"\\" + wfilename;
        std::wstring destFileDir = destFilePath.substr(0, destFilePath.find_last_of(L"\\"));
        std::wstring srcDeltaFilePath = filesdir + assemblynamewithoutExt + L"\\f\\" + wfilename;
        std::wstring destDeltaFilePath = destdir + L"\\" + assemblynamewithoutExt + L"\\f\\" + wfilename;
        std::wstring srcNeutralDeltaFilePath = filesdir + assemblynamewithoutExt + L"\\n\\" + wfilename;
        std::wstring destNeutralFilePath = destdir + L"\\" + assemblynamewithoutExt + L"\\n\\" + wfilename;
        std::wstring srcReverseDeltaFilePath = filesdir + assemblynamewithoutExt + L"\\r\\" + wfilename;
        std::wstring destReverseFilePath = destdir + L"\\" + assemblynamewithoutExt + L"\\r\\" + wfilename;
        g_DirectoriesToCreate.emplace(destFileDir);
        //CreateDirectoryRecursiveW(destFileDir);
        if (PathFileExistsW(srcFilePath)) {
            if (g_flags & FLAG_VERBOSE) {
                PrintSpaces(depth + 2);
                wprintf(L"Processing file %ls\n", wfilename.c_str());
            }
            g_FilesToCopy.emplace(srcFilePath);
            //HRESULT hr = DecompressOrCopy(srcFilePath.c_str(), destFilePath.c_str());
            //if (FAILED(hr)) {
            //    wprintf(L"Failed to copy file: %ls\n", srcFilePath.c_str());
            //}
        }
        else {
            wprintf(L"Referenced file not found: %ls\n", srcFilePath.c_str());
        }
        if (PathFileExistsW(srcDeltaFilePath)) {
            g_DirectoriesToCreate.emplace(destDeltaFilePath.substr(0, destDeltaFilePath.find_last_of(L"\\")));
            g_FilesToCopy.emplace(srcDeltaFilePath);
        }
        if (PathFileExistsW(srcNeutralDeltaFilePath)) {
            g_DirectoriesToCreate.emplace(destNeutralFilePath.substr(0, destNeutralFilePath.find_last_of(L"\\")));
            g_FilesToCopy.emplace(srcNeutralDeltaFilePath);
        }
        if (PathFileExistsW(srcReverseDeltaFilePath)) {
            g_DirectoriesToCreate.emplace(destReverseFilePath.substr(0, destReverseFilePath.find_last_of(L"\\")));
            g_FilesToCopy.emplace(srcReverseDeltaFilePath);
        }
    }
    return 0;
}

int process_package(SxSPackage package, std::wstring srcpath, std::wstring destdir, std::wstring manifestdir, std::wstring filesdir, int depth) {
    std::wstring pkg_name = package.genname();
    std::wstring mum_path = srcpath + L"\\" + pkg_name + L".mum";
    std::wstring cat_path = srcpath + L"\\" + pkg_name + L".cat";
    std::wstring mum_new_path = destdir + L"\\" + pkg_name + L".mum";
    std::wstring cat_new_path = destdir + L"\\" + pkg_name + L".cat";
    if(g_MumfilesToCopy.find(mum_path) != g_MumfilesToCopy.end()) {
        if (g_flags & FLAG_VERBOSE) {
            PrintSpaces(depth);
            wprintf(L"Package %ls already processed, skipping.\n", pkg_name.c_str());
        }
        return 0; // Already processed, skip to avoid infinite recursion
	}
    if (g_flags & FLAG_VERBOSE) {
        PrintSpaces(depth);
        wprintf(L"Processing Package %ls\n", pkg_name.c_str());
    }
    if (!PathFileExistsW(mum_path)) {
        wprintf(L"Not found: %ls\n", mum_path.c_str());
        return -1;
    }
    g_MumfilesToCopy.emplace(mum_path);
    g_CatalogfilesToCopy.emplace(cat_path);
    //CopyFileW(mum_path.c_str(), mum_new_path.c_str(), FALSE);
    //CopyFileW(cat_path.c_str(), cat_new_path.c_str(), FALSE);
    return parse_package(mum_path, destdir, manifestdir, filesdir, depth);
}

int process_component(SxSAssembly assembly, std::wstring srcpath, std::wstring destdir, std::wstring filesdir, int depth) {
    std::wstring assembly_name = assembly.genname();
    std::wstring manifest_path = srcpath + L"\\" + assembly_name + L".manifest";
    std::wstring manifest_new_path = destdir + L"\\" + assembly_name + L".manifest";
    if (g_flags & FLAG_VERBOSE) {
        PrintSpaces(depth);
        wprintf(L"Processing component %ls\n", assembly_name.c_str());
    }
    if (!PathFileExistsW(manifest_path)) {
        wprintf(L"Not found: %ls\n", manifest_path.c_str());
        return -1;
    }
    return parse_assembly(manifest_path, destdir, filesdir, depth);
}
int process_assembly(SxSAssembly assembly, std::wstring srcpath, std::wstring destdir, std::wstring filesdir, bool printErrors, int depth) {
    std::wstring assembly_name = assembly.genname();
    std::wstring manifest_path = srcpath + L"\\" + assembly_name + L".manifest";
    std::wstring manifest_new_path = destdir + L"\\" + assembly_name + L".manifest";
    std::wstring sxs_dir_path = srcpath + L"\\" + assembly_name;
    std::wstring sxs_dir_new_path = destdir + L"\\" + assembly_name;
    if (g_flags & FLAG_VERBOSE) {
        PrintSpaces(depth);
        wprintf(L"Processing assembly %ls\n", assembly_name.c_str());
    }
    if (!PathFileExistsW(manifest_path)) {
        if (printErrors) {
            wprintf(L"Not found: %ls\n", manifest_path.c_str());
        }
        return -1;
    }
    // 目录复制部分原代码已注释，保持注释状态
    return parse_assembly(manifest_path, destdir, filesdir, depth);
}
