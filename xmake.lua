set_project("easy-ds-player")
set_version("1.0.0")

local devkitPro = os.getenv("DEVKITPRO")

if not devkitPro then
  if is_host("windows") then
    devkitPro = "C:/devkitPro"
  else
    devkitPro = "/opt/devkitpro"
  end
end

local bin = path.join(devkitPro, "devkitARM", "bin")
local libnds = path.join(devkitPro, "libnds")
local calico = path.join(devkitPro, "calico")

local ext = is_host("windows") and ".exe" or ""

local cxx = path.join(bin, "arm-none-eabi-g++" .. ext)
local cc = path.join(bin, "arm-none-eabi-gcc" .. ext)
local ar = path.join(bin, "arm-none-eabi-ar" .. ext)

toolchain("devkitarm")
set_kind("standalone")

set_toolset("cc", "gcc@" .. cc)
set_toolset("cxx", "g++@" .. cxx)
set_toolset("ld", "g++@" .. cxx)
set_toolset("ar", "ar@" .. ar)

on_check(function(toolchain)
  return os.isfile(cxx)
end)
toolchain_end()

target("easy-ds-player")
set_kind("object")
set_toolchains("devkitarm")

add_files("src/*.cpp", { languages = "gnu++17"})
add_files("src/platform/nds/**.cpp", { languages = "gnu++23 "})
add_files("src/platform/nds/**.c", { languages = "gnu++17"})
add_files("vendor/liblcf2/src/**.cpp", { languages = "gnu++17"})
add_files("vendor/inih/*.c", { languages = "gnu17"})
add_files("vendor/fmt/src/*.cc", { languages = "gnu++23", defines = { } })

add_includedirs(
  path.join(libnds, "include"),
  path.join(calico, "include"),
  "src",
  "vendor/fmt/include",
  "vendor/inih/",
  "vendor/zlib/",
  "vendor/libpng/",
  "vendor/liblcf2/src",
  "vendor/liblcf2/src/generated",
  "vendor/liblcf2/src/generated/lcf"
)

local portlibs = path.join(
  devkitPro, "portlibs", "nds"
)

if os.isdir(path.join(portlibs, "include")) then
  add_includedirs(path.join(portlibs, "include"))
end

set_languages("cxx17")
add_defines("_DEFAULT_SOURCE")
add_cxxflags("-U__STRICT_ANSI__")
add_cxxflags(
  "-fmodules",
  "-march=armv5te",
  "-mtune=arm946e-s",
  "-Oz",
  --"-Og",
  "-fno-rtti",
  "-fno-exceptions",
  "-fno-unroll-loops",
  "-fno-use-cxa-atexit",
  "-fno-ident",
  "-fmerge-all-constants",
  "-ffunction-sections",
  "-fdata-sections",
  "-fvisibility=hidden",
  "-fno-threadsafe-statics",
  "-mthumb",
  --"-g3",
  --"-fno-omit-frame-pointer",
  { force = true }
)

add_defines(
  "PLAYER_UI=NinDS::NinUi",
  "ARM9=1",
  "__NDS__=1",
  "NINTENDO",
  "LCF_SUPPORT_ICU=0",
  "FMT_HEADER_ONLY=1",
  "__POSIX_VISIBLE=1",
  "__GNU_VISIBLE=1",
  "__BSD_VISIBLE=1",
  "__MISC_VISIBLE=1",
  "NDEBUG"
)

set_objectdir("build/objects")
-- THAT is my way to link:
-- arm-none-eabi-g++ $(find . -name '*.o') -flto -Oz -mthumb -specs=/opt/devkitpro/calico/share/ds9.specs -L/opt/devkitpro/libnds/lib -L/opt/devkitpro/calico/lib -L/System/Volumes/Data/opt/devkitpro/portlibs/nds/lib/ -lnds9 -lfat -lcalico_ds9 -lexpat -o easy-ds-player.elf -Wl,--gc-sections -fno-rtti -fno-exceptions -Wl,-Map,easy-ds-player.map,--print-memory-usage,--cref "-march=armv5te" "-mtune=arm946e-s" "-Oz" "-fno-rtti" "-fno-exceptions" "-fno-unroll-loops" "-fno-use-cxa-atexit" "-fno-ident" "-fmerge-all-constants" "-ffunction-sections" "-fdata-sections" "-fvisibility=hidden" "-fno-threadsafe-statics"