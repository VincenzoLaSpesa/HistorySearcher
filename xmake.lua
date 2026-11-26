add_rules("mode.debug", "mode.release")

add_requires("ftxui", {configs = {shared = false, lto = true}})
add_requires("taywee_args")

target("HistorySearch")
    set_kind("binary")
    set_default(true)
    set_languages("c++20")
    add_includedirs("include")
    add_headerfiles("include/**.hpp")
    add_files("src/*.cpp")
    add_packages("ftxui", "taywee_args")

    if is_mode("release") then
        set_optimize("smallest")
        set_symbols("none")
        set_strip("all")
        set_policy("build.optimization.lto", true)

        if is_plat("windows") then
            add_cxflags("/Gy", "/Gw", "/GF")
            add_ldflags("/OPT:REF", "/OPT:ICF")
        else
            add_cxflags("-ffunction-sections", "-fdata-sections")
            add_ldflags("-Wl,--gc-sections")
        end
    end

    if is_plat("windows") then
        add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN")
    end

target("test_history_search")
    set_kind("binary")
    set_default(false)
    set_languages("c++20")
    add_includedirs("include")
    add_headerfiles("include/**.hpp")
    add_files("tests/test_all.cpp")
    add_packages("ftxui", "taywee_args")

    if is_plat("windows") then
        add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN")
    end
