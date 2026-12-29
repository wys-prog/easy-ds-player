-- xmake.lua — Nintendo DS / devkitPro / devkitARM + Calico
-- Configure: xmake f -p cross -a arm --toolchain=devkitarm_nds
-- Build:     xmake
--
-- Dependencies are searched in this order:
--   1. vendor/<dependency>/{include,lib}
--   2. DEVKITPRO portlibs and SDK prefixes
--   3. PROJECT_PREFIXES
--
-- IMPORTANT: system libraries must be built for ARM/Nintendo DS, not for the
-- desktop host. This script discovers existing headers and static archives;
-- it does not magically cross-compile desktop versions of dependencies.

set_project("easy-ds-player")
set_version("0.8.2")
set_languages("c11", "cxx17")
set_warnings("all")

OPTIMIZATION = '-Os'

PROJECT_C_DEFINES = {"__NDS__", "ARM9", "__ARM9__", "NDEBUG"}

PROJECT_CXX_DEFINES = {
    "PLAYER_UI=nds::NdsUi",
    "ARM9=1",
    "__NDS__=1",
    "LCF_SUPPORT_ICU=0",
    "LCF_SUPPORT_XML=0",
    "__POSIX_VISIBLE=1",
    "__GNU_VISIBLE=1",
    "__BSD_VISIBLE=1",
    "__MISC_VISIBLE=1",
    "FMT_OPTIMIZE_SIZE=2",
    "FMT_USE_LOCALE=0",
    --"FMT_BUILTIN_TYPES=0",
}

PROJECT_C_FLAGS = {
    OPTIMIZATION,
    "-march=armv5te",
    "-mtune=arm946e-s",
    "-mthumb",
    "-fno-unroll-loops",
    "-fno-use-cxa-atexit",
    "-fno-ident",
    "-fmerge-all-constants",
    "-ffunction-sections",
    "-fdata-sections",
    "-fvisibility=hidden",
    "-fno-unwind-tables",
    "-fno-asynchronous-unwind-tables",
    "-fno-jump-tables",
    "-fno-peel-loops",
    "-U__STRICT_ANSI__",
}

PROJECT_CXX_FLAGS = {
    OPTIMIZATION,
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
    "-fno-unwind-tables",
    "-fno-asynchronous-unwind-tables",
    "-fno-threadsafe-statics",
    "-fno-jump-tables",
    "-fno-peel-loops",
    "-fmodules",
    "-U__STRICT_ANSI__",
}

PROJECT_LD_FLAGS = {
    "-march=armv5te",
    "-mtune=arm946e-s",
    "-mthumb",

    "-Wl,--gc-sections",
    "-Wl,--relax",
    "-Wl,--print-memory-usage",
    "-Wl,-Map,build/easy-ds-player.map",
    "-Wl,--cref",
    "-fno-rtti",
    "-fno-exceptions",
    "-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc",

    "-flto",
    OPTIMIZATION,
}

PROJECT_INCLUDE_DIRS = {
    "vendor/fmt/include",
    "vendor/zlib/",
    "vendor/libpng/",
    "vendor/liblcf/src/",
    "vendor/liblcf/src/generated",
    "vendor/liblcf/src/generated/src",
    "src/",
    "src/platform/nds/in/"
}

PROJECT_LINK_DIRS = {}
PROJECT_LINKS = {}
PROJECT_PREFIXES = {}

-- Dependency layout:
-- vendor/<vendor>/include/<header>
-- vendor/<vendor>/lib/lib<library>.a
--
-- If a dependency is header-only, set link=false.
PROJECT_DEPENDENCIES = {
    {name="zlib",   vendor="zlib",   headers={"zlib.h"},       libs={"z"},           required=true},
    {name="libpng", vendor="libpng", headers={"png.h"},        libs={"png16", "png"},required=true},
    {name="fmt",    vendor="fmt",    headers={"fmt/format.h"}, libs={"fmt"},         required=true},
    {name="liblcf", vendor="liblcf", headers={"lcf"},          libs={"lcf"},         required=true}
}

local NDS_TITLE = "EasyRPG Player"
local NDS_SUBTITLE1 = "EasyRPG Player on Nintendo DS!"
local NDS_SUBTITLE2 = "Made with love <3"
local NDS_OUTPUT_NAME = "easy-ds-player.nds"
local NDS_GAME_ICON = nil
local NDS_ARM7_ELF = nil
local NDS_FILES_DIR = nil

