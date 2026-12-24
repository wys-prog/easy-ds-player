---@meta
--- xmake API IntelliSense stubs for Lua Language Server.
--- Put this file in your project root as xmake-api.lua and add it to
--- workspace.library in .luarc.json. This file is documentation only:
--- do not import it from xmake.lua and do not execute it.
---
--- API references:
--- https://xmake.io/api/
--- https://xmake.io/guide/project-configuration/syntax-description.html

---@alias XmakeString string
---@alias XmakeStrings string|string[]
---@alias XmakeValue any
---@alias XmakePlatform "windows"|"linux"|"macosx"|"iphoneos"|"android"|"mingw"|"cross"
---@alias XmakeKind "binary"|"static"|"shared"|"object"|"headeronly"|"phony"
---@alias XmakeVisibility "public"|"private"|"interface"

---@class XmakeFileOptions
---@field defines XmakeStrings
---@field includedirs XmakeStrings
---@field languages string|string[]
---@field rules XmakeStrings
---@field force table
---@field sourcekind string
---@field cflags XmakeStrings
---@field cxxflags XmakeStrings
---@field cxflags XmakeStrings
---@field ldflags XmakeStrings
---@field links XmakeStrings
---@field linkdirs XmakeStrings

---@class XmakeTargetOptions
---@field kind XmakeKind
---@field files XmakeStrings
---@field deps XmakeStrings
---@field defines XmakeStrings
---@field includedirs XmakeStrings
---@field links XmakeStrings
---@field linkdirs XmakeStrings
---@field languages XmakeStrings
---@field rules XmakeStrings
---@field group string
---@field default boolean
---@field configs table
---@field values table

---@class XmakeOptionOptions
---@field default any
---@field showmenu boolean
---@field description string
---@field type string
---@field values table
---@field category string
---@field readonly boolean
---@field confirm boolean

---@class XmakeTaskOptions
---@field menu table
---@field shortname string
---@field description string
---@field category string
---@field options table

---@class XmakeRuleOptions
---@field description string
---@field extensions XmakeStrings
---@field sourcekinds XmakeStrings
---@field hooks table
---@field deps XmakeStrings

---@class XmakePackageOptions
---@field configs table
---@field system boolean
---@field alias string
---@field version string
---@field debug boolean
---@field shared boolean
---@field links XmakeStrings
---@field includedirs XmakeStrings
---@field defines XmakeStrings

---@class XmakeTarget
local target_instance = {}

---@return string
function target_instance:name() end
---@return string
function target_instance:kind() end
---@return string
function target_instance:plat() end
---@return string
function target_instance:arch() end
---@return string
function target_instance:mode() end
---@return string
function target_instance:scriptdir() end
---@return string
function target_instance:projectdir() end
---@param key string
---@return any
function target_instance:get(key) end
---@param key string
---@param value any
function target_instance:set(key, value) end
---@param key string
---@param value any
function target_instance:add(key, value) end
---@param key string
---@return boolean
function target_instance:has(key) end
---@param name string
---@return boolean
function target_instance:has_package(name) end
---@param name string
---@return boolean
function target_instance:has_config(name) end
---@param name string
---@return any
function target_instance:config(name) end
---@param name string
---@return boolean
function target_instance:has_tool(name) end
---@param name string
---@return boolean
function target_instance:has_cfuncs(name, opt) end
---@param name string
---@return boolean
function target_instance:has_cxxfuncs(name, opt) end
---@param name string
---@return boolean
function target_instance:has_ctypes(name, opt) end
---@param name string
---@return string
function target_instance:targetfile() end
---@return string
function target_instance:targetdir() end
---@return string
function target_instance:installdir() end
---@return string[]
function target_instance:sourcefiles() end
---@return string[]
function target_instance:objectfiles() end
---@return string[]
function target_instance:orderdeps() end
---@param name string
---@return XmakeTarget|nil
function target_instance:dep(name) end
---@return XmakeTarget[]
function target_instance:deps() end
---@param name string
---@return boolean
function target_instance:is_plat(name) end
---@param name string
---@return boolean
function target_instance:is_arch(name) end
---@param name string
---@return boolean
function target_instance:is_kind(name) end
---@param name string
---@return boolean
function target_instance:is_mode(name) end

---@class XmakeOption
---@field name fun(self):string
---@field get fun(self, key:string):any
---@field value fun(self):any
---@field enabled fun(self):boolean

