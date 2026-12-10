local cxx = {
  "src/algo.cpp",
  "src/async_handler.cpp",
  "src/attribute.cpp",
  "src/audio.cpp",
  "src/audio_decoder.cpp",
  "src/audio_decoder_base.cpp",
  "src/audio_decoder_midi.cpp",
  "src/audio_generic.cpp",
  "src/audio_generic_midiout.cpp",
  "src/audio_midi.cpp",
  "src/audio_resampler.cpp",
  "src/audio_secache.cpp",
  "src/autobattle.cpp",
  "src/background.cpp",
  "src/baseui.cpp",
  "src/battle_animation.cpp",
  "src/bitmap.cpp",
  "src/cache.cpp",
  "src/cmdline_parser.cpp",
  "src/decoder_drwav.cpp",
  "src/decoder_fluidsynth.cpp",
  "src/decoder_fmmidi.cpp",
  "src/decoder_libsndfile.cpp",
  "src/decoder_mpg123.cpp",
  "src/decoder_oggvorbis.cpp",
  "src/decoder_opus.cpp",
  "src/decoder_wildmidi.cpp",
  "src/decoder_xmp.cpp",
  "src/directory_tree.cpp",
  "src/drawable.cpp",
  "src/drawable_list.cpp",
  "src/drawable_mgr.cpp",
  "src/dynrpg_easyrpg.cpp",
  "src/dynrpg_textplugin.cpp",
  "src/enemyai.cpp",
  "src/exe_reader.cpp",
  "src/feature.cpp",
  "src/fileext_guesser.cpp",
  "src/filefinder.cpp",
  "src/filefinder_rtp.cpp",
  "src/filesystem.cpp",
  "src/filesystem_hook.cpp",
  "src/filesystem_lzh.cpp",
  "src/filesystem_native.cpp",
  "src/filesystem_root.cpp",
  "src/filesystem_stream.cpp",
  "src/filesystem_zip.cpp",
  "src/font.cpp",
  "src/fps_overlay.cpp",
  "src/frame.cpp",
  "src/game_actor.cpp",
  "src/game_actors.cpp",
  "src/game_battle.cpp",
  "src/game_battlealgorithm.cpp",
  "src/game_battler.cpp",
  "src/game_character.cpp",
  "src/game_clock.cpp",
  "src/game_commonevent.cpp",
  "src/game_config.cpp",
  "src/game_config_game.cpp",
  "src/game_destiny.cpp",
  "src/game_dynrpg.cpp",
  "src/game_enemy.cpp",
  "src/game_enemyparty.cpp",
  "src/game_event.cpp",
  "src/game_ineluki.cpp",
  "src/game_interpreter.cpp",
  "src/game_interpreter_battle.cpp",
  "src/game_interpreter_control_variables.cpp",
  "src/game_interpreter_map.cpp",
  "src/game_interpreter_shared.cpp",
  "src/game_map.cpp",
  "src/game_message.cpp",
  "src/game_message_terms.cpp",
  "src/game_party.cpp",
  "src/game_party_base.cpp",
  "src/game_pictures.cpp",
  "src/game_player.cpp",
  "src/game_quit.cpp",
  "src/game_screen.cpp",
  "src/game_strings.cpp",
  "src/game_switches.cpp",
  "src/game_system.cpp",
  "src/game_targets.cpp",
  "src/game_variables.cpp",
  "src/game_vehicle.cpp",
  "src/game_windows.cpp",
  "src/graphics.cpp",
  "src/hslrgb.cpp",
  "src/image_bmp.cpp",
  "src/image_png.cpp",
  "src/image_xyz.cpp",
  "src/input.cpp",
  "src/input_buttons_desktop.cpp",
  "src/input_source.cpp",
  "src/instrumentation.cpp",
  "src/json_helper.cpp",
  "src/lcf_data.cpp",
  "src/main_data.cpp",
  "src/maniac_patch.cpp",
  "src/message_overlay.cpp",
  "src/meta.cpp",
  "src/midisequencer.cpp",
  "src/midisynth.cpp",
  "src/output.cpp",
  "src/pending_message.cpp",
  "src/plane.cpp",
  "src/platform.cpp",
  "src/player.cpp",
  "src/rand.cpp",
  "src/rect.cpp",
  "src/registry.cpp",
  "src/registry_wine.cpp",
  "src/rtp.cpp",
  "src/rtp_table.cpp",
  "src/scene.cpp",
  "src/scene_actortarget.cpp",
  "src/scene_battle.cpp",
  "src/scene_battle_rpg2k.cpp",
  "src/scene_battle_rpg2k3.cpp",
  "src/scene_debug.cpp",
  "src/scene_end.cpp",
  "src/scene_equip.cpp",
  "src/scene_file.cpp",
  "src/scene_gamebrowser.cpp",
  "src/scene_gameover.cpp",
  "src/scene_import.cpp",
  "src/scene_item.cpp",
  "src/scene_language.cpp",
  "src/scene_load.cpp",
  "src/scene_logo.cpp",
  "src/scene_map.cpp",
  "src/scene_menu.cpp",
  "src/scene_name.cpp",
  "src/scene_order.cpp",
  "src/scene_save.cpp",
  "src/scene_settings.cpp",
  "src/scene_shop.cpp",
  "src/scene_skill.cpp",
  "src/scene_status.cpp",
  "src/scene_teleport.cpp",
  "src/scene_title.cpp",
  "src/screen.cpp",
  "src/sprite.cpp",
  "src/sprite_actor.cpp",
  "src/sprite_airshipshadow.cpp",
  "src/sprite_battler.cpp",
  "src/sprite_character.cpp",
  "src/sprite_enemy.cpp",
  "src/sprite_picture.cpp",
  "src/sprite_timer.cpp",
  "src/sprite_weapon.cpp",
  "src/spriteset_battle.cpp",
  "src/spriteset_map.cpp",
  "src/state.cpp",
  "src/string_view.cpp",
  "src/text.cpp",
  "src/tilemap.cpp",
  "src/tilemap_layer.cpp",
  "src/transition.cpp",
  "src/translation.cpp",
  "src/utils.cpp",
  "src/version.cpp",
  "src/weather.cpp",
  "src/window.cpp",
  "src/window_about.cpp",
  "src/window_actorinfo.cpp",
  "src/window_actorsp.cpp",
  "src/window_actorstatus.cpp",
  "src/window_actortarget.cpp",
  "src/window_base.cpp",
  "src/window_battlemessage.cpp",
  "src/window_battlestatus.cpp",
  "src/window_command.cpp",
  "src/window_command_horizontal.cpp",
  "src/window_equip.cpp",
  "src/window_equipitem.cpp",
  "src/window_equipstatus.cpp",
  "src/window_face.cpp",
  "src/window_gamelist.cpp",
  "src/window_gold.cpp",
  "src/window_help.cpp",
  "src/window_import_progress.cpp",
  "src/window_input_settings.cpp",
  "src/window_interpreter.cpp",
  "src/window_item.cpp",
  "src/window_keyboard.cpp",
  "src/window_menustatus.cpp",
  "src/window_message.cpp",
  "src/window_name.cpp",
  "src/window_numberinput.cpp",
  "src/window_paramstatus.cpp",
  "src/window_savefile.cpp",
  "src/window_selectable.cpp",
  "src/window_settings.cpp",
  "src/window_shop.cpp",
  "src/window_shopbuy.cpp",
  "src/window_shopnumber.cpp",
  "src/window_shopparty.cpp",
  "src/window_shopsell.cpp",
  "src/window_shopstatus.cpp",
  "src/window_skill.cpp",
  "src/window_skillstatus.cpp",
  "src/window_stringview.cpp",
  "src/window_targetstatus.cpp",
  "src/window_teleport.cpp",
  "src/window_varlist.cpp",
}


