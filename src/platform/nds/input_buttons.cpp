/**
 * wyswys
 * 
 * easy-ds-player -- A free and open source project that targets supporting EasyRPG-Player on Nintendo DS.
 * 
 * You may not use this file without specifying that sources from wys-prog, and may refer him.
 * A minimal reference would be Github username (wys-prog), but using his Github page is much more
 * prefered (https://github.com/wys-prog).
 * 
 * This file does not provide you any WARRANTY nor a least a take of RESPONSABILITY, but shall you know what
 * usage you are doing of it ; And if not, you truly are culprit of your deeds!
 * 
 * This file is depending on EasyRPG-Player (https://github.com/EasyRPG/Player), and may not be used in a context
 * that does not accords with Player's usage policies.
 */

#include "input_buttons.h"
#include "keys.h"
#include "game_config.h"

Input::ButtonMappingArray Input::GetDefaultButtonMappings() { 
	return {
		{UP, Keys::UP},
		{DOWN, Keys::DOWN},
		{LEFT, Keys::LEFT},
		{RIGHT, Keys::RIGHT},
		{DECISION, Keys::A},
		{CANCEL, Keys::B},
	};
}

void Input::GetSupportedConfig(Game_ConfigInput&) {}

Input::KeyNamesArray Input::GetInputKeyNames() {
	return {
    {Keys::UP, "Up"},
    {Keys::DOWN, "Down"},
    {Keys::LEFT, "Left"},
    {Keys::RIGHT, "Right"},
    {Keys::A, "A"},
    {Keys::B, "B"},
	};
}

