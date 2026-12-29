/*
 * This file is part of EasyRPG Player.
 *
 * EasyRPG Player is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Player is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Player. If not, see <http://www.gnu.org/licenses/>.
 */

#include <string>
#include <algorithm>

#include "window_keyboard.h"
#include "game_system.h"
#include "input.h"
#include "bitmap.h"
#include "font.h"

const char* const Window_Keyboard::DONE = "<Done>";
const char* const Window_Keyboard::SPACE = "SPACE";
const char* const Window_Keyboard::NEXT_PAGE = "<Page>";
const char* const Window_Keyboard::DONE_JP = "<決定>";
const char* const Window_Keyboard::DONE_RU = "<OK>";
const char* const Window_Keyboard::DONE_KO = "<결정>";
const char* const Window_Keyboard::DONE_ZH_CN = "<确定>";
const char* const Window_Keyboard::DONE_ZH_TW = "<確定>";

namespace {

	constexpr char32_t KEY_SPACE = '\uF0000';
	constexpr char32_t KEY_NEXT_PAGE = '\uF0001';
	constexpr char32_t KEY_DONE = '\uF0002';

	constexpr char32_t SymbolKey(char32_t c) {
    return U'\uE000' + (c >= U'a' ? c - U'a' + 26 : c - U'A');
	}

	std::string EncodeUTF8(char32_t c) {
		std::string result;

			if (c <= 0x7F) {
				result += static_cast<char>(c);
			} else if (c <= 0x7FF) {
				result += static_cast<char>(0xC0 | (c >> 6));
				result += static_cast<char>(0x80 | (c & 0x3F));
			} else if (c <= 0xFFFF) {
				result += static_cast<char>(0xE0 | (c >> 12));
				result += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
				result += static_cast<char>(0x80 | (c & 0x3F));
			} else if (c <= 0x10FFFF) {
				result += static_cast<char>(0xF0 | (c >> 18));
				result += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
				result += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
				result += static_cast<char>(0x80 | (c & 0x3F));
			}

		return result;
	}

}

/*
 * Hiragana <-> Katakana; Hangul 1 <-> Hangul 2; Simp. Chinese 1 <-> Simp. Chinese 2;
 * Trad. Chinese 1 <-> Trad. Chinese 2; Rus.Cyrillic <-> Rus.Latin; letter <-> symbol
 */

