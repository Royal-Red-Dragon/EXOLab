#ifndef ML_WIN_H
#define ML_WIN_H
#include <stdint.h>
/* Minimal Win32 declarations so the project can compile with only the
   SDK headers + Zig; no dependence on a host's MinGW SDK installation. */
#define ML_WIN __declspec(dllimport)
#define ML_CALL __stdcall
#define ML_FILE_READ 0x80000000u
#define ML_FILE_WRITE 0x40000000u
#define ML_CREATE_ALWAYS 2u
#define ML_OPEN_EXISTING 3u
#define ML_FILE_NORMAL 0x80u
#define ML_FILE_SHARE_READ 1u
#define ML_MOVE_REPLACE 1u
#define ML_MOVE_WRITE_THROUGH 8u
#define ML_INVALID_HANDLE ((void*)(intptr_t)-1)
ML_WIN void* ML_CALL CreateFileA(const char*,unsigned long,unsigned long,void*,unsigned long,unsigned long,void*);
ML_WIN int ML_CALL ReadFile(void*,void*,unsigned long,unsigned long*,void*);
ML_WIN int ML_CALL WriteFile(void*,const void*,unsigned long,unsigned long*,void*);
ML_WIN int ML_CALL CloseHandle(void*);
ML_WIN unsigned long ML_CALL GetEnvironmentVariableA(const char*,char*,unsigned long);
ML_WIN int ML_CALL CreateDirectoryA(const char*,void*);
ML_WIN int ML_CALL MoveFileExA(const char*,const char*,unsigned long);
ML_WIN int ML_CALL DeleteFileA(const char*);
ML_WIN void *ML_CALL GetModuleHandleA(const char*);
ML_WIN void *ML_CALL LoadLibraryA(const char*);
ML_WIN void *ML_CALL GetProcAddress(void*,const char*);
#endif
