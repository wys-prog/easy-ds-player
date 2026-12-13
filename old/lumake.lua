--- lumake: pure-Lua C/C++ compiler wrapper (GCC, Clang, MSVC, Zig, ...).
--- No dependencies. Lua 5.1 / 5.2 / 5.3 / 5.4 / LuaJIT.
---
--- Quick use:
---   local lumake = require("lumake")
---   local r = lumake.compile({
---     sources = { "src/main.cpp" }, output = "build/app",
---     std = "c++20", warnings = { "all", "extra" }, opt = "2", debug = true,
---     include_dirs = { "include" }, defines = { "NDEBUG", VERSION = 3 },
---     libs = { "m" }, compiler = "clang",       -- or "gcc" / "msvc" / "zig" / auto
---   }, { echo = true })
---   if not r.ok then print(r.output) end
---
--- Objects and linking:
---   lumake.compile({ sources = { "a.c", "b.c" }, kind = "object", objdir = "obj" })  -- obj/a.o, obj/b.o
---   lumake.link({ objects = { "obj/a.o", "obj/b.o", "vendor/libz.a" }, output = "app",
---                 libs = { "m" }, lib_dirs = { "vendor" }, lang = "c++" })
---   lumake.project({ sources = { "a.c", "b.c" }, output = "app" })   -- objects, then link
---
--- "Dark holes" (escape hatches), from tame to wild:
---   flags / ldflags   raw compile / link args       per_compiler  raw args per family
---   driver            full argv prefix override     prefix        e.g. { "ccache" }
---   shell_prefix      raw shell text run before     env / cwd     process environment
---   hook(argv, ctx)   mutate or replace final argv  family        your own family table
---   response_file     force/avoid @file arguments   lumake.derive() clone a family and tweak it

---@class lumake
local lumake = {}

---@class lumake.fs
local fs = {}

local sep = package.config:sub(1, 1)
local is_windows = sep == "\\"
local SEP = is_windows and "[\\/]" or "/"   -- separator class
local NSEP = is_windows and "[^\\/]" or "[^/]" -- non-separator class

fs.separator = sep
fs.is_windows = is_windows

---Quote one argument for the host shell (only when needed).
---@param value any
---@return string
function fs.quote(value)
  value = tostring(value)

  if is_windows then
    if value ~= "" and not value:find('[%s"&|<>^()%%!]') then return value end
    return '"' .. value:gsub('(\\*)"', '%1%1\\"'):gsub("(\\+)$", "%1%1") .. '"'
  end

  if value ~= "" and not value:find("[^%w_@%%+=:,./-]") then return value end
  return "'" .. value:gsub("'", "'\\''") .. "'"
end

local shell_quote = fs.quote

local function command_ok(command)
  local a, _, c = os.execute(command)
  return a == true or a == 0 or c == 0
end