---@class XmakeTask
---@field name fun(self):string
---@field get fun(self, key:string):any

---@class XmakeRule
---@field name fun(self):string
---@field get fun(self, key:string):any

-- ============================================================================
-- Project / global description API
-- ============================================================================

---@param name string
---@param version? string
function set_project(name, version) end
---@param version string
function set_version(version) end
---@param description string
function set_description(description) end
---@param url string
function set_url(url) end
---@param email string
function set_email(email) end
---@param author string
function set_author(author) end
---@param copyright string
function set_copyright(copyright) end
---@param license string
function set_license(license) end
---@param buildir string
function set_buildir(buildir) end
---@param value string|boolean
function set_policy(name, value) end
---@param languages XmakeStrings
function set_languages(...) end
---@param name string
---@param ... any
function add_rules(name, ...) end
---@param name string
---@param ... any
function add_requires(name, ...) end
---@param name string
---@param ... any
function add_packages(name, ...) end
---@param name string
---@param ... any
function add_repositories(name, ...) end
---@param paths XmakeStrings
---@param ... any
function includes(paths, ...) end
---@param name string
---@param ... any
function set_config(name, ...) end
---@param name string
---@param ... any
function add_defines(name, ...) end
---@param name string
---@param ... any
function add_undefines(name, ...) end
---@param dir string
---@param ... any
function add_includedirs(dir, ...) end
---@param file string
---@param ... any
function add_files(file, ...) end
---@param file string
---@param ... any
function add_headerfiles(file, ...) end
---@param name string
---@param ... any
function add_links(name, ...) end
---@param dir string
---@param ... any
function add_linkdirs(dir, ...) end
---@param flag string
---@param ... any
function add_cflags(flag, ...) end
---@param flag string
---@param ... any
function add_cxxflags(flag, ...) end
---@param flag string
---@param ... any
function add_cxflags(flag, ...) end
---@param flag string
---@param ... any
function add_asflags(flag, ...) end
---@param flag string
---@param ... any
function add_ldflags(flag, ...) end
---@param flag string
---@param ... any
function add_arflags(flag, ...) end
---@param name string
---@param ... any
function add_deps(name, ...) end
---@param name string
---@param ... any
function add_options(name, ...) end
---@param name string
---@param ... any
function add_extrafiles(name, ...) end
---@param name string
---@param ... any
function add_runenvs(name, ...) end
---@param name string
---@param ... any
function add_installfiles(name, ...) end
---@param name string
---@param ... any
function add_configfiles(name, ...) end
---@param name string
---@param ... any
function add_files(name, ...) end
---@param name string
---@param ... any
function add_vectorexts(name, ...) end

-- ============================================================================
-- Target declaration and target-scope setters
-- ============================================================================

---@param name string
---@param opt? XmakeTargetOptions
---@return XmakeTarget
function target(name, opt) end
---@param kind XmakeKind
function set_kind(kind) end
---@param name string
function set_basename(name) end
---@param name string
function set_filename(name) end
---@param name string
function set_prefixname(name) end
---@param name string
function set_suffixname(name) end
---@param dir string
function set_targetdir(dir) end
---@param dir string
function set_objectdir(dir) end
---@param dir string
function set_dependir(dir) end
---@param dir string
function set_rundir(dir) end
---@param dir string
function set_installdir(dir) end
---@param value boolean
function set_default(value) end
---@param value boolean
function set_enabled(value) end
---@param value boolean
function set_warnings(value) end
---@param value boolean
function set_optimize(value) end
---@param value boolean
function set_symbols(value) end
---@param value boolean
function set_strip(value) end
---@param value boolean
function set_fpmodels(value) end
---@param value boolean
function set_exceptions(value) end
---@param value boolean
function set_runtimes(value) end
---@param name string
function set_group(name) end
---@param name string
function set_category(name) end
---@param name string
function set_prefix(name) end
---@param name string
function set_extension(name) end
---@param value string
function set_languages(value) end
---@param value string
function set_arch(value) end
---@param value string
function set_plat(value) end
---@param value string
function set_mode(value) end
---@param value string
function set_toolchains(value) end
---@param name string
function set_values(name, ...) end
---@param name string
function set_config(name, ...) end
---@param name string
function set_policy(name, value) end
---@param name string
function set_symbols(name) end
---@param name string
function set_warnings(name) end
---@param name string
function set_optimize(name) end
---@param name string
function set_fpmodels(name) end
---@param name string
function set_exceptions(name) end
---@param name string
function set_runtimes(name) end

