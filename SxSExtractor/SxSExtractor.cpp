// SxSExtract.cpp : 定义控制台应用程序的入口点。
//

#include "havesxs.h"
#include "include/libsxsexp.h"
#include "puresxs.h"
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <map>
#include <cwchar>
#include "verify.h"



// 全局变量
int g_flags = 0;          // 标志位组合
int g_identityPrintFlags = 0;

// 打印帮助信息
void printhelp() {
    wprintf(L"SxSExtractor\n");
    wprintf(L"Usage: SxSExtract [OPTIONS]\n");
    wprintf(L"Options:\n");
    wprintf(L"  --package=<path>          Path to the package (required)\n");
    wprintf(L"  --output=<dir>            Destination directory (required)\n");
    wprintf(L"  --manifest=<dir>          Manifest directory (optional)\n");
    wprintf(L"  --files=<dir>             Files directory (optional)\n");
    wprintf(L"  --identityonly=X          Print identities only, 1=manifest, 2=deployments, 4=mums\n");
    wprintf(L"  --verbose                 Enable verbose output\n");
    wprintf(L"  --dry-run                 Simulate extraction without writing files\n");
    wprintf(L"  --no-recursive            Do not process subdirectories recursively\n");
    wprintf(L"  --verify                  Verify files\n");
    wprintf(L"  --help                    Show this help\n");
}

// 解析命令行参数，返回 true 表示成功，false 表示需要退出（帮助或错误）
bool parse_arguments(int argc, LPWSTR* argv,
    std::wstring& packagePath,
    std::wstring& outputDir,
    std::wstring& manifestDir,
    std::wstring& filesDir) {
    // 遍历所有参数，支持乱序，只处理 --arg=value 和 --flag 形式
    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];

        if (arg == L"--help") {
            printhelp();
            return false;
        }

        // 处理 --arg=value 形式
        if (arg.find(L"--") == 0) {
            size_t eqPos = arg.find(L'=');
            if (eqPos != std::wstring::npos) {
                std::wstring key = arg.substr(2, eqPos - 2);
                std::wstring value = arg.substr(eqPos + 1);

                if (key == L"package") {
                    packagePath = value;
                }
                else if (key == L"output") {
                    outputDir = value;
                }
                else if (key == L"manifest") {
                    manifestDir = value;
                }
                else if (key == L"files") {
                    filesDir = value;
                }
                else if (key == L"identityonly") {
                    g_flags |= FLAG_IDENTITYONLY;
                    g_identityPrintFlags = _wtoi(value.c_str());
                }
                else {
                    wprintf(L"Unknown option: %s\n", arg.c_str());
                    printhelp();
                    return false;
                }
            }
            else {
                // 无等号，视为布尔标志
                if (arg == L"--verbose") {
                    g_flags |= FLAG_VERBOSE;
                }
                else if (arg == L"--dry-run") {
                    g_flags |= FLAG_DRY_RUN;
                }
                else if (arg == L"--no-recursive") {
                    g_flags |= FLAG_NO_RECURSIVE;
                }
                else if (arg == L"--verify") {
                    g_flags |= FLAG_VERIFY;
                }
                else {
                    wprintf(L"Unknown flag: %s\n", arg.c_str());
                    printhelp();
                    return false;
                }
            }
        }
        else {
            // 不支持非 -- 开头的参数
            wprintf(L"Invalid argument: %s (all options must start with --)\n", arg.c_str());
            printhelp();
            return false;
        }
    }

    // 检查必需参数
    if (packagePath.empty()) {
        wprintf(L"Error: --package is required.\n");
        printhelp();
        return false;
    }
    if (outputDir.empty() && !(g_flags & FLAG_DRY_RUN)) {
        wprintf(L"Error: --output is required when not under dry run.\n");
        printhelp();
        return false;
    }

    if (g_flags & FLAG_VERIFY && !(g_flags & FLAG_NO_RECURSIVE)) {
        wprintf(L"Error: --no-recursive is required when --verify is enabled.\n");
        printhelp();
        return false;
    }
    if (g_flags & FLAG_IDENTITYONLY && !(g_flags & FLAG_DRY_RUN)) {
        wprintf(L"Error: --dry-run is required when --identityonly is enabled.\n");
        printhelp();
        return false;
    }

    if (g_flags & FLAG_IDENTITYONLY && g_flags & FLAG_VERBOSE) {
        wprintf(L"Error: --verbose conflicts with --identityonly.\n");
        printhelp();
        return false;
    }
    // 处理可选参数
    if (manifestDir.empty()) {
        manifestDir = packagePath.substr(0, packagePath.rfind('\\'));
    }
    if (filesDir.empty()) {
        filesDir = packagePath.substr(0, packagePath.rfind('\\'));
    }

    return true;
}

int main() {
    SetConsoleTitle(L"SxSExtractor");
    int argcnt = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLine(), &argcnt);
    if (!argv || argcnt == 1) {
        printhelp();
        if (argv) LocalFree(argv);
        return 0;
    }

    std::wstring packagePath, outputDir, manifestDir, filesDir;
    bool success = parse_arguments(argcnt, argv, packagePath, outputDir, manifestDir, filesDir);
    LocalFree(argv);

    if (!success) {
        return 1;
    }

    // 根据标志位调整行为（若需要，可在 start_package 内部使用 g_flags）
    if (g_flags & FLAG_DRY_RUN && !(g_flags & FLAG_IDENTITYONLY)) {
        wprintf(L"Dry-run mode: no files will be written.\n");
    }
    if (g_flags & FLAG_NO_RECURSIVE) {
        wprintf(L"Non-recursive mode enabled.\n");
    }
    if (g_flags & FLAG_VERIFY) {
        wprintf(L"Verify mode enabled.\n");
    }

    // 调用原始处理函数（顺序：path, destdir, manifestdir, filesdir）
    return start_package(packagePath, outputDir, manifestDir, filesDir);
}