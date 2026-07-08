#pragma once
#define WIN32_LEAN_AND_MEAN

#ifndef UNICODE
#define UNICODE
#endif

// Require NTDDI_WIN11_GA — HDR structs are gated behind that in wingdi.h
// even though the APIs themselves work on Windows 10 1803+ (build 17134).
// Note: _WIN32_WINNT stays at WIN10; Win11 distinction is via NTDDI_VERSION only.
#define WINVER _WIN32_WINNT_WIN10
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#define NTDDI_VERSION NTDDI_WIN11_GA

#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

#pragma comment(lib, "user32.lib")

#if NTDDI_VERSION < NTDDI_WIN11_GA
#error "Windows 11 SDK is required — HDR structs are gated behind NTDDI_WIN11_GA in wingdi.h"
#endif


namespace cissikatt
{

struct ActiveDisplay {
	LUID adapterId;
	UINT32 targetId;
	UINT32 sourceId; // Needed to match against the primary display
};

// Context passed into the EnumDisplayMonitors callback
struct MonitorEnumContext {
	std::wstring primaryDeviceName;
};

// Callback that EnumDisplayMonitors invokes for each connected display
inline BOOL CALLBACK MonitorEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lParam)
{
	auto* ctx = reinterpret_cast<MonitorEnumContext*>(lParam);
	MONITORINFOEXW info = {};
	info.cbSize = sizeof(info);
	if (GetMonitorInfoW(hMon, &info) && (info.dwFlags & MONITORINFOF_PRIMARY))
	{
		ctx->primaryDeviceName = info.szDevice;
		return FALSE; // Found the primary display, stop enumeration
	}
	return TRUE; // Keep searching
}

// Get the GDI name (\\.\DISPLAYx) of the primary display
inline std::wstring GetPrimaryMonitorDeviceName()
{
	MonitorEnumContext ctx;
	EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc, reinterpret_cast<LPARAM>(&ctx));
	return ctx.primaryDeviceName;
}

// Get the GDI name for a given source, so we can match against the primary display
inline std::wstring GetSourceDeviceName(LUID adapterId, UINT32 sourceId)
{
	DISPLAYCONFIG_SOURCE_DEVICE_NAME sourceName = {};
	sourceName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
	sourceName.header.size = sizeof(sourceName);
	sourceName.header.adapterId = adapterId;
	sourceName.header.id = sourceId;

	if (DisplayConfigGetDeviceInfo(&sourceName.header) == ERROR_SUCCESS)
		return sourceName.viewGdiDeviceName;

	return L"";
}

// Find the index in the displays vector that corresponds to the primary display.
// Returns -1 if matching fails for any reason.
inline int GetPrimaryDisplayIndex(const std::vector<ActiveDisplay>& displays)
{
	std::wstring primaryName = GetPrimaryMonitorDeviceName();

	for (size_t i = 0; i < displays.size(); ++i)
	{
		if (GetSourceDeviceName(displays[i].adapterId, displays[i].sourceId) == primaryName)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

// Like EnumDisplayDevices (\\.\DISPLAY1, \\.\DISPLAY2 etc.)
inline bool CompareDisplaysByGdiName(const ActiveDisplay& a, const ActiveDisplay& b)
{
	std::wstring nameA = GetSourceDeviceName(a.adapterId, a.sourceId);
	std::wstring nameB = GetSourceDeviceName(b.adapterId, b.sourceId);
	return nameA < nameB;
}

// Get all active display paths
inline std::vector<ActiveDisplay> GetActiveDisplays()
{
	std::vector<ActiveDisplay> result;
	UINT32 pathCount = 0, modeCount = 0;

	if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) == ERROR_SUCCESS)
	{
		std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
		std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);

		// Need QueryDisplayConfig for Adapter LUID, Target ID
		if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) == ERROR_SUCCESS)
		{
			for (UINT32 i = 0; i < pathCount; ++i)
			{
				// Check that the path is active and valid
				if (paths[i].targetInfo.id != 0xFFFFFFFF)
				{
					result.push_back({ paths[i].targetInfo.adapterId, paths[i].targetInfo.id, paths[i].sourceInfo.id });
				}
			}
			std::sort(result.begin(), result.end(), CompareDisplaysByGdiName);
		}
	}

	return result;
}

// Human readable name for the display
inline std::wstring GetDisplayName(const ActiveDisplay& display)
{
	DISPLAYCONFIG_TARGET_DEVICE_NAME targetName = {};
	targetName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
	targetName.header.size = sizeof(targetName);
	targetName.header.adapterId = display.adapterId;
	targetName.header.id = display.targetId;

	if (DisplayConfigGetDeviceInfo(&targetName.header) == ERROR_SUCCESS)
	{
		// Use name if not empty
		if (targetName.monitorFriendlyDeviceName[0] != L'\0')
		{
			return targetName.monitorFriendlyDeviceName;
		}
	}
	return L"Unknown display";
}

// HDR status for the display
inline bool GetHDRStatus(const ActiveDisplay& display)
{
	DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 getColorInfo2 = {};
	getColorInfo2.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2);
	getColorInfo2.header.size = sizeof(getColorInfo2);
	getColorInfo2.header.adapterId = display.adapterId;
	getColorInfo2.header.id = display.targetId;

	if (DisplayConfigGetDeviceInfo(&getColorInfo2.header) == ERROR_SUCCESS)
	{
		return getColorInfo2.activeColorMode == DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR;
	}
	return false;
}

// Enable or disable HDR for the display
inline bool SetHDR(const ActiveDisplay& display, bool enabled)
{
	DISPLAYCONFIG_SET_HDR_STATE setHdrState = {};
	setHdrState.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(DISPLAYCONFIG_DEVICE_INFO_SET_HDR_STATE);
	setHdrState.header.size = sizeof(setHdrState);
	setHdrState.header.adapterId = display.adapterId;
	setHdrState.header.id = display.targetId;
	setHdrState.enableHdr = enabled ? TRUE : FALSE;

	return DisplayConfigSetDeviceInfo(&setHdrState.header) == ERROR_SUCCESS;
}

} // namespace cissikatt