-- ============================================================================
-- Options
-- ============================================================================

---@param name string
---@param opt? XmakeOptionOptions
function option(name, opt) end
---@param value any
function set_default(value) end
---@param value boolean
function set_showmenu(value) end
---@param value string
function set_description(value) end
---@param value string
function set_option_category(value) end
---@param value table
function set_values(value) end
---@param value string
function set_option_type(value) end
---@param value boolean
function set_option_readonly(value) end
---@param value boolean
function set_option_confirm(value) end
---@param name string
---@return any
function get_config(name) end
---@param name string
---@return boolean
function has_config(name) end

-- ============================================================================
-- Tasks and rules
-- ============================================================================

---@param name string
---@param opt? XmakeTaskOptions
function task(name, opt) end
---@param name string
---@param opt? XmakeRuleOptions
function rule(name, opt) end
---@param callback fun(...)
function on_run(callback) end
---@param callback fun(...)
function on_load(callback) end
---@param callback fun(...)
function on_config(callback) end
---@param callback fun(...)
function on_prepare(callback) end
---@param callback fun(...)
function on_build(callback) end
---@param callback fun(...)
function before_build(callback) end
---@param callback fun(...)
function after_build(callback) end
---@param callback fun(...)
function on_clean(callback) end
---@param callback fun(...)
function on_install(callback) end
---@param callback fun(...)
function on_uninstall(callback) end
---@param callback fun(...)
function on_package(callback) end
---@param callback fun(...)
function on_test(callback) end
---@param callback fun(...)
function on_link(callback) end
---@param callback fun(...)
function on_compile(callback) end
---@param name string
function set_menu(name, ...) end
---@param name string
function set_menu_option(name, ...) end

-- ============================================================================
-- Conditions / configuration helpers
-- ============================================================================

---@param ... string
---@return boolean
function is_plat(...) end
---@param ... string
---@return boolean
function is_arch(...) end
---@param ... string
---@return boolean
function is_host(...) end
---@param ... string
---@return boolean
function is_mode(...) end
---@param ... string
---@return boolean
function is_kind(...) end
---@param ... string
---@return boolean
function is_config(...) end
---@param name string
---@return boolean
function has_config(name) end
---@param name string
---@return boolean
function has_package(name) end
---@param name string
---@return boolean
function has_tool(name) end
---@param name string
---@return boolean
function has_cfuncs(name, opt) end
---@param name string
---@return boolean
function has_cxxfuncs(name, opt) end
---@param name string
---@return boolean
function has_ctypes(name, opt) end
---@param name string
---@return boolean
function has_cincludes(name, opt) end
---@param name string
---@return boolean
function has_cxxincludes(name, opt) end
---@param name string
---@return boolean
function has_features(name, opt) end

-- ============================================================================
-- Imports / module loader
-- ============================================================================

---@param name string
---@return any
function import(name) end
---@param name string
---@return any
function includes(name) end

-- ============================================================================
-- xmake extended os module (the real xmake os module has more functions)
-- ============================================================================

---@class XmakeOs
os = {}

---@param source string
---@param destination string
---@param options? table
function os.cp(source, destination, options) end
---@param source string
---@param destination string
---@param options? table
function os.mv(source, destination, options) end
---@param path string
---@param options? table
function os.rm(path, options) end
---@param path string
function os.mkdir(path) end
---@param path string
---@return boolean
function os.isdir(path) end
---@param path string
---@return boolean
function os.isfile(path) end
---@param path string
---@return boolean
function os.exists(path) end
---@param path string
---@return string
function os.curdir() end
---@return string
function os.scriptdir() end
---@return string
function os.projectdir() end
---@return string
function os.tmpdir() end
---@param path string
---@return string
function os.realpath(path) end
---@param command string
---@param ... any
---@return integer
function os.exec(command, ...) end
---@param command string
---@param ... any
---@return string
function os.iorun(command, ...) end
---@param command string
---@param ... any
---@return string
function os.iorunv(command, ...) end
---@param command string
---@param ... any
---@return integer
function os.run(command, ...) end
---@param command string
---@param ... any
---@return integer
function os.runv(command, ...) end
---@param command string
---@param ... any
---@return string
function os.iorunv(command, ...) end
---@param path string
---@return string
function os.filedir(path) end
---@param path string
---@return string
function os.filename(path) end
---@param path string
---@return string
function os.filesize(path) end
---@param path string
---@return integer
function os.mtime(path) end
---@param path string
---@return string[]
function os.files(path) end
---@param path string
---@return string[]
function os.dirs(path) end
---@param path string
---@return boolean
function os.islink(path) end
---@param path string
---@return string
function os.getenv(name) end
---@param name string
---@param value string
function os.setenv(name, value) end
---@param seconds number
function os.sleep(seconds) end
---@return number
function os.time() end
---@return string
function os.date(format, time) end
---@param path string
---@param mode? string
---@return boolean
function os.access(path, mode) end

