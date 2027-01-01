#pragma once
#include <stdio.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <Windows.h>
#include "havesxs.h"
#include "RapidXml/rapidxml.hpp"
#include "RapidXml/rapidxml_utils.hpp"
// 全局标志位枚举 (按位)
enum ExtractFlags {
    FLAG_VERBOSE = 1 << 0,      // --verbose
    FLAG_DRY_RUN = 1 << 1,      // --dry-run
    FLAG_NO_RECURSIVE = 1 << 2, // --no-recursive
    FLAG_VERIFY = 1 << 3,       // --verify
    FLAG_IDENTITYONLY = 1 << 4  // --identityonly
};
enum IdentityPrintFlags {
    FLAG_PRINT_MANIFEST = 1 << 0,
    FLAG_PRINT_DEPLOYMENT = 1 << 1,
    FLAG_PRINT_MUM = 1 << 2
};
extern int g_flags;
extern int g_identityPrintFlags;
// 移除宏，直接使用 GetFileAttributesW
inline bool PathFileExistsW(const std::wstring& path);
inline bool PathDirExistsW(const std::wstring& path);
inline void CreateDirectoryRecursiveW(const std::wstring& path);

int parse_package(std::wstring path, std::wstring destdir, std::wstring manifestdir, std::wstring filesdir, int depth = 0);
int parse_assembly(std::wstring path, std::wstring destdir, std::wstring filesdir, int depth = 0);
bool assembly_is_wildcard(rapidxml::xml_node<>* node);
int process_assembly(SxSAssembly assembly, std::wstring srcpath, std::wstring destdir, std::wstring filesdir, bool printErrors, int depth = 0);
int process_package(SxSPackage package, std::wstring srcpath, std::wstring destdir, std::wstring manifestdir, std::wstring filesdir, int depth = 0);
int process_component(SxSAssembly assembly, std::wstring srcpath, std::wstring destdir, std::wstring filesdir, int depth = 0);
int start_package(std::wstring path, std::wstring destdir, std::wstring manifestdir = L"", std::wstring filesdir = L"");

// 函数声明（使用 rapidxml::xml_node<>*）
SxSPackage package_name(rapidxml::xml_node<>* node);
SxSAssembly assembly_name(rapidxml::xml_node<>* node);

// 辅助函数：从宽字符串路径读取整个文件到 std::string（UTF-8）
std::string read_file_utf8(const std::wstring& path);