Keyboard_Layout Window_Keyboard::layouts[Window_Keyboard::MODE_END] = {
#ifndef __NDS__
    {
        "<かな>",
        {
            { U'あ', U'い', U'う', U'え', U'お', U'が', U'ぎ', U'ぐ', U'げ', U'ご' },
            { U'か', U'き', U'く', U'け', U'こ', U'ざ', U'じ', U'ず', U'ぜ', U'ぞ' },
            { U'さ', U'し', U'す', U'せ', U'そ', U'だ', U'ぢ', U'づ', U'で', U'ど' },
            { U'た', U'ち', U'つ', U'て', U'と', U'ば', U'び', U'ぶ', U'べ', U'ぼ' },
            { U'な', U'に', U'ぬ', U'ね', U'の', U'ぱ', U'ぴ', U'ぷ', U'ぺ', U'ぽ' },
            { U'は', U'ひ', U'ふ', U'へ', U'ほ', U'ぁ', U'ぃ', U'ぅ', U'ぇ', U'ぉ' },
            { U'ま', U'み', U'む', U'め', U'も', U'っ', U'ゃ', U'ゅ', U'ょ', U'ゎ' },
            { U'や', U'ゆ', U'よ', U'わ', U'ん', U'ー', U'～', U'・', U'＝', U'☆' },
            { U'ら', U'り', U'る', U'れ', U'ろ', U'ヴ', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<カナ>",
        {
            { U'ア', U'イ', U'ウ', U'エ', U'オ', U'ガ', U'ギ', U'グ', U'ゲ', U'ゴ' },
            { U'カ', U'キ', U'ク', U'ケ', U'コ', U'ザ', U'ジ', U'ズ', U'ゼ', U'ゾ' },
            { U'サ', U'シ', U'ス', U'セ', U'ソ', U'ダ', U'ヂ', U'ヅ', U'デ', U'ド' },
            { U'タ', U'チ', U'ツ', U'テ', U'ト', U'バ', U'ビ', U'ブ', U'ベ', U'ボ' },
            { U'ナ', U'ニ', U'ヌ', U'ネ', U'ノ', U'パ', U'ピ', U'プ', U'ペ', U'ポ' },
            { U'ハ', U'ヒ', U'フ', U'ヘ', U'ホ', U'ァ', U'ィ', U'ゥ', U'ェ', U'ォ' },
            { U'マ', U'ミ', U'ム', U'メ', U'モ', U'ッ', U'ャ', U'ュ', U'ョ', U'ヮ' },
            { U'ヤ', U'ユ', U'ヨ', U'ワ', U'ン', U'ー', U'～', U'・', U'＝', U'☆' },
            { U'ラ', U'リ', U'ル', U'レ', U'ロ', U'ヴ', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<앞P>",
        {
            { U'가', U'갸', U'거', U'겨', U'고', U'교', U'구', U'계', U'그', U'기' },
            { U'나', U'냐', U'너', U'녀', U'노', U'뇨', U'누', U'뉴', U'느', U'녹' },
            { U'다', U'댜', U'더', U'뎌', U'도', U'됴', U'두', U'듀', U'드', U'디' },
            { U'라', U'랴', U'러', U'려', U'로', U'료', U'루', U'류', U'르', U'리' },
            { U'마', U'먀', U'머', U'며', U'모', U'묘', U'무', U'물', U'므', U'미' },
            { U'바', U'뱌', U'버', U'벼', U'보', U'뵤', U'부', U'뷰', U'비', U'밤' },
            { U'사', U'색', U'서', U'세', U'소', U'쇼', U'수', U'슈', U'신', U'심' },
            { U'아', U'야', U'어', U'여', U'오', U'요', U'우', U'유', U'으', U'이' },
            { U'〜', U'·', U'.', U'☆', KEY_SPACE, U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<뒤P>",
        {
            { U'자', U'쟈', U'저', U'져', U'조', U'죠', U'주', U'쥬', U'즈', U'지' },
            { U'차', U'챠', U'처', U'쳐', U'초', U'쵸', U'추', U'츄', U'츠', U'치' },
            { U'카', U'캬', U'커', U'켜', U'코', U'쿄', U'쿠', U'큐', U'크', U'키' },
            { U'타', U'탸', U'터', U'텨', U'토', U'툐', U'투', U'튜', U'트', U'티' },
            { U'파', U'퍄', U'퍼', U'펴', U'포', U'표', U'푸', U'퓨', U'프', U'피' },
            { U'하', U'햐', U'허', U'혀', U'호', U'효', U'후', U'휴', U'흐', U'해' },
            { U'1', U'2', U'3', U'4', U'5', U'6', U'7', U'8', U'9', U'0' },
            { U'진', U'녘', U'의', U'민', U'예', U'건', U'현', U'운', U'걔', U'임' },
            { U'영', U'은', U'성', U'준', KEY_SPACE, U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<翻页>",
        {
            { U'阿', U'艾', U'安', U'奥', U'巴', U'拜', U'班', U'邦', U'贝', U'本' },
            { U'比', U'宾', U'波', U'伯', U'布', U'查', U'达', U'丹', U'当', U'道' },
            { U'德', U'登', U'迪', U'蒂', U'丁', U'度', U'杜', U'顿', U'多', U'厄' },
            { U'尔', U'恩', U'法', U'凡', U'菲', U'费', U'芬', U'佛', U'弗', U'夫' },
            { U'盖', U'格', U'戈', U'冈', U'古', U'哈', U'海', U'汉', U'豪', U'赫' },
            { U'华', U'霍', U'基', U'吉', U'加', U'杰', U'捷', U'金', U'卡', U'凯' },
            { U'科', U'克', U'肯', U'拉', U'莱', U'兰', U'朗', U'劳', U'勒', U'雷' },
            { U'里', U'利', U'立', U'丽', U'莉', U'林', U'琳', U'留', U'隆', U'鲁' },
            { U'路', U'伦', U'罗', U'洛', U'律', U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<前页>",
        {
            { U'玛', U'迈', U'曼', U'梅', U'美', U'门', U'米', U'密', U'明', U'缪' },
            { U'摩', U'莫', U'姆', U'穆', U'那', U'娜', U'纳', U'奈', U'南', U'尼' },
            { U'宁', U'纽', U'奴', U'诺', U'欧', U'帕', U'派', U'佩', U'皮', U'普' },
            { U'奇', U'琪', U'琼', U'丘', U'萨', U'撒', U'赛', U'桑', U'瑟', U'森' },
            { U'沙', U'山', U'珊', U'史', U'世', U'斯', U'丝', U'司', U'苏', U'所' },
            { U'索', U'塔', U'泰', U'坦', U'汤', U'特', U'提', U'汀', U'统', U'瓦' },
            { U'威', U'维', U'韦', U'卫', U'温', U'沃', U'乌', U'西', U'希', U'夏' },
            { U'辛', U'修', U'休', U'雅', U'亚', U'林', U'琳', U'留', U'隆', U'鲁' },
            { U'伊', U'英', U'尤', U'则', U'扎', U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<翻頁>",
        {
            { U'泉', U'聲', U'咽', U'危', U'石', U'日', U'色', U'冷', U'青', U'松' },
            { U'薄', U'暮', U'空', U'潭', U'曲', U'安', U'禪', U'制', U'毒', U'龍' },
            { U'海', U'內', U'存', U'知', U'己', U'天', U'涯', U'若', U'比', U'鄰' },
            { U'滿', U'階', U'芳', U'草', U'綠', U'一', U'片', U'杏', U'花', U'香' },
            { U'恨', U'無', U'千', U'日', U'酒', U'空', U'斷', U'九', U'迴', U'腸' },
            { U'當', U'路', U'誰', U'相', U'假', U'知', U'音', U'世', U'所', U'稀' },
            { U'只', U'應', U'守', U'寂', U'寞', U'還', U'掩', U'故', U'園', U'扉' },
            { U'坐', U'觀', U'垂', U'釣', U'者', U'－', U'～', U'’', U'＝', U'☆' },
            { U'徒', U'有', U'羨', U'魚', U'情', U'的', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<前頁>",
        {
            { U'幾', U'行', U'歸', U'塞', U'盡', U'念', U'爾', U'獨', U'何', U'之' },
            { U'暮', U'雨', U'相', U'呼', U'失', U'寒', U'塘', U'欲', U'下', U'遲' },
            { U'霞', U'光', U'連', U'碧', U'彩', U'湖', U'岸', U'水', U'連', U'灘' },
            { U'天', U'地', U'丹', U'青', U'繪', U'人', U'間', U'錦', U'秀', U'看' },
            { U'返', U'景', U'入', U'深', U'林', U'復', U'照', U'青', U'苔', U'上' },
            { U'中', U'歲', U'頗', U'好', U'道', U'晚', U'家', U'南', U'山', U'睡' },
            { U'興', U'來', U'每', U'獨', U'往', U'勝', U'事', U'空', U'自', U'知' },
            { U'遙', U'夜', U'泛', U'清', U'瑟', U'－', U'～', U'’', U'＝', U'☆' },
            { U'西', U'風', U'生', U'翠', U'蘿', U'的', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<Абвг>",
        {
            { U'А', U'Б', U'В', U'Г', U'Д', U'а', U'б', U'в', U'г', U'д' },
            { U'Е', U'Ё', U'Ж', U'З', U'И', U'е', U'ё', U'ж', U'з', U'и' },
            { U'Й', U'К', U'Л', U'М', U'Н', U'й', U'к', U'л', U'м', U'н' },
            { U'О', U'П', U'Р', U'С', U'Т', U'о', U'п', U'р', U'с', U'т' },
            { U'У', U'Ф', U'Х', U'Ц', U'Ч', U'у', U'ф', U'х', U'ц', U'ч' },
            { U'Ш', U'Щ', U'Ъ', U'Ы', U'Ь', U'ш', U'щ', U'ъ', U'ы', U'ь' },
            { U'Э', U'Ю', U'Я', U'\0', U'\0', U'э', U'ю', U'я', U'\0', U'\0' },
            { U'Ґ', U'Є', U'І', U'Ї', U'Ў', U'ґ', U'є', U'і', U'ї', U'ў' },
            { U'ʼ', U'\0', U'\0', U'\0', U'\0', U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
#endif
    {
        "<Abcd>",
        {
            { U'A', U'B', U'C', U'D', U'E', U'a', U'b', U'c', U'd', U'e' },
            { U'F', U'G', U'H', U'I', U'J', U'f', U'g', U'h', U'i', U'j' },
            { U'K', U'L', U'M', U'N', U'O', U'k', U'l', U'm', U'n', U'o' },
            { U'P', U'Q', U'R', U'S', U'T', U'p', U'q', U'r', U's', U't' },
            { U'U', U'V', U'W', U'X', U'Y', U'u', U'v', U'w', U'x', U'y' },
            { U'Z', U'\0', U'\0', U'\0', U'\0', U'z' },
            { U'0', U'1', U'2', U'3', U'4', U'5', U'6', U'7', U'8', U'9' },
            { KEY_SPACE },
            { U'\0', U'\0', U'\0', U'\0', U'\0', U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    },
    {
        "<$A$B>",
        {
            {
                SymbolKey(U'A'), SymbolKey(U'B'), SymbolKey(U'C'),
                SymbolKey(U'D'), SymbolKey(U'E'),
                SymbolKey(U'a'), SymbolKey(U'b'), SymbolKey(U'c'),
                SymbolKey(U'd'), SymbolKey(U'e')
            },
            {
                SymbolKey(U'F'), SymbolKey(U'G'), SymbolKey(U'H'),
                SymbolKey(U'I'), SymbolKey(U'J'),
                SymbolKey(U'f'), SymbolKey(U'g'), SymbolKey(U'h'),
                SymbolKey(U'i'), SymbolKey(U'j')
            },
            {
                SymbolKey(U'K'), SymbolKey(U'L'), SymbolKey(U'M'),
                SymbolKey(U'N'), SymbolKey(U'O'),
                SymbolKey(U'k'), SymbolKey(U'l'), SymbolKey(U'm'),
                SymbolKey(U'n'), SymbolKey(U'o')
            },
            {
                SymbolKey(U'P'), SymbolKey(U'Q'), SymbolKey(U'R'),
                SymbolKey(U'S'), SymbolKey(U'T'),
                SymbolKey(U'p'), SymbolKey(U'q'), SymbolKey(U'r'),
                SymbolKey(U's'), SymbolKey(U't')
            },
            {
                SymbolKey(U'U'), SymbolKey(U'V'), SymbolKey(U'W'),
                SymbolKey(U'X'), SymbolKey(U'Y'),
                SymbolKey(U'u'), SymbolKey(U'v'), SymbolKey(U'w'),
                SymbolKey(U'x'), SymbolKey(U'y')
            },
            {
                SymbolKey(U'Z'), U'\0', U'\0', U'\0', U'\0',
                SymbolKey(U'z')
            },
            {},
            {},
            { U'\0', U'\0', U'\0', U'\0', U'\0', U'\0', KEY_NEXT_PAGE, U'\0', KEY_DONE }
        }
    }
};

Window_Keyboard::Window_Keyboard(int ix, int iy, int iwidth, int iheight, const char* ndone_text)
		: Window_Base(ix, iy, iwidth, iheight)
		, done_text(ndone_text)
		, play_cursor(false)
{
	row = 0;
	col = 0;

	SetContents(Bitmap::Create(width - 16, height - 16));

	row_spacing = 16;
	col_spacing = (contents->GetWidth() - 2 * border_x) / col_max;

	mode = Letter;
	next_mode = Symbol;

	Refresh();
	UpdateCursorRect();
}

void Window_Keyboard::SetMode(Window_Keyboard::Mode nmode, Window_Keyboard::Mode nnext_mode) {
	mode = nmode;
	next_mode = nnext_mode;
	Refresh();
	UpdateCursorRect();
}

std::string Window_Keyboard::GetKey(int row, int col) const {
  const char32_t key = layouts[mode].items[row][col];

  if (key == KEY_NEXT_PAGE) {
    return layouts[next_mode].key_text;
  } else if (key == KEY_DONE) {
    return done_text;
  } else if (key == KEY_SPACE) {
    return SPACE;
  }

  return EncodeUTF8(key);
}

std::string Window_Keyboard::GetSelected() const {
  return EncodeUTF8(layouts[mode].items[row][col]);
}

Rect Window_Keyboard::GetItemRect(int row, int col) const {
	return Rect(col * col_spacing + border_x,
				row * row_spacing + border_y,
				Text::GetSize(*Font::Default(), GetKey(row, col)).width + 8,
				row_spacing);
}

void Window_Keyboard::UpdateCursorRect() {
	Rect r = GetItemRect(row, col);
	r.y -= 2;
	SetCursorRect(r);
}

void Window_Keyboard::Refresh() {
	contents->Clear();

	for (int j = 0; j < row_max; j++) {
		for (int i = 0; i < col_max; i++) {
			Rect r = GetItemRect(j, i);
			contents->TextDraw(r.x + 4, r.y, Font::ColorDefault, GetKey(j, i));
		}
	}
}

void Window_Keyboard::Update() {
	Window_Base::Update();

	// move left on wide fields
	int skip_dir = -1;

	if (active) {
		if (Input::IsRepeated(Input::DOWN)) {
			play_cursor = true;
			row = (row + 1) % row_max;
		}
		if (Input::IsRepeated(Input::UP)) {
			play_cursor = true;
			row = (row + row_max - 1) % row_max;
		}
		if (Input::IsRepeated(Input::RIGHT)) {
			play_cursor = true;
			col = (col + 1) % col_max;
			skip_dir = 1;
		}
		if (Input::IsRepeated(Input::LEFT)) {
			play_cursor = true;
			col = (col + col_max - 1) % col_max;
		}
	}

	// Special handling for wide fields
	if (col > 0) {
		// page switch and done are always in the bottom right corner
		if ((row == row_max - 1 && (col == col_max - 3 || col == col_max - 1))
			|| GetKey(row, col - 1) == SPACE)
			col = std::min(col + skip_dir, col_max - 1);
	}

	// Skip empty cells
	if (GetSelected().empty()) {
		Update();
		return;
	}

	if (play_cursor) {
		Main_Data::game_system->SePlay(Main_Data::game_system->GetSystemSE(Main_Data::game_system->SFX_Cursor));
		play_cursor = false;
	}
	UpdateCursorRect();
}
