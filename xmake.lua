-- include subprojects
includes("lib/commonlibsse")

-- set project constants
set_project("QuickSelectPad")
set_version("1.0.0")
set_license("MIT")
set_languages("c++23")
set_warnings("allextra")

-- add common rules
add_rules("mode.debug", "mode.releasedbg")

-- define targets
target("QuickSelectPad")
    add_deps("commonlibsse")

    -- add commonlibsse plugin
    add_rules("commonlibsse.plugin", {
        name = "QuickSelectPad",
        author = "QuickSelect",
        description = "Sends Xbox controller buttons to the QuickSelect mod",
        email = "none@example.com"
    })

    -- add src files
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")
