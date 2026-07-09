set_project("hdr-cmd")

target("hdr-cmd")
    set_kind("binary")
    add_files("main.cpp")
    set_plat("windows")

	-- Mostly static linking
	set_runtimes("MT")
	add_ldflags("-static-libstdc++", "-static-libgcc", {plat = "windows"})

    after_build(function (target)
        local targetfile = target:targetfile()
        local targetdir = target:targetdir()

        local extra_names = {"hdr-on.exe", "hdr-off.exe", "hdr-toggle.exe"}

        for _, name in ipairs(extra_names) do
            local dest = path.join(targetdir, name)
            os.cp(targetfile, dest)
            cprint("${green}[after_build]:${clear} %s", dest)
        end
    end)

	-- xmake 3.0.9 chokes on its own directories with attrib R
	before_clean(function (target)
			-- in this case the directory is called "build", maybe not always
			if os.host() == "windows" and os.exists("build") then
				-- Remove stupid attribs recursively (/d)
				os.exec("attrib -r -s build\\* /s /d")
			end
		end)

	-- Also remove the copies
    after_clean(function (target)
        local targetdir = target:targetdir()
        local extra_names = {"hdr-on.exe", "hdr-off.exe", "hdr-toggle.exe"}

        for _, name in ipairs(extra_names) do
            local dest = path.join(targetdir, name)
            if os.exists(dest) then
                os.rm(dest, {force = true})
                cprint("${red}[after_clean]:${clear} Deleted %s", dest)
            end
        end
    end)