PROJECT_C_SOURCES = {
    "src/platform/nds/**.c",
    "vendor/libpng/*.c",
    "vendor/zlib/*.c",
}

PROJECT_CXX_SOURCES = {
    "src/*.cpp",
    "src/platform/nds/**.cpp",
    "vendor/liblcf/src/**.cpp",
    "vendor/liblcf/src/generated/**.cpp",
    "vendor/fmt/src/*.cc"
}

PROJECT_ASM_SOURCES = { }

local function env_path(name, fallback)
    local value = os.getenv(name)
    if value and value ~= "" then return path.normalize(value) end
    return fallback
end

local function existing_dir(candidates)
    for _, candidate in ipairs(candidates) do
        if candidate and os.isdir(candidate) then
            return path.absolute(candidate)
        end
    end
end

local function existing_file(candidates)
    for _, candidate in ipairs(candidates) do
        if candidate and os.isfile(candidate) then
            return path.absolute(candidate)
        end
    end
end

local function append_unique(list, value)
    if not value or value == "" then return end
    value = path.normalize(value)
    for _, old in ipairs(list) do
        if path.normalize(old) == value then return end
    end
    table.insert(list, value)
end

local function has_header(root, headers)
    if not root or not os.isdir(root) then return false end
    for _, header in ipairs(headers or {}) do
        if os.isfile(path.join(root, header)) then return true end
    end
    return false
end

local function find_archive(libdirs, names)
    for _, dir in ipairs(libdirs) do
        for _, name in ipairs(names or {}) do
            local file = existing_file({
                path.join(dir, "lib" .. name .. ".a"),
                path.join(dir, name .. ".a")
            })
            if file then return file end
        end
    end
end

local function library_name(archive)
    local name = path.basename(archive)
    name = name:gsub("^lib", "")
    name = name:gsub("%.a$", "")
    return name
end

local DEVKITPRO = env_path("DEVKITPRO", existing_dir({
    "/opt/devkitpro", "C:/devkitPro", "C:/devkitpro"
}))
local DEVKITARM = env_path("DEVKITARM",
    DEVKITPRO and path.join(DEVKITPRO, "devkitARM") or nil)

local CALICO = DEVKITPRO and path.join(DEVKITPRO, "calico") or nil
local LIBNDS = DEVKITPRO and path.join(DEVKITPRO, "libnds") or nil
local TOOLS_BIN = DEVKITPRO and path.join(DEVKITPRO, "tools/bin") or nil
local ARM_BIN = DEVKITARM and path.join(DEVKITARM, "bin") or nil

local THIRD_PARTY_OBJECT = existing_file({
    "src/platform/nds/prebuilt/thirdparty",
    "src/platform/nds/prebuilt/thirdparty.o",
    "src/platform/nds/prebuilt/thirdparty.obj",
})

local function find_tool(name)
    local suffix = is_plat("windows") and ".exe" or ""
    return existing_file({
        ARM_BIN and path.join(ARM_BIN, name .. suffix) or nil,
        TOOLS_BIN and path.join(TOOLS_BIN, name .. suffix) or nil
    }) or (name .. suffix)
end

local CC = find_tool("arm-none-eabi-gcc")
local CXX = find_tool("arm-none-eabi-g++")
local AR = find_tool("arm-none-eabi-gcc-ar")
local RANLIB = find_tool("arm-none-eabi-gcc-ranlib")
local STRIP = find_tool("arm-none-eabi-strip")
local OBJCOPY = find_tool("arm-none-eabi-objcopy")
local NM = find_tool("arm-none-eabi-gcc-nm")
local AS = find_tool("arm-none-eabi-as")
local NDSTOOL = find_tool("ndstool")

-- A standalone GCC-compatible cross toolchain.
toolchain("devkitarm_nds")
    set_kind("standalone")
    if DEVKITARM then set_sdkdir(DEVKITARM) end
    set_toolset("cc", CC)
    set_toolset("cxx", CXX)
    set_toolset("ld", CXX, CC)
    set_toolset("sh", CXX, CC)
    set_toolset("ar", AR)
    set_toolset("ex", AR)
    set_toolset("ranlib", RANLIB)
    set_toolset("strip", STRIP)
    set_toolset("objcopy", OBJCOPY)
    set_toolset("nm", NM)
    set_toolset("as", AS)
    on_check(function (tc)
        local find = import("lib.detect.find_tool")
        return find("arm-none-eabi-gcc") ~= nil
           and find("arm-none-eabi-g++") ~= nil
    end)
