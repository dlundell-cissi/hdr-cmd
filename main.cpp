#include "hdr-cmd.h"

#include <iostream>

// cl /EHsc /utf-8 main.cpp /Fe:hdr-cmd.exe

// Is OS Windows 10 1803 (build 17134) or later?
bool IsWindows10RS3OrLater()
{
	HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
	if (!hNtdll) return false;

	using RtlGetVersionFn = HRESULT(__stdcall*)(PRTL_OSVERSIONINFOEXW);
	auto pfn = reinterpret_cast<RtlGetVersionFn>(
		GetProcAddress(hNtdll, "RtlGetVersion"));
	if (!pfn) return false;

	RTL_OSVERSIONINFOEXW vi = {};
	vi.dwOSVersionInfoSize = sizeof(vi);
	return (pfn(&vi) == 0) && (vi.dwBuildNumber >= 17134);
}


struct AppContext {
	std::wstring exeName;
	std::vector<cissikatt::ActiveDisplay> displays;
	int primaryIdx;

	AppContext()
	{
		exeName = GetCurrentExeName();

		displays = cissikatt::GetActiveDisplays();
		if (displays.empty())
		{
			std::wcout << L"Error: No displays found. How are you even reading this?\n";
			std::exit(EXIT_FAILURE);
		}

		primaryIdx = cissikatt::GetPrimaryDisplayIndex(displays);
		if (primaryIdx < 0)
		{
			std::wcout << L"Error: No primary display found. Curious.\n";
			std::exit(EXIT_FAILURE);
		}
	}

	void PrintDisplays() const
	{
		for (size_t i = 0; i < displays.size(); ++i)
		{
			bool isActive = cissikatt::GetHDRStatus(displays.at(i));
			std::wstring displayName = cissikatt::GetDisplayName(displays.at(i));
			bool isPrimary = (static_cast<int>(i) == primaryIdx);

			std::wcout << L"[" << i + 1 << L"] " << displayName
				<< (isActive ? L" HDR: 1" : L" HDR: 0")
				<< (isPrimary ? L" (Primary)" : L"") << L"\n";
		}
	}

	void PrintUsage() const
	{
		if (displays.size() == 1)
			std::wcout << L"\nUsage: " << exeName << L" [Display number: 1] [0, 1 or t]\nExample: '" << exeName << L" 1 1'\n";
		else
			std::wcout << L"\nUsage: " << exeName << L" [Display number: 1-" << displays.size() << L"] [0, 1 or t]\nExample: '" << exeName << L" 1 1'\n";
		std::wcout << L"\nOperate on primary screen: Rename file to 'hdr-on.exe', 'hdr-off.exe' or 'hdr-toggle.exe'\n";
	}

	// Get the executable filename via GetModuleFileNameW
	std::wstring GetCurrentExeName() const
	{
		wchar_t path[MAX_PATH];
		if (GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)) == 0)
			return L"";

		std::wstring wname(path);
		size_t lastSlash = wname.find_last_of(L"\\\\/");
		std::wstring wfilename = (lastSlash == std::wstring::npos) ? wname : wname.substr(lastSlash + 1);
		return wfilename;
	}

	bool ToggleHDR(const cissikatt::ActiveDisplay& display) const
	{
		return cissikatt::SetHDR(display, !cissikatt::GetHDRStatus(display));
	}

	[[noreturn]] void ExitDisplay() const
	{
		PrintDisplays();
		std::wcerr << L"\n";
		std::wcerr << L"Error: Display number must be 1-" << displays.size() << L"\n";
		PrintUsage();
		std::exit(EXIT_FAILURE);
	}

	[[noreturn]] void ExitState() const
	{
		PrintDisplays();
		std::wcerr << L"\n";
		std::wcerr << L"Error: State must be 0, 1 or t\n";
		PrintUsage();
		std::exit(EXIT_FAILURE);
	}

	[[noreturn]] void ExitSet() const
	{
		std::wcerr << L"Error: Failed to set HDR\n";
		std::exit(EXIT_FAILURE);
	}
};


int main(int argc, char* argv[])
{
	if (!IsWindows10RS3OrLater())
	{
		std::wcerr << L"Error: Requires Windows 10 1803 (build 17134) or later.\n";
		return EXIT_FAILURE;
	}

	AppContext ctx;

	////////////////////////////////////////////////////////////////////////////
	//
	// Automation mode. Run according to exe name operating on the primary display
	// Arguments don't matter
	//
	////////////////////////////////////////////////////////////////////////////
	if (ctx.exeName.rfind(L"hdr-on", 0) == 0)
	{
		if (!cissikatt::SetHDR(ctx.displays.at(ctx.primaryIdx), true))
			ctx.ExitSet();
		return EXIT_SUCCESS;
	}
	else if (ctx.exeName.rfind(L"hdr-off", 0) == 0)
	{
		if (!cissikatt::SetHDR(ctx.displays.at(ctx.primaryIdx), false))
			ctx.ExitSet();
		return EXIT_SUCCESS;
	}
	else if (ctx.exeName.rfind(L"hdr-toggle", 0) == 0)
	{
		if (!ctx.ToggleHDR(ctx.displays.at(ctx.primaryIdx)))
			ctx.ExitSet();
		return EXIT_SUCCESS;
	}

	////////////////////////////////////////////////////////////////////////////
	//
	// Manual mode
	//
	////////////////////////////////////////////////////////////////////////////

	//
	// Check for bad input
	//
	if (argc != 3)
	{
		// Invalid arguments
		ctx.PrintDisplays();
		ctx.PrintUsage();
		return EXIT_FAILURE;
	}

	int displayIdx, displayNum = -1;
	const std::string wantHdrState = argv[2];

	try
	{
		displayNum = std::stoi(argv[1]); // Human readable display number
		displayIdx = displayNum - 1; // Index is zero based
	}
	catch (const std::exception&)
	{
		ctx.ExitDisplay(); // Display number is malformed
	}

	if (displayIdx < 0 || displayIdx >= static_cast<int>(ctx.displays.size()))
		ctx.ExitDisplay(); // Display number out of range

	//
	// Try to set hdr state
	//
	bool success = false;
	if (wantHdrState == "0")
		success = cissikatt::SetHDR(ctx.displays[displayIdx], false);
	else if (wantHdrState == "1")
		success = cissikatt::SetHDR(ctx.displays[displayIdx], true);
	else if (wantHdrState == "t")
		success = ctx.ToggleHDR(ctx.displays[displayIdx]);
	else
		ctx.ExitState();

	if (!success)
		ctx.ExitSet();

	return EXIT_SUCCESS;
}
