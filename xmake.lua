includes("lib/commonlibsf")
set_project("CharacterCreator_ControllerCompatibility")
set_version("1.0.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")
add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")

target("CharacterCreator_ControllerCompatibility")
    add_rules("commonlibsf.plugin", {
        name = "CharacterCreator_ControllerCompatibility",
        author = "VexenDeimos",
        description = "Native PlayStation and Xbox controller support for Starfield Character Creator"
    })
    add_files("src/main.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    set_pcxxheader("src/pch.h")

target("CharacterCreatorProbeTests")
    set_kind("binary")
    set_default(false)
    add_files("tests/probe_test.cpp")
    add_includedirs("src")


target("CharacterCreatorPresetTests")
    set_kind("binary")
    set_default(false)
    add_files("tests/preset_test.cpp")
    add_includedirs("src")


target("CharacterCreatorKeyboardTests")
    set_kind("binary")
    set_default(false)
    add_files("tests/keyboard_test.cpp")
    add_includedirs("src")