toolchain_end()

local prefixes = {}
if DEVKITPRO then
    append_unique(prefixes, DEVKITPRO)
    append_unique(prefixes, path.join(DEVKITPRO, "portlibs/nds"))
    append_unique(prefixes, path.join(DEVKITPRO, "portlibs/armv5te"))
    append_unique(prefixes, path.join(DEVKITPRO, "portlibs/armv4t"))
end
if DEVKITARM then append_unique(prefixes, DEVKITARM) end
for _, prefix in ipairs(PROJECT_PREFIXES) do append_unique(prefixes, prefix) end

local dependency_includes = {}
local dependency_linkdirs = {}
local dependency_links = {}
local dependency_status = {}

add_includedirs(PROJECT_INCLUDE_DIRS, {public = true})
add_includedirs(dependency_includes, {public = true})
add_linkdirs(PROJECT_LINK_DIRS)
add_linkdirs(dependency_linkdirs)
add_links(PROJECT_LINKS)
add_links(dependency_links)

-- SDK includes are optional, but added when those SDKs exist.
if CALICO and os.isdir(path.join(CALICO, "include")) then
    add_includedirs(path.join(CALICO, "include"), {public = true})
end
if LIBNDS and os.isdir(path.join(LIBNDS, "include")) then
    add_includedirs(path.join(LIBNDS, "include"), {public = true})
end

for _, define in ipairs(PROJECT_C_DEFINES) do
    add_cflags("-D" .. define, {force = true})
end
for _, define in ipairs(PROJECT_CXX_DEFINES) do
    add_cxxflags("-D" .. define, {force = true})
end
for _, flag in ipairs(PROJECT_C_FLAGS) do add_cflags(flag) end
for _, flag in ipairs(PROJECT_CXX_FLAGS) do add_cxxflags(flag) end
for _, flag in ipairs(PROJECT_LD_FLAGS) do add_ldflags(flag) end

add_defines("__NDS__", {public = true})

local CALICO_SPECS = CALICO and path.join(CALICO, "share/ds9.specs") or nil
local CALICO_ARM7 = CALICO and path.join(CALICO, "bin/ds7_maine.elf") or nil
local CALICO_ICON = CALICO and path.join(CALICO, "share/nds-icon.bmp") or nil

if not CALICO or not os.isdir(CALICO) then
    raise("Calico SDK not found. Expected it under DEVKITPRO/calico.")
end

if not CALICO_SPECS or not os.isfile(CALICO_SPECS) then
    raise("Calico ARM9 specs not found: " .. tostring(CALICO_SPECS))
end

if not CALICO_ARM7 or not os.isfile(CALICO_ARM7) then
    raise("Calico ARM7 payload not found: " .. tostring(CALICO_ARM7))
end

add_ldflags("-specs=" .. CALICO_SPECS, {force = true})
add_ldflags("-specs=nano.specs", {force = true})

if os.isdir(path.join(CALICO, "lib")) then
    add_linkdirs(path.join(CALICO, "lib"))
end

if os.isdir(path.join(LIBNDS, "lib")) then
    add_linkdirs(path.join(LIBNDS, "lib"))
end

