#pragma once

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <dxgi1_5.h>
#include <d3d11.h>
#include <d3d12.h>
#include <shellapi.h>

#undef LoadIcon

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Shlwapi.lib")

#include <haxsdk/include.h>
#include <haxsdk/unity/unity.h>
#include <haxsdk/hook/hook.h>