#include "include/global.h"
#include "include/wcp.h"
#include <tchar.h>
#include "include/libsxsexp.h"
#pragma warning(disable:4996)

BOOL       g_bCabinetInitSuccess = FALSE;

HMODULE    hCabinetDll = NULL;

pfnCloseDecompressor pCloseDecompressor = NULL;
pfnCreateDecompressor pCreateDecompressor = NULL;
pfnDecompress pDecompress = NULL;


#define T_PROGRAMTITLE    TEXT("WinSxS files (DCN1/DCM1/DCS1/DCD1) expand utility v1.3.2")
#define T_UNSUPFORMAT     TEXT("This format is not supported by this tool.")
#define T_ERRORDELTA      TEXT("Error query delta info.")

//
// Help output.
//
#define T_HELP  L"Expand compressed files from WinSxS folder.\r\n\n\
SXSEXP <Source File> <Destination File>\r\n\
SXSEXP <Source Directory> <Destination Directory>\r\n\
SXSEXP /d <Source File> <Source Delta File> <Destination File>"

#define PathFileExists(lpszPath) (GetFileAttributes(lpszPath) != (DWORD)-1)
#define IsDir(lpszPath)          ((GetFileAttributes(lpszPath) & FILE_ATTRIBUTE_DIRECTORY) == FILE_ATTRIBUTE_DIRECTORY)
#define IsDirWithWFD(data)       ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ==  FILE_ATTRIBUTE_DIRECTORY)
#define ValidDir(data)           (_wcsicmp(data.cFileName, TEXT(".")) && _wcsicmp(data.cFileName, TEXT("..")))

/*
* supWriteBufferToFile
*
* Purpose:
*
* Create new file and write buffer to it.
*
*/
BOOL supWriteBufferToFile(
    _In_ LPWSTR lpFileName,
    _In_ PVOID Buffer,
    _In_ DWORD BufferSize
)
{
    HANDLE hFile;
    DWORD bytesIO = 0;

    hFile = CreateFileW(lpFileName,
        GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

    if (hFile == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    WriteFile(hFile, Buffer, BufferSize, &bytesIO, NULL);
    CloseHandle(hFile);

    return (bytesIO == BufferSize);
}

/*
* PrintDeltaHeaderInfo
*
* Purpose:
*
* Output DELTA_HEADER_INFO fields to user.
*
*/
VOID PrintDeltaHeaderInfo(
    _In_ LPDELTA_HEADER_INFO pdhi
)
{
    DWORD   i, j;
    SIZE_T  l;
    WCHAR   szBuffer[MAX_PATH * 2];

    //cuiPrintTexy(TEXT("\r\nDELTA_HEADER_INFO\r\n"), TRUE);

    wcscpy(szBuffer, TEXT(" FileTypeSet\t\t"));
    //u64tohex(pdhi->FileTypeSet, strend(szBuffer));
    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" FileType\t\t"));
    //u64tohex(pdhi->FileType, strend(szBuffer));

    switch (pdhi->FileType) {

    case DELTA_FILE_TYPE_RAW:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_RAW)"));
        break;

    case DELTA_FILE_TYPE_I386:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_I386)"));
        break;

    case DELTA_FILE_TYPE_IA64:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_IA64)"));
        break;

    case DELTA_FILE_TYPE_AMD64:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_AMD64)"));
        break;

    case DELTA_FILE_TYPE_CLI4_I386:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_CLI4_I386)"));
        break;

    case DELTA_FILE_TYPE_CLI4_AMD64:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_CLI4_AMD64)"));
        break;

    case DELTA_FILE_TYPE_CLI4_ARM:
        wcscat(szBuffer, TEXT(" (DELTA_FILE_TYPE_CLI4_ARM)"));
        break;

    default:
        break;
    }

    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" Flags\t\t\t"));
    //u64tohex(pdhi->Flags, strend(szBuffer));
    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" TargetSize\t\t"));

#ifdef _WIN64
    //u64tohex(pdhi->TargetSize, strend(szBuffer));
#else
    //ultohex(pdhi->TargetSize, strend(szBuffer));