target("easy-ds-player")
    set_kind("binary")
    set_toolchains("devkitarm_nds")
    set_extension(".elf")

    add_files(PROJECT_C_SOURCES)
    add_files(PROJECT_CXX_SOURCES)
    add_files(PROJECT_ASM_SOURCES)

    add_cflags("-mcpu=arm946e-s", "-mthumb", {force = true})
    add_cxxflags("-mcpu=arm946e-s", "-mthumb", {force = true})
    add_asflags("-mcpu=arm946e-s", "-mthumb", {force = true})
    add_ldflags("-mcpu=arm946e-s", "-mthumb", {force = true})
    add_links(
        "fat",
        "nds9",
        "calico_ds9"
    )

    if THIRD_PARTY_OBJECT then
        print("[thirdparty] Using prebuilt object: " .. THIRD_PARTY_OBJECT)

        add_ldflags(THIRD_PARTY_OBJECT, {force = true})
    else
        print("[thirdparty] No prebuilt thirdparty object found; skipping.")
    end

    on_load(function ()
        for _, dep in ipairs(PROJECT_DEPENDENCIES) do
            local vendor_root = path.join("vendor", dep.vendor or dep.name)
            local include_candidates = {
                path.join(vendor_root, "include"),
                vendor_root
            }
            for _, prefix in ipairs(prefixes) do
                table.insert(include_candidates, path.join(prefix, "include"))
            end

            local include_dir
            for _, candidate in ipairs(include_candidates) do
                if has_header(candidate, dep.headers) then
                    include_dir = path.absolute(candidate)
                    break
                end
            end

            local libdirs = {
                path.join(vendor_root, "lib"),
                path.join(vendor_root, "build"),
                path.join(vendor_root, "build/lib")
            }
            for _, prefix in ipairs(prefixes) do
                table.insert(libdirs, path.join(prefix, "lib"))
            end
            local archive = find_archive(libdirs, dep.libs)

            if include_dir then
                append_unique(dependency_includes, include_dir)
                if archive then
                    append_unique(dependency_linkdirs, path.directory(archive))
                    append_unique(dependency_links, library_name(archive))
                elseif dep.link ~= false then
                    print("[deps] "..dep.name..": headers found, but no static .a archive found")
                end
                table.insert(dependency_status, dep.name .. ": " .. include_dir ..
                    (archive and (" + " .. archive) or " (archive not found)"))
            else
                table.insert(dependency_status, dep.name .. ": NOT FOUND")
                if dep.required then
                    raise("Dependency '" .. dep.name .. "' not found. Expected headers in vendor/" ..
                        (dep.vendor or dep.name) .. "/include or in a devkitPro/custom prefix. " ..
                        "Add an ARM/DS-compatible prefix to PROJECT_PREFIXES.")
                end
            end
        end
    end)

    after_build(function(target)

        -- Locate ndstool
        local ndstool = NDSTOOL

        if ndstool == "ndstool" or ndstool == "ndstool.exe" then
            local find = import("lib.detect.find_tool")
            local found = find("ndstool")

            if not found then
                raise("ndstool not found. Install devkitPro tools.")
            end

            ndstool = found.program
        end

        -- ARM7 payload
        local arm7 = env_path("NDS_ARM7_ELF", CALICO_ARM7)

        if not arm7 or not os.isfile(arm7) then
            raise("ARM7 ELF not found: " .. tostring(arm7))
        end

        -- Optional banner/icon
        local icon = env_path("NDS_GAME_ICON", CALICO_ICON)

        if icon and not os.isfile(icon) then
            raise("NDS icon not found: " .. icon)
        end

        -- Output
        local elf = target:targetfile()
        local output = path.join(target:targetdir(), NDS_OUTPUT_NAME)

        assert(os.isfile(elf), "ARM9 ELF was not generated: " .. elf)

        local args = {
            "-c", output,
            "-9", elf,
            "-7", arm7
        }

        if icon then
            table.insert(args, "-b")
            table.insert(args, icon)
        end

        table.insert(args,
            tostring(NDS_TITLE) .. ";" .. tostring(NDS_SUBTITLE1) .. ";" .. tostring(NDS_SUBTITLE2)
        )

        -- Optional ROM filesystem
        local data_dir = env_path("NDS_FILES_DIR", nil)

        if data_dir then
            if not os.isdir(data_dir) then
                raise("NDS_FILES_DIR does not exist: " .. data_dir)
            end

            table.insert(args, "-d")
            table.insert(args, data_dir)
        end

        print("$[nds] Packaging Nintendo DS ROM")
        print("ARM9: " .. elf)
        print("ARM7: " .. arm7)
        print("Output: " .. output)

        os.vrunv(ndstool, args)

        assert(os.isfile(output), "ndstool did not create the ROM: " .. output)

        print("$[nds] Successfully built: ", output)
    end)

task("nds-info")
    set_menu {usage = "xmake nds-info", description = "Show devkitPro / dependency detection"}
    on_run(function ()
        print("DEVKITPRO : " .. (DEVKITPRO or "<not found>"))
        print("DEVKITARM : " .. (DEVKITARM or "<not found>"))
        print("Calico    : " .. (CALICO or "<not found>"))
        print("libnds    : " .. (LIBNDS or "<not found>"))
        print("CC        : " .. CC)
        print("CXX       : " .. CXX)
        print("ndstool   : " .. NDSTOOL)
        print("")
        print("Dependencies:")
        for _, line in ipairs(dependency_status) do print("  " .. line) end
    end)