-- Compiler
local compiler = os.getenv("CXX") or "arm-none-eabi-c++"
local output = "build/easy-nds-player.elf"

-- Global configuration
local compile_flags = {
  "-O2",
  "-std=c++17",
  "-Wall",
  "-Wextra",
  "-march=armv5te",
  "-mtune=arm946e-s",

}

local include_dirs = {
  "/opt/devkitpro/libnds/include",
  "/opt/devkitpro/calico/include",
}

local defines = {
  "__NDS__=1",
  "ARM0=1",
}

local link_flags = {
  "-L/opt/devkitpro/libnds/lib",
  "-L/opt/devkitpro/calico/lib",
  "-specs=/opt/devkitpro/calico/share/ds9.specs",
}

local libraries = {
  -- "-lz",
  -- "-lpthread",
}

-- Extra arguments passed to this script are forwarded to compilation
-- and linking. Example: lua build.lua -DDEBUG -g
local extra_args = arg or {}

-- Shell escaping
local function quote(s)
  return "'" .. tostring(s):gsub("'", "'\\''") .. "'"
end

local function join(args)
  local result = {}
  for _, value in ipairs(args) do
    result[#result + 1] = quote(value)
  end
  return table.concat(result, " ")
end

local function run(command)
  print(command)
  local ok = os.execute(command)

  if ok ~= true and ok ~= 0 then
    warn("Command failed!")
  end
end

-- Prepare build directory
run("mkdir -p " .. quote("build"))

local objects = {}

-- Build compiler arguments
local common_flags = {}

for _, dir in ipairs(include_dirs) do
  common_flags[#common_flags + 1] = "-I" .. dir
end

for _, define in ipairs(defines) do
  common_flags[#common_flags + 1] = "-D" .. define
end

for _, flag in ipairs(extra_args) do
  common_flags[#common_flags + 1] = flag
end

-- Compile each source file
for _, source in ipairs(cxx) do
  local object = "build/" .. source:gsub("^src/", ""):gsub("%.cpp$", ".o")

  objects[#objects + 1] = object

  local command = table.concat({
    quote(compiler),
    join(common_flags),
    join(compile_flags),
    quote(source),
    "-o",
    quote(object),
  }, " ")

  run(command)
end

-- Link everything
local command = table.concat({
  quote(compiler),
  join(objects),
  join(link_flags),
  join(libraries),
  join(extra_args),
  "-o",
  quote(output),
}, " ")

run(command)

print("Build complete: " .. output)
