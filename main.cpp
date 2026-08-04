#include "hdr-cmd.h"

#include <iostream>

// To compile
// > winget install -e --id Microsoft.VisualStudio.BuildTools
// > msbuild -maxCpuCount -noLogo /p:Configuration=Release
//
// or
//
// > rc.exe hdr-cmd.rc
// > cl /EHsc /utf-8 /O1 /MT main.cpp hdr-cmd.res /link /OPT:REF /OPT:ICF /out:hdr-cmd.exe
//
// To use with a shortcut and a shortcut key perhaps
// > cl /EHsc /utf-8 /O1 /MT main.cpp hdr-cmd.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /out:hdr-on.exe
// > cl /EHsc /utf-8 /O1 /MT main.cpp hdr-cmd.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /out:hdr-off.exe
// > cl /EHsc /utf-8 /O1 /MT main.cpp hdr-cmd.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /out:hdr-toggle.exe
// 
// > winget install -e --id Xmake-io.Xmake
// > xmake f -m minsizerel -a x64
// > xmake
//
// >winget install -e --id Kitware.CMake
// > cmake -B build -A x64
// > cmake --build build --config MinSizeRel --parallel
//
// Alternative
// > winget install -e --id BrechtSanders.WinLibs.MCF.UCRT
// > g++ main.cpp -o hdr-cmd.exe -static-libstdc++ -static-libgcc -static



// Is OS Windows 10 1803 (build 17134) or later?
bool IsWindows10RS3OrLater()
{
	const HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
	if (!hNtdll) return false;

	using RtlGetVersionFn = HRESULT(__stdcall*)(PRTL_OSVERSIONINFOEXW);
	const auto pfn = reinterpret_cast<RtlGetVersionFn>(
		GetProcAddress(hNtdll, "RtlGetVersion"));
	if (!pfn) return false;

	RTL_OSVERSIONINFOEXW vi = {};
	vi.dwOSVersionInfoSize = sizeof(vi);
	return (pfn(&vi) == 0) && (vi.dwBuildNumber >= 17134);
}

// Get the executable filename via GetModuleFileNameW
std::wstring GetCurrentExeName()
{
	wchar_t path[MAX_PATH];
	if (GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)) == 0)
		return L"";

	const std::wstring wname(path);
	const size_t lastSlash = wname.find_last_of(L"\\\\/");
	const std::wstring wfilename = (lastSlash == std::wstring::npos) ? wname : wname.substr(lastSlash + 1);
	return wfilename;
}

bool ToggleHDR(const cissikatt::ActiveDisplay& display)
{
	return cissikatt::SetHDR(display, !cissikatt::GetHDRStatus(display));
}


struct AppContext {
	const std::wstring exeName;
	const std::vector<cissikatt::ActiveDisplay> displays;
	const int primaryIdx;

	AppContext()
			: exeName(GetCurrentExeName()),
			  displays(cissikatt::GetActiveDisplays()),
			  primaryIdx(cissikatt::GetPrimaryDisplayIndex(displays))
	{
	}


	// Print available displays
	void PrintDisplays() const
	{
		const HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
		if (hOut != INVALID_HANDLE_VALUE)
		{
			DWORD dwMode = 0;
			if (GetConsoleMode(hOut, &dwMode))
			{
				dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
				SetConsoleMode(hOut, dwMode);
			}
		}

		// ANSI colors
		const std::wstring RESET   = L"\033[0m";
		const std::wstring GREEN   = L"\033[32m";  // fg: primary display
		const std::wstring RED_BG  = L"\033[41m";  // bg: HDR not supported

		for (size_t i = 0; i < displays.size(); ++i)
		{
			const auto& display = displays.at(i);
			const bool hdrActive = cissikatt::GetHDRStatus(display);
			const bool isPrimary = (static_cast<int>(i) == primaryIdx);

			// fg and bg are independent, so they stack:
			// non-HDR-capable -> red bg, primary -> green fg, both -> green fg on red bg.
			if (!display.isHdrCapable)
				std::wcout << RED_BG;
			if (isPrimary)
				std::wcout << GREEN;

			// Number and name
			std::wcout << L"[" << i + 1 << L"] " << cissikatt::GetDisplayName(display);

			// Not supported or state
			if (!display.isHdrCapable)
				std::wcout << L" HDR: Not supported";
			else
			{
				if (hdrActive)
					std::wcout << L" HDR: 1";
				else
					std::wcout << L" HDR: 0";
			}

			// Add primary
			if (isPrimary)
				std::wcout << L" [Primary]";

			std::wcout << RESET << L"\n" ;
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

	const AppContext ctx;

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
		if (!ToggleHDR(ctx.displays.at(ctx.primaryIdx)))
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

	int displayIdx;
	const std::string wantHdrState = argv[2];

	try
	{
		const int displayNum = std::stoi(argv[1]); // Human readable display number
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
		success = ToggleHDR(ctx.displays[displayIdx]);
	else
		ctx.ExitState();

	if (!success)
		ctx.ExitSet();

	return EXIT_SUCCESS;
}