---Collapse `.`/`..`/duplicate separators. Uses the host separator.
---@param path string
---@return string
function fs.normalize(path)
  assert(type(path) == "string", "path must be a string")

  if is_windows then path = path:gsub("/", "\\") end

  local drive = ""
  if is_windows then
    drive = path:match("^%a:") or ""
    path = path:sub(#drive + 1)
  end

  local rooted = path:sub(1, 1) == sep
  local parts = {}

  for part in path:gmatch(NSEP .. "+") do
    if part == ".." then
      if #parts > 0 and parts[#parts] ~= ".." then
        table.remove(parts)
      elseif not rooted then
        parts[#parts + 1] = ".."
      end
    elseif part ~= "." then
      parts[#parts + 1] = part
    end
  end

  local result = table.concat(parts, sep)
  if rooted then result = sep .. result end
  result = drive .. result

  return result ~= "" and result or "."
end

---Join path pieces (empty pieces skipped) and normalize.
---@param ... string?
---@return string
function fs.join(...)
  local result = ""

  for _, part in ipairs({ ... }) do
    if part and part ~= "" then
      if result == "" then
        result = part
      else
        result = result:gsub(SEP .. "+$", "") .. sep .. part:gsub("^" .. SEP .. "+", "")
      end
    end
  end

  return fs.normalize(result)
end

---@param path string
---@return string
function fs.basename(path)
  path = path:gsub(SEP .. "+$", "")
  return path:match("(" .. NSEP .. "+)$") or path
end

---@param path string
---@return string
function fs.dirname(path)
  path = path:gsub(SEP .. "+$", "")
  local dir = path:match("^(.*)" .. SEP .. NSEP .. "+$")
  if dir == nil then return "." end
  if dir == "" then return sep end
  if is_windows and dir:match("^%a:$") then return dir .. sep end
  return dir
end

---Extension without the dot (nil if none; dotfiles have none).
---@param path string
---@return string?
function fs.extension(path)
  return fs.basename(path):match("^.+%.([^%.]+)$")
end

---Filename without the last extension.
---@param path string
---@return string
function fs.stem(path)
  local name = fs.basename(path)
  return name:match("^(.+)%.[^%.]+$") or name
end

---@param path string
---@return boolean
function fs.is_absolute(path)
  if is_windows then
    return path:match("^%a:[\\/]") ~= nil or path:match("^[\\/][\\/]") ~= nil
  end
  return path:sub(1, 1) == "/"
end

---@param path string
---@return boolean
function fs.exists(path)
  local f = io.open(path, "rb")
  if f then
    f:close()
    return true
  end
  -- Windows cannot io.open a directory; renaming onto itself still succeeds.
  if is_windows then return os.rename(path, path) ~= nil end
  return false
end

---@param path string
---@return boolean
function fs.is_dir(path)
  local f = io.open(path, "rb")
  if f then
    local _, err = f:read(0) -- reading a directory errors (EISDIR); a file does not
    f:close()
    return err ~= nil
  end
  if is_windows then return os.rename(path, path) ~= nil end
  return false
end

fs.isdir = fs.is_dir -- old name

---@param path string
---@return boolean
function fs.is_file(path)
  return fs.exists(path) and not fs.is_dir(path)
end

---@param path string
---@return boolean
function fs.is_executable(path)
  if not fs.is_file(path) then return false end
  if is_windows then return true end
  return command_ok("[ -x " .. shell_quote(path) .. " ]")
end

---@param path string
---@return string? data, string? err
function fs.read(path)
  local f, err = io.open(path, "rb")
  if not f then return nil, err end

  local data = f:read("*a")
  f:close()

  return data
end

---@param path string
---@param data string
---@return boolean? ok, string? err
function fs.write(path, data)
  local f, err = io.open(path, "wb")
  if not f then return nil, err end

  local ok, write_err = f:write(data)
  f:close()

  if not ok then return nil, write_err end
  return true
end

---@param path string
---@param data string
---@return boolean? ok, string? err
function fs.append(path, data)
  local f, err = io.open(path, "ab")
  if not f then return nil, err end

  local ok, write_err = f:write(data)
  f:close()

  if not ok then return nil, write_err end
  return true
end

---@param src string
---@param dst string
---@return boolean? ok, string? err
function fs.copy(src, dst)
  local data, err = fs.read(src)
  if not data then return nil, err end
  return fs.write(dst, data)
end

---@param src string
---@param dst string
---@return boolean? ok, string? err
function fs.move(src, dst)
  return os.rename(src, dst)
end

---@param path string
---@return boolean? ok, string? err
function fs.remove(path)
  return os.remove(path)
end

---@param path string
---@return integer? size, string? err
function fs.size(path)
  local f, err = io.open(path, "rb")
  if not f then return nil, err end

  local size = f:seek("end")
  f:close()

  return size
end

---Create a directory (and parents).
---@param path string
---@return boolean
function fs.mkdir(path)
  if is_windows then return command_ok("mkdir " .. shell_quote(path) .. " 2>NUL") end
  return command_ok("mkdir -p " .. shell_quote(path) .. " 2>/dev/null")
end

---Remove an empty directory.
---@param path string
---@return boolean
function fs.rmdir(path)
  return command_ok("rmdir " .. shell_quote(path))
end

---Recursive delete.
---@param path string
---@return boolean
function fs.remove_all(path)
  if is_windows then return command_ok("rmdir /s /q " .. shell_quote(path)) end
  return command_ok("rm -rf -- " .. shell_quote(path))
end

---Names inside a directory (shell based).
---@param path string
---@return string[]? entries, string? err
function fs.list(path)
  local result = {}
  local command

  if is_windows then
    command = "dir /b " .. shell_quote(path) .. " 2>NUL"
  else
    command = "ls -1A " .. shell_quote(path) .. " 2>/dev/null"
  end

  local pipe = io.popen(is_windows and ('"' .. command .. '"') or command)
  if not pipe then return nil, "directory listing unavailable" end

  for line in pipe:lines() do
    result[#result + 1] = (line:gsub("\r$", ""))
  end

  pipe:close()
  return result
end

---@param path string
---@return string[]? lines, string? err
function fs.read_lines(path)
  local f, err = io.open(path, "r")
  if not f then return nil, err end

  local lines = {}
  for line in f:lines() do lines[#lines + 1] = line end

  f:close()
  return lines
end

---@param path string
---@param lines any[]
---@return boolean? ok, string? err
function fs.write_lines(path, lines)
  local f, err = io.open(path, "w")
  if not f then return nil, err end

  for _, line in ipairs(lines) do f:write(tostring(line), "\n") end

  f:close()
  return true
end

---@param path string
---@return boolean? ok, string? err
function fs.touch(path)
  if fs.exists(path) then return true end
  return fs.write(path, "")
end

---Replace in a file. Lua pattern unless `plain` is true.
---@param path string
---@param old string
---@param new string
---@param plain boolean?
---@return boolean? ok, string? err
function fs.replace(path, old, new, plain)
  local data, err = fs.read(path)
  if not data then return nil, err end

  if plain then
    old = old:gsub("%p", "%%%0")
    new = new:gsub("%%", "%%%%")
  end

  data = data:gsub(old, new)
  return fs.write(path, data)
end

---Non-recursive: entries whose *name* matches the Lua pattern.
---@param path string
---@param pattern string
---@return string[]? paths, string? err
function fs.find(path, pattern)
  local files, err = fs.list(path)
  if not files then return nil, err end

  local result = {}
  for _, name in ipairs(files) do
    if name:match(pattern) then result[#result + 1] = fs.join(path, name) end
  end

  return result
end

---Recursive: files whose *name* matches the Lua pattern (shell based).
---@param path string
---@param pattern string?
---@return string[]? paths, string? err
function fs.find_recursive(path, pattern)
  local command
  if is_windows then
    command = '"dir /s /b /a-d ' .. shell_quote(path) .. ' 2>NUL"'
  else
    command = "find " .. shell_quote(path) .. " -type f 2>/dev/null"
  end

  local pipe = io.popen(command)
  if not pipe then return nil, "directory listing unavailable" end

  local result = {}
  for line in pipe:lines() do
    local line = line:gsub("\r$", "")
    if line ~= "" and (not pattern or fs.basename(line):match(pattern)) then
      result[#result + 1] = line
    end
  end

  pipe:close()
  return result
end

---Current working directory.
---@return string?
function fs.cwd()
  local pipe = io.popen(is_windows and "cd" or "pwd")
  if not pipe then return nil end

  local line = pipe:read("*l")
  pipe:close()

  return line and (line:gsub("\r$", ""))
end

---@param path string
---@return string
function fs.absolute(path)
  if fs.is_absolute(path) then return fs.normalize(path) end
  return fs.join(fs.cwd() or ".", path)
end

---@class lumake.FileInfo
---@field path string
---@field name string
---@field directory string
---@field extension string?
---@field stem string
---@field size integer?
---@field is_file boolean
---@field is_dir boolean

---@param path string
---@return lumake.FileInfo? info, string? err
function fs.info(path)
  if not fs.exists(path) then return nil, "file does not exist or is inaccessible" end

  return {
    path = fs.normalize(path),
    name = fs.basename(path),
    directory = fs.dirname(path),
    extension = fs.extension(path),
    stem = fs.stem(path),
    size = fs.size(path),
    is_file = fs.is_file(path),
    is_dir = fs.is_dir(path),
  }
end

lumake.fs = fs

local unpack = table.unpack or unpack
local lua51 = _VERSION == "Lua 5.1" -- also LuaJIT: pclose gives no exit status
local path_sep = is_windows and ";" or ":"

local function exit_code(a, _, c)
  if type(a) == "number" then
    if not is_windows and a >= 256 then return math.floor(a / 256) end
    return a
  end
  if a == true then return 0 end
  if type(c) == "number" then return c end
  return 1
end

---@param cmd string complete command line
---@param capture boolean?
---@return string? output, integer code
local function run_shell(cmd, capture)
  if is_windows then cmd = '"' .. cmd .. '"' end

  if capture then
    local p = io.popen(cmd, "r")
    if not p then return nil, -1 end
    local out = p:read("*a") or ""
    return out, exit_code(p:close())
  end

  return nil, exit_code(os.execute(cmd))
end

local function capture(cmd)
  return (run_shell(cmd, true)) or ""
end

local host_cache

---@return "windows"|"macos"|"linux"|"bsd"|"unix"
function lumake.host_os()
  if host_cache then return host_cache end

  local r
  if type(jit) == "table" and jit.os then
    local o = jit.os
    r = o == "Windows" and "windows" or o == "OSX" and "macos" or o == "Linux" and "linux"
        or o == "BSD" and "bsd" or "unix"
  elseif is_windows then
    r = "windows"
  else
    local u = capture("uname -s 2>/dev/null"):lower()
    if u:find("darwin") then r = "macos"
    elseif u:find("linux") then r = "linux"
    elseif u:find("bsd") or u:find("dragonfly") then r = "bsd"
    elseif u:find("mingw") or u:find("msys") or u:find("cygwin") then r = "windows"
    else r = "unix" end
  end

  host_cache = r
  return r
end

---@class lumake.ExecOptions
---@field cwd string?
---@field env table<string,string>?
---@field shell_prefix string? raw shell text run before (joined with &&)
---@field capture boolean? capture stdout+stderr instead of streaming
---@field echo boolean? print the command first

---@class lumake.Result
---@field ok boolean
---@field code integer
---@field output string
---@field command string
---@field objects string[]? object files produced (kind="object"/"static")

---Build a shell command line from argv.
---@param argv string[]
---@param opts lumake.ExecOptions?
---@return string
function lumake.command(argv, opts)
  opts = opts or {}

  local q = {}
  for i, a in ipairs(argv) do q[i] = fs.quote(a) end
  local cmd = table.concat(q, " ")

  local pre = {}
  if opts.cwd then
    pre[#pre + 1] = (is_windows and "cd /d " or "cd ") .. fs.quote(opts.cwd)
  end
  if opts.shell_prefix and opts.shell_prefix ~= "" then pre[#pre + 1] = opts.shell_prefix end

  if opts.env then
    local keys = {}
    for k in pairs(opts.env) do keys[#keys + 1] = k end
    table.sort(keys)

    local envs = {}
    for _, k in ipairs(keys) do
      if is_windows then
        pre[#pre + 1] = 'set "' .. k .. "=" .. tostring(opts.env[k]) .. '"'
      else
        envs[#envs + 1] = fs.quote(k .. "=" .. tostring(opts.env[k]))
      end
    end
    if #envs > 0 then cmd = "env " .. table.concat(envs, " ") .. " " .. cmd end
  end

  pre[#pre + 1] = cmd
  return table.concat(pre, " && ")
end

---Run argv. Never throws.
---@param argv string[]
---@param opts lumake.ExecOptions?
---@return lumake.Result
function lumake.exec(argv, opts)
  opts = opts or {}

  local cmd = lumake.command(argv, opts)
  if opts.echo then io.stdout:write(cmd, "\n") end

  if not opts.capture then
    local _, code = run_shell(cmd, false)
    return { ok = code == 0, code = code, output = "", command = cmd }
  end

  local full = cmd .. " 2>&1"
  if lua51 then full = full .. " && echo __LUMAKE_OK__ || echo __LUMAKE_FAIL__" end

  local out, code = run_shell(full, true)
  if not out then return { ok = false, code = -1, output = "popen failed", command = cmd } end

  if lua51 then
    code = out:match("__LUMAKE_(%u+)__%s*$") == "OK" and 0 or 1
    out = out:gsub("__LUMAKE_%u+__%s*$", "")
  end

  return { ok = code == 0, code = code, output = out, command = cmd }
end

---Split a flag string on whitespace, honoring '...' and "..." quotes.
---@param s string
---@return string[]
function lumake.split(s)
  local out, cur, q, has = {}, {}, nil, false

  for i = 1, #s do
    local c = s:sub(i, i)
    if q then
      if c == q then q = nil else cur[#cur + 1] = c end
    elseif c == '"' or c == "'" then
      q, has = c, true
    elseif c:find("%s") then
      if has or #cur > 0 then
        out[#out + 1] = table.concat(cur)
        cur, has = {}, false
      end
    else
      cur[#cur + 1] = c
    end
  end

  if has or #cur > 0 then out[#out + 1] = table.concat(cur) end
  return out
end

---Directories where toolchains usually live but PATH often misses them.
---@return string[]
function lumake.well_known_dirs()
  local o, d = lumake.host_os(), {}
  local home = os.getenv("HOME") or os.getenv("USERPROFILE")
  local function add(x) if x then d[#d + 1] = x end end

  if o == "windows" then
    local pf, lad = os.getenv("ProgramFiles"), os.getenv("LOCALAPPDATA")
    add(pf and (pf .. "\\LLVM\\bin"))
    add("C:\\msys64\\ucrt64\\bin"); add("C:\\msys64\\clang64\\bin"); add("C:\\msys64\\mingw64\\bin")
    add("C:\\mingw64\\bin"); add("C:\\MinGW\\bin"); add("C:\\zig")
    add("C:\\ProgramData\\chocolatey\\bin")
    add(home and (home .. "\\scoop\\shims"))
    add(lad and (lad .. "\\Microsoft\\WinGet\\Links"))
  elseif o == "macos" then
    add("/opt/homebrew/bin"); add("/opt/homebrew/opt/llvm/bin")
    add("/usr/local/bin"); add("/usr/local/opt/llvm/bin")
    add("/Library/Developer/CommandLineTools/usr/bin")
  else
    add("/usr/local/bin"); add("/usr/bin"); add("/bin"); add("/opt/zig"); add("/snap/bin")
    add("/home/linuxbrew/.linuxbrew/bin")
    add(home and (home .. "/.local/bin"))
  end

  return d
end

local function path_dirs(opts)
  local dirs = {}
  local p = os.getenv("PATH") or os.getenv("Path") or ""

  for d in p:gmatch("[^" .. path_sep .. "]+") do
    dirs[#dirs + 1] = (d:gsub('^"(.*)"$', "%1"))
  end

  if not (opts and opts.path_only) then
    for _, d in ipairs((opts and opts.extra_dirs) or {}) do dirs[#dirs + 1] = d end
    for _, d in ipairs(lumake.well_known_dirs()) do dirs[#dirs + 1] = d end
  end

  return dirs
end

---@class lumake.WhichOptions
---@field extra_dirs string[]? searched after PATH
---@field path_only boolean? skip the well-known directories
---@field all boolean? return every hit as a list

---Find an executable by name (PATH, then well-known dirs). Honors PATHEXT on Windows.
---@param name string
---@param opts lumake.WhichOptions?
---@return string|string[]|nil
function lumake.which(name, opts)
  opts = opts or {}

  local exts = { "" }
  if is_windows then
    exts = {}
    for x in (os.getenv("PATHEXT") or ".COM;.EXE;.BAT;.CMD"):gmatch("[^;]+") do
      exts[#exts + 1] = x:lower()
    end
    exts[#exts + 1] = ""
  end

  local function check(base)
    for _, x in ipairs(exts) do
      local p = base .. x
      if fs.is_file(p) and (is_windows or fs.is_executable(p)) then return p end
    end
  end

  local hits = {}

  if name:find("[/\\]") then
    local p = check(name)
    if opts.all then return p and { p } or {} end
    return p
  end

  for _, dir in ipairs(path_dirs(opts)) do
    local p = check(dir .. sep .. name)
    if p then
      if not opts.all then return p end
      hits[#hits + 1] = p
    end
  end

  if opts.all then return hits end
end

---First name that exists.
---@param names string[]
---@param opts lumake.WhichOptions?
---@return string? path, string? name
function lumake.find_program(names, opts)
  for _, n in ipairs(names) do
    local p = lumake.which(n, { extra_dirs = opts and opts.extra_dirs, path_only = opts and opts.path_only })
    if p then return p --[[@as string]], n end
  end
end

---@class lumake.VersionedBinary
---@field path string
---@field name string
---@field version string

---Find `prefix-<version>` binaries (gcc-13, clang-17, ...), newest first. Slow-ish (lists dirs).
---@param prefix string
---@param opts lumake.WhichOptions?
---@return lumake.VersionedBinary[]
function lumake.find_versioned(prefix, opts)
  local pat = "^" .. prefix:gsub("%p", "%%%0") .. "%-(%d[%d%.]*)"
  local found, seen = {}, {}

  for _, dir in ipairs(path_dirs(opts)) do
    for _, name in ipairs(fs.list(dir) or {}) do
      local ver = (is_windows and name:lower() or name):match(pat)
      if ver and not seen[name] then
        ver = ver:gsub("%.+$", "")
        seen[name] = true
        found[#found + 1] = { path = fs.join(dir, name), name = name, version = ver }
      end
    end
  end

  local function key(v)
    local t = {}
    for n in v:gmatch("%d+") do t[#t + 1] = tonumber(n) end
    return t
  end

  table.sort(found, function(a, b)
    local x, y = key(a.version), key(b.version)
    for i = 1, math.max(#x, #y) do
      local p, q = x[i] or 0, y[i] or 0
      if p ~= q then return p > q end
    end
    return a.name < b.name
  end)

  return found
end

---Windows only: shell text that loads the Visual Studio build environment (via vswhere).
---Use as `shell_prefix`. Returns nil elsewhere / when VS is missing.
---@param arch string? "x64" (default), "x86", "arm64", ...
---@return string?
function lumake.find_vcvars(arch)
  if lumake.host_os() ~= "windows" then return nil end

  local pf86 = os.getenv("ProgramFiles(x86)") or "C:\\Program Files (x86)"
  local vswhere = pf86 .. "\\Microsoft Visual Studio\\Installer\\vswhere.exe"
  if not fs.exists(vswhere) then return nil end

  local out = capture(
    '"' .. fs.quote(vswhere) .. " -latest -products * -property installationPath" .. '"')
  local root = out:match("[^\r\n]+")
  if not root then return nil end

  local bat = root .. "\\VC\\Auxiliary\\Build\\vcvarsall.bat"
  if not fs.exists(bat) then return nil end

  return "call " .. fs.quote(bat) .. " " .. (arch or "x64") .. " >nul"
end

---@alias lumake.Lang "c"|"c++"
---@alias lumake.Kind "exe"|"shared"|"static"|"object"|"preprocess"|"assembly"

---Flag generators: fn(value, ctx) -> compile_flags?, link_flags?  (nil = unsupported, ignored)
---@class lumake.Flags
---@field std? fun(v:string, ctx:table):string[]?
---@field mode? fun(kind:string, out:string?, ctx:table):string[]?
---@field include? fun(v:string):string[]?
---@field isystem? fun(v:string):string[]?
---@field libdir? fun(v:string):string[]?
---@field lib? fun(v:string):string[]?
---@field define? fun(name:string, value:any):string[]?
---@field undef? fun(v:string):string[]?
---@field warn? fun(v:string):string[]?
---@field nowarn? fun(v:string):string[]?
---@field opt? fun(v:string):string[]?
---@field debug? fun(v:any):string[]?, string[]?
---@field lto? fun(v:any):string[]?, string[]?
---@field sanitize? fun(v:string[]):string[]?
---@field [string] function|false

---@class lumake.Family
---@field name string
---@field style "gnu"|"msvc"
---@field exes table<string,string[]> candidate driver names per language
---@field driver_args table<string,string[]>? extra argv after the driver (zig: cc / c++)
---@field versioned table<string,string|false>|false? prefix for gcc-13 style fallback search
---@field base string[]? always-on flags
---@field obj_ext string
---@field target_os string? forced target OS
---@field archiver fun(driver:string[]):string[]
---@field archive fun(out:string, objs:string[]):string[]
---@field compose fun(parts:table):string[]
---@field defaults? fun(cfg:table, ctx:table):string[]?
---@field flags lumake.Flags
---@field link lumake.Flags? linker-only generators: mode, rpath, whole_archive, static_lib, group, soname, map, entry, script, version_script, gc_sections, pie, nostdlib, linker, implib, subsystem, def
---@field ld_exes string[]|false? raw linker candidates for `direct = true`
---@field link_exes string[]? dedicated linker executables (MSVC: link.exe)
---@field link_base string[]? always-on linker flags

---Clone a family and override fields (flags are merged one level deep).
---@param base lumake.Family
---@param over table
---@return lumake.Family
function lumake.derive(base, over)
  local t = {}
  for k, v in pairs(base) do t[k] = v end
  for k, v in pairs(over) do if k ~= "flags" and k ~= "link" then t[k] = v end end

  for _, key in ipairs({ "flags", "link" }) do
    t[key] = {}
    for k, v in pairs(base[key] or {}) do t[key][k] = v end
    for k, v in pairs(over[key] or {}) do t[key][k] = v end
  end

  return t
end

local function append(dst, src)
  for _, x in ipairs(src) do dst[#dst + 1] = x end
  return dst
end

local gnu_warn = { all = "-Wall", extra = "-Wextra", pedantic = "-Wpedantic", error = "-Werror", none = "-w" }
local gnu_opt = { ["0"] = "-O0", ["1"] = "-O1", ["2"] = "-O2", ["3"] = "-O3", s = "-Os", z = "-Os", fast = "-Ofast", g = "-Og" }

-- Pass args to the linker: via the driver (-Wl,a,b) or raw (`direct` = true, talking to ld itself).
local function wl(ctx, ...)
  local a = { ... }
  if ctx.direct then return a end
  return { "-Wl," .. table.concat(a, ",") }
end

local gnu_link = {
  mode = function(kind, out, ctx)
    local m = {}
    if kind == "shared" then m[1] = ctx.target_os == "macos" and "-dynamiclib" or "-shared" end
    if out then m[#m + 1] = "-o"; m[#m + 1] = out end
    return m
  end,
  rpath = function(d, ctx) return wl(ctx, "-rpath", d) end,
  whole_archive = function(p, ctx)
    if ctx.target_os == "macos" then return wl(ctx, "-force_load", p) end
    local r = wl(ctx, "--whole-archive")
    append(r, { p }); append(r, wl(ctx, "--no-whole-archive"))
    return r
  end,
  static_lib = function(n, ctx)
    if ctx.target_os == "macos" then return { "-l" .. n } end
    local r = wl(ctx, "-Bstatic")
    append(r, { "-l" .. n }); append(r, wl(ctx, "-Bdynamic"))
    return r
  end,
  group = function(list, ctx)
    if ctx.target_os == "macos" then return list end
    local r = wl(ctx, "--start-group")
    append(r, list); append(r, wl(ctx, "--end-group"))
    return r
  end,
  soname = function(v, ctx)
    if ctx.target_os == "macos" then return wl(ctx, "-install_name", v) end
    return wl(ctx, "-soname", v)
  end,
  map = function(p, ctx)
    if ctx.target_os == "macos" then return wl(ctx, "-map", p) end
    return wl(ctx, "-Map=" .. p)
  end,
  entry = function(v, ctx) return wl(ctx, "-e", v) end,
  script = function(p) return { "-T", p } end,
  version_script = function(p, ctx) return wl(ctx, "--version-script=" .. p) end,
  gc_sections = function(v, ctx)
    if not v then return nil end
    if ctx.target_os == "macos" then return wl(ctx, "-dead_strip") end
    return wl(ctx, "--gc-sections")
  end,
  pie = function(v) return { v and "-pie" or "-no-pie" } end,
  nostdlib = function(v) if v then return { "-nostdlib" } end end,
  nodefaultlibs = function(v) if v then return { "-nodefaultlibs" } end end,
  nostartfiles = function(v) if v then return { "-nostartfiles" } end end,
  linker = function(v, ctx) if not ctx.direct then return { "-fuse-ld=" .. v } end end, -- "lld","mold","gold","bfd" or a path
  implib = function(p, ctx) return wl(ctx, "--out-implib=" .. p) end, -- MinGW
  subsystem = function(v, ctx) return wl(ctx, "--subsystem", v) end,  -- MinGW: "console" | "windows"
}

---@type lumake.Family
local gcc = {
  name = "gcc",
  style = "gnu",
  exes = { c = { "gcc", "cc" }, ["c++"] = { "g++", "c++" } },
  versioned = { c = "gcc", ["c++"] = "g++" },
  obj_ext = ".o",
  link = gnu_link,
  ld_exes = { "ld" },
  archiver = function() return { lumake.find_program({ "ar", "gcc-ar" }) or "ar" } end,
  archive = function(out, objs) return append({ "rcs", out }, objs) end,
  compose = function(p)
    local a = append({}, p.driver)
    append(a, p.flags); append(a, p.mode); append(a, p.sources); append(a, p.link)
    return a
  end,
  flags = {
    std = function(s) return { "-std=" .. s } end,
    mode = function(kind, out, ctx)
      local m = {}
      if kind == "object" then m[1] = "-c"
      elseif kind == "shared" then m[1] = ctx.target_os == "macos" and "-dynamiclib" or "-shared"
      elseif kind == "preprocess" then m[1] = "-E"
      elseif kind == "assembly" then m[1] = "-S" end
      if out then m[#m + 1] = "-o"; m[#m + 1] = out end
      return m
    end,
    include = function(d) return { "-I" .. d } end,
    isystem = function(d) return { "-isystem", d } end,
    sysroot = function(d) return { "--sysroot=" .. d } end,
    libdir = function(d) return { "-L" .. d } end,
    lib = function(n)
      if n:sub(1, 1) == "-" or n:find("[/\\]") or n:find("%.[aso]$") or n:find("%.so%.")
          or n:find("%.dylib$") or n:find("%.lib$") then
        return { n }
      end
      return { "-l" .. n }
    end,
    define = function(n, v)
      if v == nil or v == true then return { "-D" .. n } end
      return { "-D" .. n .. "=" .. tostring(v) }
    end,
    undef = function(n) return { "-U" .. n } end,
    warn = function(w)
      if w == "strict" then return { "-Wall", "-Wextra", "-Wpedantic", "-Wshadow", "-Wconversion" } end
      if w:sub(1, 1) == "-" then return { w } end
      return { gnu_warn[w] or ("-W" .. w) }
    end,
    nowarn = function(w) return { "-Wno-" .. w } end,
    opt = function(v) return { gnu_opt[v] or ("-O" .. v) } end,
    debug = function(v)
      if v == "line" then return { "-g1" } elseif v == "full" then return { "-g3" } elseif v then return { "-g" } end
    end,
    lto = function(v) if v then return { "-flto" } end end,
    pic = function(v) if v then return { "-fPIC" } end end,
    threads = function(v) if v then return { "-pthread" } end end,
    sanitize = function(l) return { "-fsanitize=" .. table.concat(l, ",") } end,
    arch = function(v) return { "-march=" .. v } end,
    bits = function(v) return { "-m" .. v } end,
    -- target: GCC is single-target; use a cross-gcc as `compiler`/`driver` instead.
    deps = function(v)
      if v == true then return { "-MMD" } end
      return { "-MMD", "-MF", tostring(v) }
    end,
    color = function(v)
      return { "-fdiagnostics-color=" .. ((v == "never" or v == "auto") and v or "always") }
    end,
    verbose = function(v) if v then return { "-v" } end end,
    exceptions = function(v) if v == false then return { "-fno-exceptions" } end end,
    rtti = function(v) if v == false then return { "-fno-rtti" } end end,
    static = function(v) if v then return nil, { "-static" } end end,
    static_runtime = function(v) if v then return nil, { "-static-libgcc", "-static-libstdc++" } end end,
    rpath = function(d) return { "-Wl,-rpath," .. d } end,
    framework = function(n) return { "-framework", n } end,
    strip = function(v) if v then return { "-s" } end end,
  },
}

---@type lumake.Family
local clang = lumake.derive(gcc, {
  name = "clang",
  exes = { c = { "clang" }, ["c++"] = { "clang++" } },
  versioned = { c = "clang", ["c++"] = "clang++" },
  ld_exes = { "ld.lld", "ld" },
  archiver = function() return { lumake.find_program({ "llvm-ar", "ar" }) or "ar" } end,
  flags = {
    warn = function(w)
      if w == "everything" then return { "-Weverything" } end
      return gcc.flags.warn(w)
    end,
    opt = function(v) return { v == "z" and "-Oz" or gnu_opt[v] or ("-O" .. v) } end,
    lto = function(v)
      if v == "thin" then return { "-flto=thin" } elseif v then return { "-flto" } end
    end,
    target = function(v) return { "--target=" .. v } end,
  },
})

---@type lumake.Family
local zig = lumake.derive(clang, {
  name = "zig",
  exes = { c = { "zig" }, ["c++"] = { "zig" } },
  driver_args = { c = { "cc" }, ["c++"] = { "c++" } },
  versioned = false,
  ld_exes = false, -- link through `zig cc` (no direct mode)
  link = { linker = false },
  archiver = function(driver) return { driver[1], "ar" } end,
  flags = {
    target = function(v) return { "-target", v } end, -- e.g. x86_64-linux-musl
    static_runtime = false,
  },
})

---@type lumake.Family
local mingw = lumake.derive(gcc, {
  name = "mingw",
  exes = { c = { "x86_64-w64-mingw32-gcc", "i686-w64-mingw32-gcc" }, ["c++"] = { "x86_64-w64-mingw32-g++", "i686-w64-mingw32-g++" } },
  versioned = false,
  target_os = "windows",
  ld_exes = { "x86_64-w64-mingw32-ld", "i686-w64-mingw32-ld", "ld" },
})

---@type lumake.Family
local icx = lumake.derive(clang, {
  name = "icx", exes = { c = { "icx" }, ["c++"] = { "icpx" } }, versioned = false,
})

---@type lumake.Family
local emcc = lumake.derive(clang, {
  name = "emcc", exes = { c = { "emcc" }, ["c++"] = { "em++" } }, versioned = false, target_os = "wasm",
  ld_exes = { "wasm-ld" },
  archiver = function() return { lumake.find_program({ "emar" }) or "emar" } end,
})

---@type lumake.Family
local tcc = lumake.derive(gcc, {
  name = "tcc", exes = { c = { "tcc" } }, versioned = false, ld_exes = false,
  flags = { lto = false, sanitize = false, color = false },
})

local msvc_warn = {
  all = "/W3", extra = "/W4", pedantic = "/permissive-", error = "/WX", none = "/w", everything = "/Wall",
}
local msvc_opt = { ["0"] = "/Od", ["1"] = "/O1", ["2"] = "/O2", ["3"] = "/Ox", s = "/O1", z = "/O1", g = "/Od" }

local msvc_link = {
  mode = function(kind, out)
    local m = {}
    if kind == "shared" then m[1] = "/DLL" end
    if out then m[#m + 1] = "/OUT:" .. out end
    return m
  end,
  whole_archive = function(p) return { "/WHOLEARCHIVE:" .. p } end,
  map = function(p) return { "/MAP:" .. p } end,
  entry = function(v) return { "/ENTRY:" .. v } end,
  subsystem = function(v) return { "/SUBSYSTEM:" .. v:upper() } end, -- CONSOLE | WINDOWS
  def = function(p) return { "/DEF:" .. p } end,
  implib = function(p) return { "/IMPLIB:" .. p } end,
  gc_sections = function(v) if v then return { "/OPT:REF", "/OPT:ICF" } end end,
  nostdlib = function(v) if v then return { "/NODEFAULTLIB" } end end,
  nodefaultlibs = function(v) if v then return { "/NODEFAULTLIB" } end end,
}

---@type lumake.Family
local msvc = {
  name = "msvc",
  style = "msvc",
  exes = { c = { "cl" }, ["c++"] = { "cl" } },
  obj_ext = ".obj",
  target_os = "windows",
  base = { "/nologo" },
  link = msvc_link,
  link_exes = { "link" },
  link_base = { "/nologo" },
  archiver = function() return { lumake.find_program({ "lib" }) or "lib" } end,
  archive = function(out, objs) return append({ "/nologo", "/OUT:" .. out }, objs) end,
  compose = function(p)
    local a = append({}, p.driver)
    append(a, p.flags); append(a, p.mode); append(a, p.sources)
    if #p.link > 0 then a[#a + 1] = "/link"; append(a, p.link) end
    return a
  end,
  defaults = function(cfg, ctx)
    if ctx.lang == "c++" and cfg.exceptions == nil then return { "/EHsc" } end
  end,
  flags = {
    std = function(s, ctx)
      s = s:lower()
      if s:find("latest") then return { "/std:" .. (ctx.lang == "c++" and "c++latest" or "clatest") } end
      local n = s:match("(%d+)$")
      if ctx.lang == "c++" then
        local m = { ["14"] = "c++14", ["17"] = "c++17", ["20"] = "c++20", ["23"] = "c++latest", ["26"] = "c++latest" }
        return m[n or ""] and { "/std:" .. m[n] } or nil
      end
      local m = { ["11"] = "c11", ["17"] = "c17", ["18"] = "c17", ["23"] = "clatest" }
      return m[n or ""] and { "/std:" .. m[n] } or nil
    end,
    mode = function(kind, out)
      if kind == "object" then return out and { "/c", "/Fo:" .. out } or { "/c" } end
      if kind == "shared" then return out and { "/LD", "/Fe:" .. out } or { "/LD" } end
      if kind == "preprocess" then return out and { "/P", "/Fi:" .. out } or { "/E" } end
      if kind == "assembly" then return out and { "/c", "/FA", "/Fa:" .. out } or { "/c", "/FA" } end
      return out and { "/Fe:" .. out } or {}
    end,
    include = function(d) return { "/I" .. d } end,
    isystem = function(d) return { "/external:I", d } end,
    libdir = function(d) return { "/LIBPATH:" .. d } end,
    lib = function(n) return { n:find("%.%a+$") and n or (n .. ".lib") } end,
    define = function(n, v)
      if v == nil or v == true then return { "/D" .. n } end
      return { "/D" .. n .. "=" .. tostring(v) }
    end,
    undef = function(n) return { "/U" .. n } end,
    warn = function(w)
      if w == "strict" then return { "/W4", "/permissive-" } end
      if msvc_warn[w] then return { msvc_warn[w] } end
      if w:match("^%d$") then return { "/W" .. w } end
      if w:sub(1, 1) == "/" or w:sub(1, 1) == "-" then return { w } end
    end,
    nowarn = function(w)
      local n = w:match("^C?(%d+)$")
      if n then return { "/wd" .. n } end
    end,
    opt = function(v)
      if v == "fast" then return { "/O2", "/fp:fast" } end
      return msvc_opt[v] and { msvc_opt[v] } or nil
    end,
    debug = function(v) if v then return { "/Z7" }, { "/DEBUG" } end end,
    lto = function(v) if v then return { "/GL" }, { "/LTCG" } end end,
    sanitize = function(l)
      for _, s in ipairs(l) do if s == "address" then return { "/fsanitize=address" } end end
    end,
    arch = function(v) if v ~= "native" then return { "/arch:" .. v:upper() } end end,
    bits = function(v) return nil, { v == 32 and "/MACHINE:X86" or "/MACHINE:X64" } end,
    deps = function(v) if v then return { "/showIncludes" } end end,
    exceptions = function(v) return { v and "/EHsc" or "/EHs-c-" } end,
    rtti = function(v) if v == false then return { "/GR-" } end end,
    static = function(v) if v then return { "/MT" } end end,
    crt = function(v) -- "static" | "dynamic" | "static_debug" | "dynamic_debug"
      local m = { static = "/MT", dynamic = "/MD", static_debug = "/MTd", dynamic_debug = "/MDd" }
      return m[v] and { m[v] } or nil
    end,
  },
}

---Family table by name: gcc, clang, msvc, zig, mingw, icx, emcc, tcc. Add your own.
---@type table<string, lumake.Family>
lumake.compilers = { gcc = gcc, clang = clang, msvc = msvc, zig = zig, mingw = mingw, icx = icx, emcc = emcc, tcc = tcc }
lumake.gcc, lumake.clang, lumake.msvc, lumake.zig = gcc, clang, msvc, zig

---Guess the family from an executable path/name (runs `--version` for ambiguous `cc`/`gcc`).
---@param path string
---@return lumake.Family?
function lumake.identify(path)
  local base = fs.basename(path):lower():gsub("%.exe$", "")

  if base:find("^zig") then return zig end
  if base:find("clang%-cl") or base == "cl" then return msvc end
  if base:find("clang") then return clang end
  if base:find("^icx") or base:find("^icpx") then return icx end
  if base:find("emcc") or base:find("^em%+%+") then return emcc end
  if base:find("tcc") then return tcc end
  if base:find("mingw") then return mingw end

  if base:find("gcc") or base:find("g%+%+") or base == "cc" or base == "c++" then
    local out = capture(lumake.command({ path, "--version" }) .. " 2>&1")
    if out:lower():find("clang") then return clang end
    return gcc
  end
end

local function driver_from(F, lang, path)
  return append({ path }, (F.driver_args or {})[lang] or {})
end

---Locate the driver argv for a family. Falls back to `gcc-13` style names.
---@param F lumake.Family
---@param lang lumake.Lang
---@return string[]? driver, string? path
function lumake.find_driver(F, lang)
  for _, n in ipairs(F.exes[lang] or {}) do
    local p = lumake.which(n)
    if p then return driver_from(F, lang, p --[[@as string]]), p --[[@as string]] end
  end

  local vp = F.versioned and F.versioned[lang]
  if vp then
    local list = lumake.find_versioned(vp)
    if list[1] then return driver_from(F, lang, list[1].path), list[1].path end
  end
end

---Pick the first compiler found for this OS.
---@param lang lumake.Lang?
---@param prefer string[]? family names in order
---@return lumake.Family? family, string[]? driver
function lumake.detect(lang, prefer)
  lang = lang or "c"

  if not prefer then
    local o = lumake.host_os()
    prefer = o == "windows" and { "msvc", "clang", "gcc", "zig" }
        or o == "macos" and { "clang", "gcc", "zig" }
        or { "gcc", "clang", "zig" }
  end

  for _, n in ipairs(prefer) do
    local F = lumake.compilers[n]
    local d = F and F.exes[lang] and lumake.find_driver(F, lang)
    if d then return F, d end
  end
end

---First line of the compiler's version banner.
---@param driver string|string[]
---@return string?
function lumake.version(driver)
  driver = type(driver) == "table" and driver or { driver }
  local base = fs.basename(driver[1]):lower():gsub("%.exe$", "")

  local argv = append({}, driver)
  if base == "zig" then argv[#argv + 1] = "version"
  elseif base ~= "cl" then argv[#argv + 1] = "--version" end

  local out = capture(lumake.command(argv) .. " 2>&1")
  return out:match("[^\r\n]+")
end

---@class lumake.Config
---@field sources string[]?
---@field output string? default derived from first source and `kind`
---@field kind lumake.Kind? default "exe"; "static" compiles objects then archives
---@field lang lumake.Lang? default guessed from extensions
---@field compiler string? family name ("gcc","clang","msvc","zig",...) or executable name/path
---@field family string|lumake.Family? force a flag dialect (e.g. a custom wrapper script behaving like gcc)
---@field driver string|string[]? exact argv prefix of the compiler (overrides discovery)
---@field std string? "c11", "c++20", "gnu17", ... (MSVC maps to /std:)
---@field include_dirs string[]?
---@field system_include_dirs string[]?
---@field lib_dirs string[]?
---@field libs string[]? names ("m"), files ("libfoo.a"), or raw ("-lfoo")
---@field defines (string|table)? { "A", "B=2", C = 3, D = true, E = false }
---@field undefines string[]?
---@field warnings (string|string[]|boolean)? "all","extra","pedantic","error","none","everything","strict", or raw flag
---@field disable_warnings string[]? gcc/clang names ("unused-parameter") or MSVC numbers (4996)
---@field werror boolean?
---@field opt ("0"|"1"|"2"|"3"|"s"|"z"|"fast"|"g"|integer)?
---@field debug (boolean|"line"|"full")?
---@field lto (boolean|"thin")?
---@field pic boolean?
---@field threads boolean?
---@field sanitize (string|string[])? "address","undefined","thread",...
---@field arch string? "native", "x86-64-v3", "AVX2" (MSVC)
---@field bits (32|64)?
---@field target string? triple, e.g. "aarch64-linux-gnu" (clang/zig)
---@field target_os string? "windows"|"macos"|"linux"|"wasm"; affects default names
---@field sysroot string?
---@field deps (boolean|string)? emit dependency file (-MMD) / /showIncludes
---@field color (boolean|"always"|"never"|"auto")?
---@field verbose boolean?
---@field static boolean? fully static link (-static) / /MT
---@field static_runtime boolean? static libgcc/libstdc++
---@field crt string? MSVC: "static"|"dynamic"|"static_debug"|"dynamic_debug"
---@field exceptions boolean?
---@field rtti boolean?
---@field strip boolean?
---@field rpaths string[]?
---@field frameworks string[]? macOS
---@field objdir string? object dir for kind="static" (default <outdir>/obj)
---@field flags string[]? raw compile flags
---@field ldflags string[]? raw link flags
---@field per_compiler table<string, string[]|{flags:string[]?, ldflags:string[]?}>? keys: family name or "gnu"/"msvc"
---@field hook (fun(argv:string[], ctx:table):string[])?
---@field prefix string[]? argv prefix, e.g. { "ccache" }
---@field shell_prefix string? raw shell text, e.g. lumake.find_vcvars()
---@field env table<string,string>?
---@field cwd string?
---@field response_file (boolean|string)? true = force @file, false = never, string = path
---@field mkdir boolean? create output dirs (default true)
---@field objects string[]? prebuilt inputs (.o/.obj/.a/.lib/.so...) added when linking
local Config = {}
Config.__index = Config

---Optional typed constructor: lumake.Config.new{ ... } returns the same table.
---@param t lumake.Config?
---@return lumake.Config
function Config.new(t) return setmetatable(t or {}, Config) end

lumake.Config = Config

---@class lumake.Build
---@field cfg lumake.Config
local Build = {}
Build.__index = Build

---@param cfg lumake.Config?
---@return lumake.Build
function Build.new(cfg)
  return setmetatable({ cfg = cfg or {}, _tmp = {} }, Build)
end

---@param key string
---@param value any
---@return lumake.Build self
function Build:set(key, value)
  self.cfg[key] = value
  return self
end

---Append values to a list field.
---@param key string
---@param ... any
---@return lumake.Build self
function Build:add(key, ...)
  local t = self.cfg[key]
  if type(t) ~= "table" then
    t = t ~= nil and { t } or {}
    self.cfg[key] = t
  end
  for _, v in ipairs({ ... }) do t[#t + 1] = v end
  return self
end

local function listify(v)
  if v == nil then return {} end
  if type(v) ~= "table" then return { v } end
  return v
end

local cxx_ext = { cc = true, cpp = true, cxx = true, ["c++"] = true, cp = true, hpp = true, hxx = true, mm = true }

local function guess_lang(sources)
  for _, s in ipairs(sources) do
    local e = fs.extension(s)
    if e and (e == "C" or cxx_ext[e:lower()]) then return "c++" end
  end
  return "c"
end

local function cxx_sibling(path)
  local base = fs.basename(path)
  if base:find("+", 1, true) then return path end

  local n = base:gsub("gcc", "g++"):gsub("clang", "clang++")
  if n == base then return path end

  local dir = fs.dirname(path)
  local cand = fs.join(dir, n)
  if fs.is_file(cand) or fs.is_file(cand .. ".exe") then return cand end
  return path
end

local function target_os_of(cfg, F)
  if cfg.target_os then return cfg.target_os end

  local t = cfg.target and cfg.target:lower()
  if t then
    if t:find("windows") or t:find("mingw") or t:find("win32") then return "windows" end
    if t:find("apple") or t:find("darwin") or t:find("macos") then return "macos" end
    if t:find("wasm") then return "wasm" end
    if t:find("linux") then return "linux" end
  end

  return F.target_os or lumake.host_os()
end

local function default_output(cfg, F, kind, tos)
  local src = (cfg.sources and cfg.sources[1]) or (cfg.objects and cfg.objects[1])
  local stem = src and fs.stem(src) or "a"
  local single = cfg.sources and #cfg.sources == 1

  if kind == "exe" then
    return stem .. (tos == "windows" and ".exe" or tos == "wasm" and ".wasm" or "")
  elseif kind == "shared" then
    if tos == "windows" then return stem .. ".dll" end
    return "lib" .. stem .. (tos == "macos" and ".dylib" or ".so")
  elseif kind == "static" then
    if F.style == "msvc" then return stem .. ".lib" end
    return "lib" .. stem .. ".a"
  elseif kind == "object" and single then
    return stem .. F.obj_ext
  end
end

---Pick family + driver argv (+ shell prefix). On failure returns nil, err.
---@return lumake.Family? family, string[]|string? driver, string? shell_prefix
local function resolve_toolchain(cfg, lang)
  local comp = cfg.compiler
  local F, driver, shell_prefix

  if type(cfg.family) == "table" then
    F = cfg.family
  elseif cfg.family then
    F = lumake.compilers[cfg.family]
    if not F then return nil, "unknown family: " .. tostring(cfg.family) end
  end

  if cfg.driver then
    driver = type(cfg.driver) == "table" and append({}, cfg.driver) or { cfg.driver }
  elseif comp and lumake.compilers[comp] then
    F = F or lumake.compilers[comp]
  elseif comp then
    local p = (lumake.which(comp) or comp) --[[@as string]]
    F = F or lumake.identify(p)
    if lang == "c++" and F and F.style == "gnu" then p = cxx_sibling(p) end
    driver = driver_from(F or gcc, lang, p)
  end

  F = F or (driver and lumake.identify(driver[1]))

  if not driver then
    if F then
      if not F.exes[lang] then return nil, F.name .. " does not support " .. lang end
      driver = lumake.find_driver(F, lang)

      if not driver and F.style == "msvc" then
        shell_prefix = lumake.find_vcvars(cfg.bits == 32 and "x86" or "x64")
        if shell_prefix then driver = { "cl" } end
      end
    else
      F, driver = lumake.detect(lang)
    end
  end

  if not (F and driver) then
    return nil, "no usable " .. lang .. " compiler found (try `compiler`, `driver` or `family`)"
  end

  return F, driver, shell_prefix
end

---Resolve compiler, language, kind and output. Returns ctx or nil, err.
---@return table? ctx, string? err
function Build:resolve()
  local cfg = self.cfg

  if #(cfg.sources or {}) == 0 and #(cfg.objects or {}) == 0 then return nil, "no sources given" end

  local lang = cfg.lang or guess_lang(cfg.sources or {})
  local kind = cfg.kind or "exe"

  local F, driver, shell_prefix = resolve_toolchain(cfg, lang)
  if not F then return nil, driver --[[@as string]] end

  local tos = target_os_of(cfg, F)
  local output = cfg.output or default_output(cfg, F, kind, tos)

  return {
    cfg = cfg, family = F, driver = driver, lang = lang, kind = kind,
    output = output, target_os = tos, shell_prefix = cfg.shell_prefix or shell_prefix,
  }
end

local function each_define(defs)
  local out, names = {}, {}
  if type(defs) == "string" then defs = { defs } end

  for _, d in ipairs(defs or {}) do
    local n, v = tostring(d):match("^([^=]+)=(.*)$")
    out[#out + 1] = { n or tostring(d), v }
  end

  for k, v in pairs(defs or {}) do
    if type(k) == "string" and v ~= false then names[#names + 1] = k end
  end
  table.sort(names)

  for _, k in ipairs(names) do out[#out + 1] = { k, defs[k] } end
  return out
end

local function per_compiler(cfg, F, comp, link)
  if not cfg.per_compiler then return end

  for _, key in ipairs({ F.style, F.name }) do
    local v = cfg.per_compiler[key]
    if v then
      if v.flags or v.ldflags then
        append(comp, v.flags or {}); append(link, v.ldflags or {})
      else
        append(comp, v)
      end
    end
  end
end

---Compose one compiler invocation.
function Build:_argv(ctx, sources, kind, output)
  local cfg, F = self.cfg, ctx.family
  local fl = F.flags
  local comp, link = {}, {}
  local linking = kind == "exe" or kind == "shared"

  local function push(dst, l)
    for _, x in ipairs(l or {}) do dst[#dst + 1] = tostring(x) end
  end

  local function feat(name, value, link_only)
    local fn = fl[name]
    if not fn or value == nil then return end
    local c, l = fn(value, ctx)
    if link_only then push(link, c) else push(comp, c); push(link, l) end
  end

  push(comp, F.base)

  feat("std", cfg.std)
  feat("target", cfg.target)
  feat("sysroot", cfg.sysroot)
  feat("bits", cfg.bits)
  feat("arch", cfg.arch)

  local w = cfg.warnings
  if w == true then w = "all" end
  for _, x in ipairs(listify(w or nil)) do feat("warn", x) end
  if cfg.werror then feat("warn", "error") end
  for _, x in ipairs(cfg.disable_warnings or {}) do feat("nowarn", tostring(x)) end

  feat("opt", cfg.opt ~= nil and tostring(cfg.opt) or nil)
  feat("debug", cfg.debug)
  feat("lto", cfg.lto)
  feat("pic", cfg.pic)
  feat("threads", cfg.threads)
  if cfg.sanitize then feat("sanitize", listify(cfg.sanitize)) end
  feat("exceptions", cfg.exceptions)
  feat("rtti", cfg.rtti)
  feat("static", cfg.static)
  feat("static_runtime", cfg.static_runtime)
  feat("crt", cfg.crt)
  feat("deps", cfg.deps)
  feat("color", cfg.color)
  feat("verbose", cfg.verbose)

  if F.defaults then push(comp, F.defaults(cfg, ctx)) end

  for _, d in ipairs(cfg.include_dirs or {}) do feat("include", d) end
  for _, d in ipairs(cfg.system_include_dirs or {}) do feat("isystem", d) end

  if fl.define then
    for _, d in ipairs(each_define(cfg.defines)) do push(comp, fl.define(d[1], d[2])) end
  end
  for _, n in ipairs(cfg.undefines or {}) do feat("undef", n) end

  if linking then
    for _, d in ipairs(cfg.lib_dirs or {}) do feat("libdir", d, true) end
    for _, d in ipairs(cfg.rpaths or {}) do feat("rpath", d, true) end
    for _, n in ipairs(cfg.frameworks or {}) do feat("framework", n, true) end
    for _, n in ipairs(cfg.libs or {}) do feat("lib", n, true) end
    feat("strip", cfg.strip, true)
  end

  push(comp, cfg.flags)
  if linking then push(link, cfg.ldflags) end
  per_compiler(cfg, F, comp, linking and link or {})
  if not linking then link = {} end

  local mode = fl.mode and fl.mode(kind, output, ctx) or {}

  local inputs = append({}, sources)
  if linking then append(inputs, cfg.objects or {}) end

  local argv = F.compose({
    driver = ctx.driver, flags = comp, mode = mode, sources = inputs, link = link,
  })

  if cfg.prefix then
    argv = append(append({}, cfg.prefix), argv)
  end

  if cfg.hook then
    local r = cfg.hook(argv, ctx)
    if type(r) == "table" then argv = r end
  end

  return self:_rsp(ctx, argv)
end

-- Move args into an @file when the command line would be too long (or when forced).
function Build:_rsp(ctx, argv)
  local rf = self.cfg.response_file
  if rf == false then return argv end

  local len = 0
  for _, a in ipairs(argv) do len = len + #a + 3 end
  if not rf and len < (is_windows and 7000 or 100000) then return argv end

  local skip = #ctx.driver + #(self.cfg.prefix or {})
  local path = type(rf) == "string" and rf or os.tmpname()
  if is_windows and type(rf) ~= "string" then
    path = (os.getenv("TEMP") or ".") .. sep .. fs.basename(path) .. ".rsp"
  end

  local lines = {}
  for i = skip + 1, #argv do
    local a = argv[i]
    if ctx.family.style == "msvc" then
      lines[#lines + 1] = '"' .. a:gsub('"', '\\"') .. '"'
    else
      lines[#lines + 1] = '"' .. a:gsub('[\\"]', "\\%0") .. '"'
    end
  end

  if not fs.write(path, table.concat(lines, "\n") .. "\n") then return argv end
  if type(rf) ~= "string" then self._tmp[#self._tmp + 1] = path end

  local head = {}
  for i = 1, skip do head[i] = argv[i] end
  head[#head + 1] = "@" .. path
  return head
end

---All commands this build would run.
---kind="object" with several sources (or `objdir`) compiles each source to its own object
---(<objdir>/<stem>.o, objdir defaults to "obj"); kind="static" does that and then archives.
---@return string[][]? argvs, string? err
function Build:commands()
  local ctx, err = self:resolve()
  if not ctx then return nil, err end
  self._ctx = ctx

  local cfg, F = self.cfg, ctx.family
  local sources = cfg.sources or {}
  local cmds, objs = {}, {}
  self._objdir = nil

  local split = ctx.kind == "static"
      or (ctx.kind == "object" and #sources > 0 and (cfg.objdir or #sources > 1))

  if split then
    local objdir = cfg.objdir
        or (ctx.kind == "static" and fs.join(fs.dirname(ctx.output), "obj"))
        or "obj"
    self._objdir = objdir
    local seen = {}

    for i, s in ipairs(sources) do
      local o = fs.join(objdir, fs.stem(s) .. F.obj_ext)
      if seen[o] then o = fs.join(objdir, fs.stem(s) .. "_" .. i .. F.obj_ext) end
      seen[o] = true
      objs[#objs + 1] = o
      cmds[#cmds + 1] = self:_argv(ctx, { s }, "object", o)
    end

    if ctx.kind == "static" then
      local ar = F.archiver(ctx.driver)
      append(ar, F.archive(ctx.output, append(append({}, objs), cfg.objects or {})))
      cmds[#cmds + 1] = ar
    end
  else
    cmds[1] = self:_argv(ctx, sources, ctx.kind, ctx.output)
    if ctx.kind == "object" and ctx.output then objs[1] = ctx.output end
  end

  self._objects = objs
  return cmds
end

---Object files this build produces (without running it).
---@return string[]? objects, string? err
function Build:objects()
  local cmds, err = self:commands()
  if not cmds then return nil, err end
  return self._objects
end

---Command lines as shell strings (no execution).
---@return string[]? lines, string? err
function Build:command_lines()
  local cmds, err = self:commands()
  if not cmds then return nil, err end

  local lines = {}
  for i, argv in ipairs(cmds) do
    lines[i] = lumake.command(argv, { cwd = self.cfg.cwd, env = self.cfg.env, shell_prefix = self._ctx.shell_prefix })
  end
  return lines
end

---Run the build. Stops at the first failing command.
---@param opts { capture: boolean?, echo: boolean? }?
---@return lumake.Result
function Build:run(opts)
  opts = opts or {}

  local cmds, err = self:commands()
  if not cmds then return { ok = false, code = -1, output = err or "", command = "" } end

  local cfg, ctx = self.cfg, self._ctx

  if cfg.mkdir ~= false then
    local dirs = {}
    if ctx.output then dirs[#dirs + 1] = fs.dirname(ctx.output) end
    if self._objdir then dirs[#dirs + 1] = self._objdir end

    for _, d in ipairs(dirs) do
      if d ~= "." and not fs.is_absolute(d) and cfg.cwd then d = fs.join(cfg.cwd, d) end
      if d ~= "." then fs.mkdir(d) end
    end
  end

  local last, outputs = nil, {}
  for _, argv in ipairs(cmds) do
    last = lumake.exec(argv, {
      cwd = cfg.cwd, env = cfg.env, shell_prefix = ctx.shell_prefix,
      capture = opts.capture, echo = opts.echo,
    })
    outputs[#outputs + 1] = last.output
    if not last.ok then break end
  end

  for _, f in ipairs(self._tmp) do os.remove(f) end
  self._tmp = {}

  ---@cast last lumake.Result
  last.output = table.concat(outputs)
  last.objects = self._objects
  return last
end

lumake.Build = Build

---@param cfg lumake.Config
---@return lumake.Build
function lumake.build(cfg) return Build.new(cfg) end

---Shortcut: lumake.Build.new(cfg):run(opts)
---@param cfg lumake.Config
---@param opts { capture: boolean?, echo: boolean? }?
---@return lumake.Result
function lumake.compile(cfg, opts) return Build.new(cfg):run(opts) end

--------------------------------------------------------------------------------
-- Linker
--------------------------------------------------------------------------------

---Links objects / archives / shared libs. Uses the compiler *driver* by default
---(so libc/libstdc++ startup files and runtimes are handled for you); MSVC uses link.exe.
---Set `lang = "c++"` when linking C++ objects with gcc/clang (selects g++/clang++).
---@class lumake.LinkConfig
---@field objects string[] inputs: .o/.obj, .a/.lib, .so/.dylib/.dll, ...
---@field output string? default derived from the first input
---@field kind ("exe"|"shared"|"static")? "static" archives (ar / lib.exe / zig ar)
---@field lang lumake.Lang? default "c"; "c++" picks g++/clang++/zig c++
---@field compiler string? family name or executable (same as lumake.Config)
---@field family string|lumake.Family?
---@field driver string|string[]? exact driver / linker argv prefix
---@field direct boolean? talk to the raw linker (ld, ld.lld, wasm-ld) instead of the driver; you supply startup files
---@field ld string|string[]? raw linker for `direct`
---@field linker string? driver-level linker choice: "lld","mold","gold","bfd" or a path (-fuse-ld=)
---@field lib_dirs string[]?
---@field libs string[]? names ("m"), files ("libfoo.a"), or raw ("-lfoo")
---@field static_libs string[]? names forced to link statically (-Bstatic ... -Bdynamic)
---@field whole_archive string[]? archives linked whole (--whole-archive / /WHOLEARCHIVE)
---@field group boolean? wrap `libs` in --start-group/--end-group (circular deps)
---@field rpaths string[]?
---@field frameworks string[]? macOS
---@field soname string? shared lib name (install_name on macOS)
---@field map string? write a link map file
---@field entry string? entry symbol
---@field script string? GNU linker script (-T)
---@field version_script string?
---@field implib string? import library to emit (Windows)
---@field def string? .def file (MSVC)
---@field subsystem string? Windows: "console"|"windows"
---@field gc_sections boolean? drop unused sections (--gc-sections / -dead_strip / /OPT:REF)
---@field pie boolean? true = -pie, false = -no-pie
---@field strip boolean?
---@field nostdlib boolean?
---@field nodefaultlibs boolean?
---@field nostartfiles boolean?
---@field lto (boolean|"thin")?
---@field sanitize (string|string[])?
---@field threads boolean?
---@field static boolean? -static
---@field static_runtime boolean?
---@field debug (boolean|"line"|"full")?
---@field bits (32|64)?
---@field target string?
---@field target_os string?
---@field sysroot string?
---@field ldflags string[]? raw link flags
---@field per_compiler table<string, string[]|{flags:string[]?, ldflags:string[]?}>?
---@field hook (fun(argv:string[], ctx:table):string[])?
---@field prefix string[]?
---@field shell_prefix string?
---@field env table<string,string>?
---@field cwd string?
---@field response_file (boolean|string)?
---@field mkdir boolean?

---@class lumake.Linker
---@field cfg lumake.LinkConfig
local Linker = {}
Linker.__index = Linker

---@param cfg lumake.LinkConfig?
---@return lumake.Linker
function Linker.new(cfg)
  return setmetatable({ cfg = cfg or {}, _tmp = {} }, Linker)
end

Linker.set = Build.set
Linker.add = Build.add
Linker._rsp = Build._rsp
Linker.command_lines = Build.command_lines

---@return table? ctx, string? err
function Linker:resolve()
  local cfg = self.cfg
  local inputs = cfg.objects or {}

  if #inputs == 0 and #(cfg.whole_archive or {}) == 0 then return nil, "no objects/inputs to link" end

  local lang = cfg.lang or "c"
  local kind = cfg.kind or "exe"

  local F, driver, sp = resolve_toolchain(cfg, lang)
  if not F then return nil, driver --[[@as string]] end

  local direct = cfg.direct and F.style == "gnu" or false

  if kind ~= "static" then
    if F.style == "msvc" and not cfg.driver then
      local p = lumake.find_program(F.link_exes or { "link" })
      if p then
        driver = { p }
      else
        sp = sp or lumake.find_vcvars(cfg.bits == 32 and "x86" or "x64")
        driver = { "link" }
      end
    elseif direct then
      if cfg.ld then
        driver = type(cfg.ld) == "table" and append({}, cfg.ld) or { cfg.ld }
      else
        local p = F.ld_exes and lumake.find_program(F.ld_exes)
        if not p then return nil, "no raw linker found for " .. F.name .. " (set `ld`)" end
        driver = { p }
      end
    end
  end

  local tos = target_os_of(cfg, F)

  return {
    cfg = cfg, family = F, driver = driver, lang = lang, kind = kind, direct = direct,
    output = cfg.output or default_output(cfg, F, kind, tos),
    target_os = tos, shell_prefix = cfg.shell_prefix or sp,
  }
end

function Linker:_argv(ctx)
  local cfg, F = self.cfg, ctx.family
  local fl, lk = F.flags, F.link or {}
  local gnu = F.style == "gnu"
  local pre, tail, dummy = {}, {}, {}

  local function push(dst, l)
    for _, x in ipairs(l or {}) do dst[#dst + 1] = tostring(x) end
  end

  -- reuse the compile-time generators; gnu drivers take their "compile" flags at link time too
  local function common(name, value)
    local fn = fl[name]
    if not fn or value == nil or ctx.direct then return end
    local c, l = fn(value, ctx)
    if gnu then push(pre, c) end
    push(pre, l)
  end

  local function special(name, value)
    local fn = lk[name]
    if fn and value ~= nil and value ~= false then push(pre, fn(value, ctx)) end
  end

  push(pre, F.link_base)

  common("target", cfg.target)
  common("sysroot", cfg.sysroot)
  common("bits", cfg.bits)
  common("lto", cfg.lto)
  if cfg.sanitize then common("sanitize", listify(cfg.sanitize)) end
  common("threads", cfg.threads)
  common("static", cfg.static)
  common("static_runtime", cfg.static_runtime)
  common("debug", cfg.debug)
  common("strip", cfg.strip)

  special("linker", cfg.linker)
  special("gc_sections", cfg.gc_sections)
  special("nostdlib", cfg.nostdlib)
  special("nodefaultlibs", cfg.nodefaultlibs)
  special("nostartfiles", cfg.nostartfiles)
  special("entry", cfg.entry)
  special("soname", cfg.soname)
  special("map", cfg.map)
  special("script", cfg.script)
  special("version_script", cfg.version_script)
  special("implib", cfg.implib)
  special("subsystem", cfg.subsystem)
  special("def", cfg.def)
  if cfg.pie ~= nil and lk.pie then push(pre, lk.pie(cfg.pie, ctx)) end

  if fl.libdir then
    for _, d in ipairs(cfg.lib_dirs or {}) do push(tail, fl.libdir(d)) end
  end
  if lk.rpath then
    for _, d in ipairs(cfg.rpaths or {}) do push(tail, lk.rpath(d, ctx)) end
  end
  if fl.framework then
    for _, n in ipairs(cfg.frameworks or {}) do push(tail, fl.framework(n)) end
  end

  for _, p in ipairs(cfg.whole_archive or {}) do
    push(tail, lk.whole_archive and lk.whole_archive(p, ctx) or { p })
  end

  local libflags = {}
  for _, n in ipairs(cfg.libs or {}) do push(libflags, fl.lib and fl.lib(n) or { n }) end
  if cfg.group and lk.group and #libflags > 0 then
    push(tail, lk.group(libflags, ctx))
  else
    push(tail, libflags)
  end

  for _, n in ipairs(cfg.static_libs or {}) do
    push(tail, lk.static_lib and lk.static_lib(n, ctx) or (fl.lib and fl.lib(n)) or { n })
  end

  push(tail, cfg.ldflags)
  per_compiler(cfg, F, dummy, tail)

  local mode = lk.mode and lk.mode(ctx.kind, ctx.output, ctx) or {}

  local argv = append({}, ctx.driver)
  append(argv, pre); append(argv, mode); append(argv, cfg.objects or {}); append(argv, tail)

  if cfg.prefix then argv = append(append({}, cfg.prefix), argv) end

  if cfg.hook then
    local r = cfg.hook(argv, ctx)
    if type(r) == "table" then argv = r end
  end

  return self:_rsp(ctx, argv)
end

---@return string[][]? argvs, string? err
function Linker:commands()
  local ctx, err = self:resolve()
  if not ctx then return nil, err end
  self._ctx = ctx

  if ctx.kind == "static" then
    local ar = ctx.family.archiver(ctx.driver)
    append(ar, ctx.family.archive(ctx.output, self.cfg.objects or {}))
    return { ar }
  end

  return { self:_argv(ctx) }
end

---@param opts { capture: boolean?, echo: boolean? }?
---@return lumake.Result
function Linker:run(opts)
  opts = opts or {}

  local cmds, err = self:commands()
  if not cmds then return { ok = false, code = -1, output = err or "", command = "" } end

  local cfg, ctx = self.cfg, self._ctx

  if cfg.mkdir ~= false and ctx.output then
    local d = fs.dirname(ctx.output)
    if d ~= "." then
      if not fs.is_absolute(d) and cfg.cwd then d = fs.join(cfg.cwd, d) end
      fs.mkdir(d)
    end
  end

  local last, outputs = nil, {}
  for _, argv in ipairs(cmds) do
    last = lumake.exec(argv, {
      cwd = cfg.cwd, env = cfg.env, shell_prefix = ctx.shell_prefix,
      capture = opts.capture, echo = opts.echo,
    })
    outputs[#outputs + 1] = last.output
    if not last.ok then break end
  end

  for _, f in ipairs(self._tmp) do os.remove(f) end
  self._tmp = {}

  ---@cast last lumake.Result
  last.output = table.concat(outputs)
  return last
end

lumake.Linker = Linker

---Optional typed constructor: lumake.LinkConfig.new{ ... }
lumake.LinkConfig = { new = function(t) return t or {} end }

---@param cfg lumake.LinkConfig
---@return lumake.Linker
function lumake.linker(cfg) return Linker.new(cfg) end

---Shortcut: lumake.Linker.new(cfg):run(opts)
---@param cfg lumake.LinkConfig
---@param opts { capture: boolean?, echo: boolean? }?
---@return lumake.Result
function lumake.link(cfg, opts) return Linker.new(cfg):run(opts) end

local function copy(t)
  local c = {}
  for k, v in pairs(t) do c[k] = v end
  return c
end

---Compile every source to an object, then link them (plus any prebuilt `objects`).
---Takes one table: compile fields (std, include_dirs, defines, ...) and link fields (libs, lib_dirs, ...).
---@param cfg lumake.Config|lumake.LinkConfig
---@param opts { capture: boolean?, echo: boolean? }?
---@return lumake.Result
function lumake.project(cfg, opts)
  local ccfg = copy(cfg)
  ccfg.kind, ccfg.output, ccfg.objects = "object", nil, nil
  ccfg.objdir = cfg.objdir or fs.join(fs.dirname(cfg.output or "."), "obj")
  if cfg.kind == "shared" and ccfg.pic == nil then ccfg.pic = true end

  local r = Build.new(ccfg):run(opts)
  if not r.ok then return r end

  local lcfg = copy(cfg)
  lcfg.sources = nil
  lcfg.lang = cfg.lang or guess_lang(cfg.sources or {})
  lcfg.objects = append(append({}, r.objects or {}), cfg.objects or {})

  local l = Linker.new(lcfg):run(opts)
  l.objects = r.objects
  l.output = (r.output or "") .. l.output
  return l
end

return lumake