#endif
    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" TargetFileTime\t\t"));
    //ultohex(pdhi->TargetFileTime.dwLowDateTime, strend(szBuffer));
    wcscat(szBuffer, TEXT(":"));
    //ultohex(pdhi->TargetFileTime.dwHighDateTime, strend(szBuffer));
    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" TargetHashAlgId\t"));
    //ultohex(pdhi->TargetHashAlgId, strend(szBuffer));
    //cuiPrintTexy(szBuffer, TRUE);

    wcscpy(szBuffer, TEXT(" TargetHash->HashSize\t"));
    //ultohex(pdhi->TargetHash.HashSize, strend(szBuffer));
    //cuiPrintTexy(szBuffer, TRUE);

    if (pdhi->TargetHash.HashSize > DELTA_MAX_HASH_SIZE) {
        //cuiPrintTexy(TEXT("\r\nHash size exceed DELTA_MAX_HASH_SIZE."), TRUE);
    }
    else {
        if (pdhi->TargetHash.HashSize > 0) {
            wcscpy(szBuffer, TEXT(" TargetHash->Hash\t"));
            l = wcslen(szBuffer);
            for (i = 0, j = 0; i < pdhi->TargetHash.HashSize; i++, j += 2) {
                wsprintf(&szBuffer[l + j], L"%02x", pdhi->TargetHash.HashValue[i]);
            }
            //cuiPrintTexy(szBuffer, TRUE);
        }
    }

}

/*
* PrintDataHeader
*
* Purpose:
*
* Output detailed data information to user.
*
*/
VOID PrintDataHeader(
    _In_ CFILE_TYPE ft,
    _In_ PVOID MappedFile,
    _In_ SIZE_T SourceFileSize
)
{
    PDCD_HEADER         pDCD;
    PDCN_HEADER         pDCN;
    PDCS_HEADER         pDCS;
    DELTA_HEADER_INFO   dhi;
    DELTA_INPUT         Delta;
    WCHAR               szBuffer[MAX_PATH * 2];

    switch (ft) {

    case ftDCD:
        //cuiPrintTexy(TEXT("\r\nDCD_HEADER found, querying delta info.\r\n"), TRUE);

        pDCD = (PDCD_HEADER)MappedFile;

        RtlSecureZeroMemory(&dhi, sizeof(DELTA_HEADER_INFO));
        Delta.lpStart = pDCD->Data;
        Delta.uSize = SourceFileSize - 12;  //size without header specific fields
        Delta.Editable = FALSE;
        if (!GetDeltaInfoB(Delta, &dhi)) {
            //cuiPrintTexy(T_ERRORDELTA, TRUE);
            break;
        }

        PrintDeltaHeaderInfo(&dhi);
        break;

        //share same header structure
    case ftDCN:
    case ftDCM:

        // if (ft == ftDCN)
             //cuiPrintTexy(TEXT("\r\nDCN_HEADER found, querying delta info.\r\n"), TRUE);
        // else
             //cuiPrintTexy(TEXT("\r\nDCM_HEADER found, querying delta info.\r\n"), TRUE);

        pDCN = (PDCN_HEADER)MappedFile;

        RtlSecureZeroMemory(&dhi, sizeof(DELTA_HEADER_INFO));
        Delta.lpStart = pDCN->Data;
        Delta.uSize = SourceFileSize - 4; //size without header
        Delta.Editable = FALSE;
        if (!GetDeltaInfoB(Delta, &dhi)) {
            //cuiPrintTexy(T_ERRORDELTA, TRUE);
            break;
        }

        PrintDeltaHeaderInfo(&dhi);
        break;

    case ftDCS:

        RtlSecureZeroMemory(szBuffer, sizeof(szBuffer));

        pDCS = (PDCS_HEADER)MappedFile;

        //cuiPrintTexy(TEXT("\r\nDCS_HEADER found.\r\n"), TRUE);

        wcscpy(szBuffer, TEXT(" NumberOfBlocks\t\t"));
        // //ultostr(pDCS->NumberOfBlocks, strend(szBuffer));

        wcscpy(szBuffer, TEXT(" UncompressedFileSize\t"));
        ////ultostr(pDCS->UncompressedFileSize, strend(szBuffer));
        break;

    default:
        break;
    }
}

/*
* GetTargetFileType
*
* Purpose:
*
* Return container data type.
*
*/
CFILE_TYPE GetTargetFileType(
    _In_ VOID* FileBuffer
)
{
    CFILE_TYPE Result = ftUnknown;

    if (FileBuffer == NULL)
        return Result;

    //check if file is in compressed format 
    if (*((BYTE*)FileBuffer) == 'D' &&
        *((BYTE*)FileBuffer + 1) == 'C' &&
        *((BYTE*)FileBuffer + 3) == 1
        )
    {
        switch (*((BYTE*)FileBuffer + 2)) {

        case 'D':
            Result = ftDCD;
            break;

        case 'H':
            Result = ftDCH;
            break;

        case 'M':
            Result = ftDCM;
            break;

        case 'N':
            Result = ftDCN;
            break;

        case 'S':
            Result = ftDCS;
            break;

        case 'X':
            Result = ftDCX;
            break;

        default:
            break;
        }

    }
    else {
        //not compressed, check mz header
        if (*((BYTE*)FileBuffer) == 'M' &&
            *((BYTE*)FileBuffer + 1) == 'Z'
            )
        {
            Result = ftMZ;
        }
    }
    return Result;
}

