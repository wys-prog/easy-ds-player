
set_project("easy-ds-player")
set_version("1.0.0")

-- ============================================================
-- Configuration
-- ============================================================

option("mode")
    set_default("release")
    set_values("release", "debug", "fast")
    set_showmenu(true)
option_end()

local mode = get_config("mode")

local devkitPro = os.getenv("DEVKITPRO")

if not devkitPro then
    if is_host("windows") then
        devkitPro = "C:/devkitPro"
    else
        devkitPro = "/opt/devkitpro"
    end
end

local devkitARM = path.join(devkitPro, "devkitARM")
local libnds    = path.join(devkitPro, "libnds")
local calico    = path.join(devkitPro, "calico")
local portlibs  = path.join(devkitPro, "portlibs", "nds")

local bin = path.join(devkitARM, "bin")
local ext = is_host("windows") and ".exe" or ""

local cc  = path.join(bin, "arm-none-eabi-gcc" .. ext)
local cxx = path.join(bin, "arm-none-eabi-g++" .. ext)
local ar  = path.join(bin, "arm-none-eabi-ar" .. ext)

local ndstool = path.join(devkitPro, "tools", "bin", "ndstool" .. ext)
local ds7elf  = path.join(calico, "bin", "ds7_maine.elf")
local specs   = path.join(calico, "share", "ds9.specs")

-- ============================================================
-- Toolchain
-- ============================================================

toolchain("devkitarm")
    set_kind("standalone")

    set_toolset("cc", "gcc@" .. cc)
    set_toolset("cxx", "g++@" .. cxx)
    set_toolset("ld", "g++@" .. cxx)
    set_toolset("ar", "ar@" .. ar)

    on_check(function()
        return os.isfile(cc) and os.isfile(cxx)
    end)
toolchain_end()

-- ============================================================
-- Build configuration
-- ============================================================

local common_flags = {
    "-march=armv5te",
    "-mtune=arm946e-s",
    "-mthumb",
    "-fno-rtti",
    "-fno-exceptions",
    "-fno-unroll-loops",
    "-fno-use-cxa-atexit",
    "-fno-ident",
    "-fmerge-all-constants",
    "-ffunction-sections",
    "-fdata-sections",
    "-fvisibility=hidden",
    "-c",
    "-fno-unwind-tables",
    "-fno-asynchronous-unwind-tables",
    "-fno-threadsafe-statics",
    "-fno-jump-tables",
    "-fno-peel-loops",
    "-fmodules",
    "-U__STRICT_ANSI__",
}

local optimization_flags = {
    release = {
        "-Oz",
        "-DNDEBUG",
        "-flto",
    },

    debug = {
        "-Og",
        "-g3",
        "-fno-omit-frame-pointer",
    },

    fast = {
        "-O2",
        "-DNDEBUG",
        "-flto",
    }
}

-- ============================================================
-- Target
-- ============================================================

target("easy-ds-player")

    set_kind("binary")
    set_toolchains("devkitarm")

    set_languages("cxx17", "c17")

    set_targetdir("build")
    set_objectdir("build/objects")
    set_filename("easy-ds-player.elf")

    -- --------------------------------------------------------
    -- Sources
    -- --------------------------------------------------------

    add_files("src/*.cpp", {
        languages = "gnu++17"
    })

    add_files("src/platform/nds/upgrade/*.cpp", {
        languages = "gnu++17"
    })

    add_files("src/platform/nds/*.cpp", {
        languages = "gnu++17"
    })

    add_files("src/platform/nds/*.c", {
        languages = "gnu17"
    })

    add_files("vendor/liblcf2/src/**/*.cpp", {
        languages = "gnu++17"
    })

    add_files("vendor/liblcf2/src/*.cpp", {
        languages = "gnu++17"
    })

    add_files("vendor/liblcf2/src/**.cpp", {
        languages = "gnu++17"
    })

    add_files("vendor/libpng/*.c", {
        languages = "gnu17"
    })

    add_files("vendor/zlib/*.c", {
        languages = "gnu17"
    })

    add_files("vendor/inih/*.c", {
        languages = "gnu17"
    })

    add_files("vendor/fmt/src/*.cc", {
        languages = "gnu++17"
    })

    -- --------------------------------------------------------
    -- Include directories
    -- --------------------------------------------------------

    add_includedirs(
        path.join(libnds, "include"),
        path.join(calico, "include"),

        "src",

        "vendor/fmt/include",
        "vendor/inih",

        "vendor/zlib",
        "vendor/libpng",

        "vendor/liblcf2/src",
        "vendor/liblcf2/src/generated",
        "vendor/liblcf2/src/generated/lcf"
    )

    if os.isdir(path.join(portlibs, "include")) then
        add_includedirs(path.join(portlibs, "include"))
    end

    -- --------------------------------------------------------
    -- Defines
    -- --------------------------------------------------------

    add_defines(
        "PLAYER_UI=NinDS::NinUi",
        "ARM9=1",
        "__NDS__=1",
        "NINTENDO",
        "LCF_SUPPORT_ICU=0",
        "LCF_SUPPORT_XML=0",
        "__POSIX_VISIBLE=1",
        "__GNU_VISIBLE=1",
        "__BSD_VISIBLE=1",
        "__MISC_VISIBLE=1"
    )

    if mode ~= "debug" then
        add_defines("NDEBUG")
    end

    -- --------------------------------------------------------
    -- Compiler flags
    -- --------------------------------------------------------

    add_cflags(common_flags, {force = true})
    add_cxxflags(common_flags, {force = true})

    add_cflags(optimization_flags[mode], {force = true})
    add_cxxflags(optimization_flags[mode], {force = true})

    -- LTO
    add_cflags("-flto", {force = true})
    add_cxxflags("-flto", {force = true})

    -- --------------------------------------------------------
    -- Linker flags
    -- --------------------------------------------------------

    add_ldflags(
        "-march=armv5te",
        "-mtune=arm946e-s",
        "-mthumb",
        "-specs=" .. specs,
        "-Wl,--gc-sections",
        "-Wl,--relax",
        "-Wl,--print-memory-usage",
        "-Wl,-Map,build/easy-ds-player.map",
        "-Wl,--cref",
        "-Wl,--wrap=malloc,--wrap=free,--wrap=calloc,--wrap=realloc",
        {force = true}
    )

    -- --------------------------------------------------------
    -- Libraries
    -- --------------------------------------------------------

    add_linkdirs(
        path.join(libnds, "lib"),
        path.join(calico, "lib"),
        path.join(portlibs, "lib")
    )

    add_links(
        "nds9",
        "fat",
        "calico_ds9"
    )

    -- --------------------------------------------------------
    -- NDS packaging
    -- --------------------------------------------------------

    after_build(function(target)

        local elf = target:targetfile()
        local nds = path.join(
            target:targetdir(),
            "easy-ds-player.nds"
        )

        assert(os.isfile(elf),
            "ARM9 ELF was not generated: " .. elf)

        assert(os.isfile(ds7elf),
            "ARM7 ELF not found: " .. ds7elf)

        if not os.isfile(ndstool) then
            raise("ndstool not found: " .. ndstool)
        end

        print("")
        print("Packaging Nintendo DS ROM...")
        print("ARM9: " .. elf)
        print("ARM7: " .. ds7elf)
        print("Output: " .. nds)
        print("")

        os.vrunv(ndstool, {
            "-c", nds,
            "-9", elf,
            "-7", ds7elf
        })

        print("")
        print("Successfully built: " .. nds)
        print("")
    end)

target_end()
