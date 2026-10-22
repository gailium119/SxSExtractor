#pragma once
#include "global.h"
#include "wcp.h"
HRESULT DecompressOrCopy(LPCWSTR srcpath, LPCWSTR targetpath);
CFILE_TYPE GetTargetFileType(
    _In_ VOID* FileBuffer
);
_Success_(return == TRUE)
BOOL ProcessTargetFile(
    _In_ LPCWSTR lpTargetFileName,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize,
    _In_opt_ LPWSTR lpDeltaFileName
);