/*
* ProcessFileMZ
*
* Purpose:
*
* Copy Portable Executable to the output buffer, caller must free it with HeapFree.
*
*/
_Success_(return == TRUE)
BOOL ProcessFileMZ(
    _In_ PVOID SourceFile,
    _In_ SIZE_T SourceFileSize,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize
)
{
    BOOL bResult = FALSE;
    PVOID Ptr;

    Ptr = malloc(SourceFileSize);
    memset(Ptr, 0, SourceFileSize);
    if (Ptr) {
        *OutputFileBuffer = Ptr;
        *OutputFileBufferSize = SourceFileSize;
        RtlCopyMemory(Ptr, SourceFile, SourceFileSize);
        bResult = TRUE;
    }
    else {
        *OutputFileBuffer = NULL;
        *OutputFileBufferSize = 0;
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    }
    return bResult;
}

/*
* ProcessFileDCN
*
* Purpose:
*
* Unpack DCN file to the buffer, caller must free it with HeapFree.
*
*/
_Success_(return == TRUE)
BOOL ProcessFileDCN(
    _In_ PVOID SourceFile,
    _In_ SIZE_T SourceFileSize,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize
)
{
    BOOL bResult = FALSE;

    DELTA_HEADER_INFO   dhi;
    DELTA_INPUT         Source, Delta;
    DELTA_OUTPUT        Target;
    PVOID               Data = NULL;
    SIZE_T              DataSize = 0;

    PDCN_HEADER FileHeader = (PDCN_HEADER)SourceFile;

    do {

        RtlSecureZeroMemory(&dhi, sizeof(DELTA_HEADER_INFO));
        Delta.lpStart = FileHeader->Data;
        Delta.uSize = SourceFileSize - 4; //(size - signature)
        Delta.Editable = FALSE;
        if (!GetDeltaInfoB(Delta, &dhi)) {
            //cuiPrintTexy(T_ERRORDELTA, TRUE);
            SetLastError(ERROR_BAD_FORMAT);
            break;
        }

        RtlSecureZeroMemory(&Source, sizeof(DELTA_INPUT));
        RtlSecureZeroMemory(&Target, sizeof(DELTA_OUTPUT));

        bResult = ApplyDeltaB(DELTA_DEFAULT_FLAGS_RAW, Source, Delta, &Target);
        if (bResult) {

            Data = malloc(Target.uSize);
            memset(Data, 0, Target.uSize);
            if (Data) {
                RtlCopyMemory(Data, Target.lpStart, Target.uSize);
                DataSize = Target.uSize;
            }
            DeltaFree(Target.lpStart);
        }
        else {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        }

        *OutputFileBuffer = Data;
        *OutputFileBufferSize = DataSize;

    } while (FALSE);

    return bResult;
}