-- ============================================================================
-- path module
-- ============================================================================

---@class XmakePath
path = {}
---@param ... string
---@return string
function path.join(...) end
---@param value string
---@return string
function path.absolute(value) end
---@param value string
---@return string
function path.relative(value, rootdir) end
---@param value string
---@return string
function path.translate(value) end
---@param value string
---@return string
function path.normalize(value) end
---@param value string
---@return string
function path.directory(value) end
---@param value string
---@return string
function path.filename(value) end
---@param value string
---@return string
function path.basename(value) end
---@param value string
---@return string
function path.extension(value) end
---@param value string
---@return string
function path.splitenv(value) end
---@param value string
---@return string
function path.unix(value) end
---@param value string
---@return string
function path.is_absolute(value) end

-- ============================================================================
-- io / file helpers exposed by xmake
-- ============================================================================

---@param filename string
---@param content string
---@param opt? table
function io.writefile(filename, content, opt) end
---@param filename string
---@return string|nil
function io.readfile(filename) end
---@param filename string
---@return boolean
function io.exists(filename) end
---@param filename string
---@return boolean
function io.isdir(filename) end
---@param filename string
---@return boolean
function io.isfile(filename) end

-- ============================================================================
-- Common xmake globals
-- ============================================================================

---@param ... any
function print(...) end
---@param fmt string
---@param ... any
---@return string
function format(fmt, ...) end
---@param value string
---@return string[]
function split(value, delimiter) end
---@param value string
---@return string
function trim(value) end
---@param value string
---@return string
function lower(value) end
---@param value string
---@return string
function upper(value) end
---@param value string
---@return boolean
function try(function_, ...) end
---@param message string
function raise(message) end
---@param value any
---@return boolean
function is_main(value) end

-- ============================================================================
-- Common xmake project/configuration helpers
-- ============================================================================

---@param name string
---@param ... any
function set_configvar(name, ...) end
---@param name string
---@param ... any
function add_configvar(name, ...) end
---@param name string
---@param ... any
function add_defines(name, ...) end
---@param name string
---@param ... any
function add_cxflags(name, ...) end
---@param name string
---@param ... any
function add_ldflags(name, ...) end
---@param name string
---@param ... any
function add_syslinks(name, ...) end
---@param name string
---@param ... any
function add_frameworks(name, ...) end
---@param name string
---@param ... any
function add_frameworkdirs(name, ...) end
---@param name string
---@param ... any
function add_rpathdirs(name, ...) end
---@param name string
---@param ... any
function add_runenvs(name, ...) end
---@param name string
---@param ... any
function add_packages(name, ...) end
---@param name string
---@param ... any
function add_requires(name, ...) end
---@param name string
---@param ... any
function add_repositories(name, ...) end
---@param name string
---@param ... any
function add_deps(name, ...) end
---@param name string
---@param ... any
function add_rules(name, ...) end

-- ============================================================================
-- Frequently used callback argument shapes
-- ============================================================================

---@alias XmakeTargetCallback fun(target:XmakeTarget)
---@alias XmakeTaskCallback fun()
---@alias XmakeOptionCallback fun(option:XmakeOption)
---@alias XmakeRuleCallback fun(target:XmakeTarget, sourcefile:string, opt:table)

-- ============================================================================
-- Notes:
-- - This is a practical starter stub, not an exhaustive generated copy of every
--   xmake API. The xmake API evolves; consult https://xmake.io/api/ for details.
-- - xmake has distinct description and script domains. Some functions are only
--   valid in one domain even though they are globally visible to LuaLS here.
-- - For best completion in xmake.lua, prefer callback scope syntax:
--       target("app", function ()
--           set_kind("binary")
--           add_files("src/*.cpp")
--       end)
--   This is easier for ordinary Lua tooling to understand than implicit scopes.
