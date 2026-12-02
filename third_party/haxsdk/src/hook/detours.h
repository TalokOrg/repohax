/////////////////////////////////////////////////////////////////////////////
//
//  Detours Disassembler (detours.h of detours.lib)
//
//  Microsoft Research Detours Package, Version 4.0.1
//
//  Copyright (c) Microsoft Corporation.  All rights reserved.
//

#pragma once
#ifndef _DETOURS_H_
#define _DETOURS_H_

#define DETOURS_X64
#define DETOURS_VERSION     0x4c0c1

#include <windows.h>

#define DETOUR_INSTRUCTION_TARGET_NONE          ((PVOID)0)
#define DETOUR_INSTRUCTION_TARGET_DYNAMIC       ((PVOID)(LONG_PTR)-1)

#ifdef __cplusplus
extern "C" {
#endif

PVOID WINAPI DetourCopyInstruction(PVOID pDst,
                                   PVOID *ppDstPool,
                                   PVOID pSrc,
                                   PVOID *ppTarget,
                                   LONG *plExtra);

// BOOL WINAPI DetourSetCodeModule(HMODULE hModule,
//                                 BOOL fLimitReferencesToModule);

#define DETOUR_OFFLINE_LIBRARY(x) \
PVOID WINAPI DetourCopyInstruction##x(PVOID pDst, \
                                      PVOID *ppDstPool, \
                                      PVOID pSrc, \
                                      PVOID *ppTarget, \
                                      LONG *plExtra); \
\
BOOL WINAPI DetourSetCodeModule##x(HMODULE hModule, \
                                   BOOL fLimitReferencesToModule);

DETOUR_OFFLINE_LIBRARY(X86)
DETOUR_OFFLINE_LIBRARY(X64)
DETOUR_OFFLINE_LIBRARY(ARM)
DETOUR_OFFLINE_LIBRARY(ARM64)
DETOUR_OFFLINE_LIBRARY(IA64)

#undef DETOUR_OFFLINE_LIBRARY

#ifdef __cplusplus
}
#endif

#endif