/*
* ProcessFileDCD
*
* Purpose:
*
* Apply DCD file to the source file into the result buffer, caller must free it with HeapFree.
*
*/
_Success_(return == TRUE)
BOOL ProcessFileDCD(
    _In_ PVOID DeltaSourceFile,
    _In_ SIZE_T DeltaSourceFileSize,
    _In_ LPWSTR lpSourceFileName,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize
)
{
    BOOL bResult = FALSE;
    HANDLE hFile = INVALID_HANDLE_VALUE;
    LARGE_INTEGER FileSize;

    SIZE_T DataSize = 0;

    PVOID Data = NULL, SourceFileBuffer = NULL;

    PDCD_HEADER pDCD = (PDCD_HEADER)DeltaSourceFile;

    DWORD bytesIO = 0;

    DELTA_INPUT isrc, idelta;
    DELTA_OUTPUT ioutput;

    do {

        hFile = CreateFile(lpSourceFileName, GENERIC_READ | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

        if (hFile == INVALID_HANDLE_VALUE) {
            //cuiPrintTexy(TEXT("Error openning source file: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        if (!GetFileSizeEx(hFile, &FileSize)) {
            //cuiPrintTexy(TEXT("Error query source file size: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        if ((FileSize.QuadPart < 12) || (FileSize.QuadPart > 2147483648ll)) {
            //cuiPrintTexy(TEXT("Invalid file size."), TRUE);
            break;
        }

        SourceFileBuffer = VirtualAlloc(NULL, FileSize.LowPart,
            MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

        if (SourceFileBuffer == NULL) {
            //cuiPrintTexy(TEXT("Cannot allocate memory for this operation: "), TRUE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        if (!ReadFile(hFile, SourceFileBuffer, FileSize.LowPart, &bytesIO, NULL)) {
            //cuiPrintTexy(TEXT("Error reading source file: "), TRUE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        CloseHandle(hFile);
        hFile = INVALID_HANDLE_VALUE;

        isrc.Editable = TRUE;
        isrc.lpStart = SourceFileBuffer;
        isrc.uSize = FileSize.LowPart;

        idelta.Editable = FALSE;
        idelta.lpStart = pDCD->Data;
        idelta.uSize = DeltaSourceFileSize - 12; //exclude header fields

        ioutput.lpStart = NULL;
        ioutput.uSize = 0;
        bResult = ApplyDeltaB(DELTA_DEFAULT_FLAGS_RAW, isrc, idelta, &ioutput);
        if (bResult) {

            Data = malloc(ioutput.uSize);
            memset(Data, 0, ioutput.uSize);
            if (Data) {
                RtlCopyMemory(Data, ioutput.lpStart, ioutput.uSize);
                DataSize = ioutput.uSize;
            }
            DeltaFree(ioutput.lpStart);
        }
        else {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        }

        *OutputFileBuffer = Data;
        *OutputFileBufferSize = DataSize;

    } while (FALSE);

    if (SourceFileBuffer) VirtualFree(SourceFileBuffer, 0, MEM_RELEASE);
    if (hFile != INVALID_HANDLE_VALUE) CloseHandle(hFile);

    return bResult;
}

/*
* ProcessFileDCS
*
* Purpose:
*
* Unpack DCS file to the buffer, caller must free it with HeapFree.
*
*/
_Success_(return == TRUE)
BOOL ProcessFileDCS(
    _In_ PVOID SourceFile,
    _In_ SIZE_T SourceFileSize,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize
)
{
    BOOL bResult = FALSE;
    COMPRESSOR_HANDLE hDecompressor = 0;
    BYTE* DataBufferPtr = NULL, * DataBuffer = NULL;

    PDCS_HEADER FileHeader = (PDCS_HEADER)SourceFile;
    PDCS_BLOCK Block;

    SIZE_T BytesRead;

    DWORD NumberOfBlocks = 0, i;
    DWORD BytesDecompressed, NextOffset;

    WCHAR szBuffer[MAX_PATH];

    do {
        SetLastError(0);

        if (!pCreateDecompressor(COMPRESS_RAW | COMPRESS_ALGORITHM_LZMS, NULL, &hDecompressor)) {
            //cuiPrintTexy(TEXT("\r\nError, while creating decompressor: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        if (FileHeader->UncompressedFileSize == 0) {
            //cuiPrintTexy(TEXT("\r\nError, UncompressedFileSize is 0"), TRUE);
            break;

        }

        if (FileHeader->NumberOfBlocks == 0) {
            //cuiPrintTexy(TEXT("\r\nError, NumberOfBlocks is 0"), TRUE);
            break;
        }

        DataBuffer = (BYTE*)malloc(FileHeader->UncompressedFileSize);
        memset(DataBuffer, 0, FileHeader->UncompressedFileSize);
        if (DataBuffer == NULL) {
            //cuiPrintTexy(TEXT("\r\nError, memory allocation failed: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        DataBufferPtr = DataBuffer;
        NumberOfBlocks = FileHeader->NumberOfBlocks;
        Block = (PDCS_BLOCK)FileHeader->FirstBlock;
        i = 1;

        BytesRead = 0;
        BytesDecompressed = 0;

        while (NumberOfBlocks > 0) {

            RtlSecureZeroMemory(szBuffer, sizeof(szBuffer));
            wcscpy(szBuffer, TEXT("\r\nDCS_BLOCK #"));
            //ultostr(i++, strend(szBuffer));
            //cuiPrintTexy(szBuffer, TRUE);

            wcscpy(szBuffer, TEXT(" Block->CompressedBlockSize\t"));
            //ultohex(Block->CompressedBlockSize, strend(szBuffer));
            //cuiPrintTexy(szBuffer, TRUE);

            wcscpy(szBuffer, TEXT(" Block->DecompressedBlockSize\t"));
            //ultohex(Block->DecompressedBlockSize, strend(szBuffer));
            //cuiPrintTexy(szBuffer, TRUE);

            if (BytesRead + Block->CompressedBlockSize > SourceFileSize) {

                //cuiPrintTexy(TEXT("\r\nError, compressed data size is bigger than file size."),
                   // TRUE);

                break;
            }

            if (BytesDecompressed + Block->DecompressedBlockSize > FileHeader->UncompressedFileSize) {

                //cuiPrintTexy(TEXT("\r\nError, uncompressed data size is bigger than known uncompressed file size."),
                  //  TRUE);

                break;
            }

            BytesDecompressed += Block->DecompressedBlockSize;

            bResult = pDecompress(hDecompressor,
                Block->CompressedData, Block->CompressedBlockSize - 4,
                (BYTE*)DataBufferPtr, Block->DecompressedBlockSize,
                NULL);

            if (!bResult) {
                //cuiPrintTexy(TEXT("\r\nError, decompression failure: "), FALSE);
                //cuiPrintTexyLastError(TRUE);
                break;
            }

            NumberOfBlocks--;
            if (NumberOfBlocks == 0)
                break;

            DataBufferPtr = (BYTE*)DataBufferPtr + Block->DecompressedBlockSize;
            NextOffset = Block->CompressedBlockSize + 4;
            Block = (DCS_BLOCK*)((BYTE*)Block + NextOffset);
            BytesRead += NextOffset;
        }

        *OutputFileBuffer = DataBuffer;
        *OutputFileBufferSize = FileHeader->UncompressedFileSize;

    } while (FALSE);

    if (hDecompressor != NULL)
        pCloseDecompressor(hDecompressor);

    return bResult;
}

/*
* ProcessFileDCM
*
* Purpose:
*
* Unpack DCM file to the buffer, caller must free it with HeapFree.
*
*/
_Success_(return == TRUE)
BOOL ProcessFileDCM(
    _In_ PVOID SourceFile,
    _In_ SIZE_T SourceFileSize,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize
)
{
    BOOL                bResult = FALSE;
    PDCM_HEADER         FileHeader = (PDCM_HEADER)SourceFile;

    PVOID               Data = NULL;
    SIZE_T              DataSize = 0;

    DELTA_INPUT         Source, Delta;
    DELTA_OUTPUT        Target;
    DELTA_HEADER_INFO   dhi;

    do {

        RtlSecureZeroMemory(&dhi, sizeof(DELTA_HEADER_INFO));
        Delta.lpStart = FileHeader->Data;
        Delta.uSize = SourceFileSize - 4;
        Delta.Editable = FALSE;
        if (!GetDeltaInfoB(Delta, &dhi)) {
            //cuiPrintTexy(T_ERRORDELTA, TRUE);
            SetLastError(ERROR_BAD_FORMAT);
            break;
        }

        RtlSecureZeroMemory(&Source, sizeof(DELTA_INPUT));

        Source.lpStart = WCP_SrcManifest;
        Source.uSize = sizeof(WCP_SrcManifest);

        RtlSecureZeroMemory(&Target, sizeof(DELTA_OUTPUT));

        bResult = ApplyDeltaB(DELTA_DEFAULT_FLAGS_RAW, Source, Delta, &Target);
        if (bResult) {

            Data = malloc(Target.uSize);
            memset(Data, 0, Target.uSize);
            if (Data) {
                RtlCopyMemory(Data, Target.lpStart, Target.uSize);
                DataSize = Target.uSize;
            }
            DeltaFree(Target.lpStart);
        }
        else {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        }

        *OutputFileBuffer = Data;
        *OutputFileBufferSize = DataSize;

    } while (FALSE);

    return bResult;
}

/*
* ProcessTargetFile
*
* Purpose:
*
* Read input file, depending on data type call dedicated decompressing handler.
*
*/
_Success_(return == TRUE)
BOOL ProcessTargetFile(
    _In_ LPCWSTR lpTargetFileName,
    _Out_ PVOID * OutputFileBuffer,
    _Out_ PSIZE_T OutputFileBufferSize,
    _In_opt_ LPWSTR lpDeltaFileName
)
{
    BOOL bResult = FALSE;
    HANDLE hFile = INVALID_HANDLE_VALUE, hFileMapping = NULL;
    PDWORD MappedFile = NULL;
    LARGE_INTEGER FileSize;
    CFILE_TYPE ft;

    WCHAR szBuffer[MAX_PATH];

    do {

        SetLastError(0);

        hFile = CreateFile(lpTargetFileName,
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL,
            OPEN_EXISTING,
            0, NULL);

        if (hFile == INVALID_HANDLE_VALUE) {
            //cuiPrintTexy(TEXT("Error openning source file: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        FileSize.QuadPart = 0;
        if (!GetFileSizeEx(hFile, &FileSize)) {
            //cuiPrintTexy(TEXT("Error query file size: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        RtlSecureZeroMemory(&szBuffer, sizeof(szBuffer));
        wcscpy(szBuffer, TEXT("File size\t\t"));
        //ultostr(FileSize.LowPart, strend(szBuffer));
        wcscat(szBuffer, TEXT(" bytes"));
        //cuiPrintTexy(szBuffer, TRUE);

        if (FileSize.QuadPart < 8) {
            //cuiPrintTexy(TEXT("File size is too small."), TRUE);
            break;
        }

        hFileMapping = CreateFileMapping(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
        if (hFileMapping == NULL) {
            //cuiPrintTexy(TEXT("File mapping error: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        MappedFile = (PDWORD)MapViewOfFile(hFileMapping, PAGE_READWRITE, 0, 0, 0);
        if (MappedFile == NULL) {
            //cuiPrintTexy(TEXT("Map view of file error: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
            break;
        }

        ft = GetTargetFileType(MappedFile);
        if (ft == ftUnknown) {
            //cuiPrintTexy(TEXT("File format is unknown."), TRUE);
            break;
        }

        switch (ft) {

        case ftMZ:
            bResult = ProcessFileMZ(MappedFile, FileSize.LowPart, OutputFileBuffer, OutputFileBufferSize);
            //cuiPrintTexy(TEXT("FileType: MZ, file will be copied"), TRUE);
            break;

        case ftDCH:
            //cuiPrintTexy(TEXT("FileType: DCH1 "), FALSE);
            //cuiPrintTexy(T_UNSUPFORMAT, TRUE);
            break;

        case ftDCX:
            //cuiPrintTexy(TEXT("FileType: DCX1 "), FALSE);
            //cuiPrintTexy(T_UNSUPFORMAT, TRUE);
            break;

        case ftDCD:
            if (lpDeltaFileName) {
                PrintDataHeader(ft, MappedFile, FileSize.LowPart);
                bResult = ProcessFileDCD(MappedFile, FileSize.LowPart, lpDeltaFileName, OutputFileBuffer, OutputFileBufferSize);
            }
            break;

        case ftDCM:
            PrintDataHeader(ft, MappedFile, FileSize.LowPart);
            bResult = ProcessFileDCM(MappedFile, FileSize.LowPart, OutputFileBuffer, OutputFileBufferSize);
            break;

        case ftDCN:
            PrintDataHeader(ft, MappedFile, FileSize.LowPart);
            bResult = ProcessFileDCN(MappedFile, FileSize.LowPart, OutputFileBuffer, OutputFileBufferSize);
            break;

        case ftDCS:

            if (g_bCabinetInitSuccess == FALSE) {
                //cuiPrintTexy(TEXT("\r\nRequired Cabinet API are missing, cannot decompress this file."), TRUE);
                break;
            }

            PrintDataHeader(ft, MappedFile, FileSize.LowPart);
            bResult = ProcessFileDCS(MappedFile, FileSize.LowPart, OutputFileBuffer, OutputFileBufferSize);
            break;

        default:
            bResult = FALSE;
            break;
        }

    } while (FALSE);

    if (MappedFile != NULL)
        UnmapViewOfFile((LPCVOID)MappedFile);

    if (hFileMapping != NULL)
        CloseHandle(hFileMapping);

    if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);

    return bResult;
}

/*
* InitCabinetDecompressionAPI
*
* Purpose:
*
* Get Cabinet API decompression function addresses.
* Windows 7 lack of their support.
*
*/
BOOL InitCabinetDecompressionAPI(
    VOID
)
{
    pDecompress = (pfnDecompress)GetProcAddress(hCabinetDll, "Decompress");
    if (pDecompress == NULL)
        return FALSE;

    pCreateDecompressor = (pfnCreateDecompressor)GetProcAddress(hCabinetDll, "CreateDecompressor");
    if (pCreateDecompressor == NULL)
        return FALSE;

    pCloseDecompressor = (pfnCloseDecompressor)GetProcAddress(hCabinetDll, "CloseDecompressor");
    if (pCloseDecompressor == NULL)
        return FALSE;

    return TRUE;
}

/*
* ProcessTargetFileAndWriteOutput
*
* Purpose:
*
* Expand file.
*
*/
UINT ProcessTargetFileAndWriteOutput(
    _In_ LPWSTR szSourceFile,
    _In_ LPWSTR szDestinationFile
)
{
    PVOID   OutputBuffer = NULL;
    SIZE_T  OutputBufferSize = 0;
    UINT    uResult = ERROR_SUCCESS;

    //cuiPrintTexy(szSourceFile, FALSE);
    //cuiPrintTexy(TEXT(" => "), FALSE);
    //cuiPrintTexy(szDestinationFile, TRUE);

    if (ProcessTargetFile(szSourceFile, &OutputBuffer, &OutputBufferSize, NULL)) {
        if (supWriteBufferToFile(szDestinationFile, OutputBuffer, (DWORD)OutputBufferSize)) {
            //cuiPrintTexy(TEXT("Operation Successful"), TRUE);
        }
        else {
            //cuiPrintTexy(TEXT("Error, write file: "), FALSE);
            //cuiPrintTexyLastError(TRUE);
        }
        if (OutputBuffer) free(OutputBuffer);
    }
    else {
        uResult = ERROR_INTERNAL_ERROR;
    }
    return uResult;
}

/*
* ProcessTargetDirectory
*
* Purpose:
*
* Recursively process given directory.
*
*/
UINT ProcessTargetDirectory(
    _In_ LPWSTR SourcePath,
    _In_ LPWSTR DestinationPath
)
{
    HANDLE h;
    WIN32_FIND_DATA data;
    UINT  uResult = ERROR_SUCCESS;

    LPWSTR lpTemp = NULL, lpSourceChildPath = NULL, lpDestChildPath = NULL;
    SIZE_T memIO, cDataLen, SourcePathLength, DestinationPathLength;

    SourcePathLength = wcslen(SourcePath) * sizeof(WCHAR);
    DestinationPathLength = wcslen(DestinationPath) * sizeof(WCHAR);

    memIO = SourcePathLength + (MAX_PATH * sizeof(WCHAR));
    lpTemp = (LPWSTR)malloc(memIO);
    memset(lpTemp, 0, memIO);
    if (lpTemp == NULL)
        return ERROR_OUTOFMEMORY;

    wcscpy(lpTemp, SourcePath);
    wcscat(lpTemp, TEXT("*.*"));

    h = FindFirstFile(lpTemp, &data); //lpTemp = c:\windows\*.*
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (IsDirWithWFD(data)) {
                if (ValidDir(data)) {

                    cDataLen = wcslen(data.cFileName) * sizeof(WCHAR);
                    memIO = SourcePathLength + cDataLen + (MAX_PATH * sizeof(WCHAR));
                    lpSourceChildPath = (LPWSTR)malloc(memIO);
                    memset(lpSourceChildPath, 0, memIO);
                    memIO = DestinationPathLength + cDataLen + (MAX_PATH * sizeof(WCHAR));
                    lpDestChildPath = (LPWSTR)malloc(memIO);
                    memset(lpDestChildPath, 0, memIO);

                    if (lpSourceChildPath && lpDestChildPath) {

                        wcscpy(lpSourceChildPath, SourcePath);
                        wcscat(lpSourceChildPath, data.cFileName);
                        wcscat(lpSourceChildPath, TEXT("\\"));

                        wcscpy(lpDestChildPath, DestinationPath);
                        wcscat(lpDestChildPath, data.cFileName);
                        wcscat(lpDestChildPath, TEXT("\\"));

                        if (!CreateDirectory(lpDestChildPath, NULL) && !PathFileExists(lpDestChildPath)) {
                            //cuiPrintTexy(TEXT("SXSEXP: unable to create directory "), FALSE);
                            //cuiPrintTexy(lpDestChildPath, TRUE);
                            uResult = ERROR_DIRECTORY;
                            break;
                        }
                        uResult = ProcessTargetDirectory(lpSourceChildPath, lpDestChildPath);

                        free(lpDestChildPath);
                        free(lpSourceChildPath);
                    }
                }
            }
            else {
                cDataLen = wcslen(data.cFileName) * sizeof(WCHAR);
                memIO = SourcePathLength + cDataLen + (MAX_PATH * sizeof(WCHAR));
                lpSourceChildPath = (LPWSTR)malloc(memIO);
                memset(lpSourceChildPath, 0, memIO);

                memIO = DestinationPathLength + cDataLen + (MAX_PATH * sizeof(WCHAR));
                lpDestChildPath = (LPWSTR)malloc(memIO);
                memset(lpDestChildPath, 0, memIO);

                if (lpSourceChildPath && lpDestChildPath) {

                    wcscpy(lpSourceChildPath, SourcePath);
                    wcscat(lpSourceChildPath, data.cFileName);

                    wcscpy(lpDestChildPath, DestinationPath);
                    wcscat(lpDestChildPath, data.cFileName);

                    uResult = ProcessTargetFileAndWriteOutput(lpSourceChildPath, lpDestChildPath);

                    free(lpDestChildPath);
                    free(lpSourceChildPath);
                }
            }

        } while (FindNextFile(h, &data));

        FindClose(h);
    }

    free(lpTemp);
    return uResult;
}

/*
* ProcessTargetPath
*
* Purpose:
*
* Expand files in given directory and subdirectories or just a file.
*
*/
UINT ProcessTargetPath(
    _In_ LPCWSTR SourcePath,
    _In_ LPCWSTR DestinationPath
)
{
    LPWSTR lpSourceTempPath, lpDestTempPath;
    SIZE_T memIO;
    UINT uResult = ERROR_SUCCESS;

    memIO = (MAX_PATH + wcslen(SourcePath)) * sizeof(WCHAR);
    lpSourceTempPath = (LPWSTR)malloc(memIO);
    memset(lpSourceTempPath, 0, memIO);
    if (lpSourceTempPath == NULL)
        return ERROR_OUTOFMEMORY;

    memIO = (MAX_PATH + wcslen(DestinationPath)) * sizeof(WCHAR);
    lpDestTempPath = (LPWSTR)malloc(memIO);
    memset(lpDestTempPath, 0, memIO);
    if (lpDestTempPath == NULL) {
        free(lpSourceTempPath);
        return ERROR_OUTOFMEMORY;
    }

    wcscpy(lpSourceTempPath, SourcePath);
    wcscpy(lpDestTempPath, DestinationPath);

    if (IsDir(lpSourceTempPath) && IsDir(lpDestTempPath)) {

        if (lpSourceTempPath[wcslen(lpSourceTempPath) - 1] != TEXT('\\'))
            wcscat(lpSourceTempPath, TEXT("\\"));

        if (lpDestTempPath[wcslen(lpDestTempPath) - 1] != TEXT('\\'))
            wcscat(lpDestTempPath, TEXT("\\"));

        uResult = ProcessTargetDirectory(lpSourceTempPath, lpDestTempPath);
    }
    else if (!IsDir(lpSourceTempPath)) {
        uResult = ProcessTargetFileAndWriteOutput(lpSourceTempPath, lpDestTempPath);
    }
    else {
        //cuiPrintTexy(TEXT("SXSEXP: invalid paths specified"), TRUE);
        uResult = ERROR_INVALID_PARAMETER;
    }

    free(lpSourceTempPath);
    free(lpDestTempPath);

    return uResult;
}

/*
* DCDMode
*
* Purpose:
*
* Special routine to process DCD file type as it requires special approach.
*
*/
UINT DCDMode(
    _In_ LPWSTR srcpath,
    _In_ LPWSTR deltapath,
    _In_ LPWSTR destpath
)
{
    DWORD   dwTmp = 0;

    PVOID   OutputBuffer = NULL;
    SIZE_T  OutputBufferSize = 0;

    UINT    uResult = ERROR_SUCCESS;

    if ((!PathFileExists(srcpath))) {
        return ERROR_INVALID_PARAMETER;
    }

    //
    //  Source Delta File.
    //
    if ((dwTmp == 0) || (!PathFileExists(deltapath))) {
        return ERROR_INVALID_PARAMETER;
    }

    //
    //  Destination File.
    //
    if (dwTmp == 0) {
        return ERROR_INVALID_PARAMETER;
    }

    if (ProcessTargetFile(deltapath, &OutputBuffer, &OutputBufferSize, srcpath)) {
        if (supWriteBufferToFile(destpath, OutputBuffer, (DWORD)OutputBufferSize)) {
            uResult = ERROR_SUCCESS;
        }
        else {
            uResult = ERROR_INTERNAL_ERROR;
        }
        if (OutputBuffer) free(OutputBuffer);
    }

    return uResult;
}

/*
* DecompressOrCopy
*
*/
HRESULT DecompressOrCopy(LPCWSTR srcpath, LPCWSTR targetpath)
{
    UINT    uResult = ERROR_SUCCESS;
    if (!PathFileExists(srcpath)) {
        return 0x80070002;
    }

    if (!hCabinetDll) {
        wchar_t szBuffer[260];
        RtlSecureZeroMemory(szBuffer, sizeof(szBuffer));
        if (GetSystemDirectory(szBuffer, MAX_PATH) == 0) {
            return 0x80070003;
        }
        else {
            wcscat(szBuffer, TEXT("\\cabinet.dll"));
        }
        hCabinetDll = LoadLibrary(szBuffer);
        if (hCabinetDll == NULL) {
            return 0x80070004;
        }
    }
    if (!g_bCabinetInitSuccess) {
        g_bCabinetInitSuccess = InitCabinetDecompressionAPI();
    }
    uResult = ProcessTargetPath(srcpath, targetpath);
    if (uResult != 0) { 
        uResult = CopyFileW(srcpath, targetpath, 1);
    }
    //if (hCabinetDll != NULL) FreeLibrary(hCabinetDll);

    //if (g_Heap != NULL) HeapDestroy(g_Heap);

    return uResult;
}

