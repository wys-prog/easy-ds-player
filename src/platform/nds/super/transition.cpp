// Low-memory replacements for transition.cpp (at most ONE extra bitmap).
//
// transition.h: remove screen1, screen2, random_block_transition, current_blocks_print
//   add:    BitmapRef snapshot;  bool ready = false;
//   change: std::vector<uint16_t> random_blocks;
//
// graphics.cpp, Graphics::Draw(): while the transition is active, the scene below
// it must still be drawn, so min_z must stay at its lowest value:
//   if (transition.IsActive()) { /* do NOT set min_z = transition.GetZ() */ }
//
// Keep GetDefaultFrames, the constructor and PrependFlashes unchanged.

#include <algorithm>
#include <vector>
#include <array>
#include <cmath>

#include "player.h"
#include "transition.h"
#include "async_handler.h"
#include "bitmap.h"
#include "game_player.h"
#include "graphics.h"
#include "main_data.h"
#include "scene.h"
#include "scene_map.h"
#include "spriteset_map.h"
#include "baseui.h"
#include "drawable.h"
#include "drawable_mgr.h"
#include "output.h"
#include "rand.h"

int Transition::GetDefaultFrames(Transition::Type type)
{
	switch (type) {
		case TransitionFadeIn:
		case TransitionFadeOut:
			return 35;
		case TransitionCutIn:
		case TransitionCutOut:
			return 1;
		case TransitionNone:
			return 0;
		default:
			return 41;
	}
	return 0;
}

Transition::Transition() : Drawable(Priority_Transition, Drawable::Flags::Global)
{
	DrawableMgr::Register(this);
}

void Transition::PrependFlashes(int r, int g, int b, int p, int duration, int iterations) {
	flash.red = r;
	flash.green = g;
	flash.blue = b;
	flash.current_level = 0.0;
	flash.time_left = 0;

	flash_power = p;
	flash_duration = std::max(1, duration);
	flash_iterations = std::max(1, iterations);
}

void Transition::Init(Type type, Scene *linked_scene, int duration, bool next_erase) {
	assert(!IsActive());

	if (duration < 0) {
		duration = GetDefaultFrames(type);
	}
	transition_type = type;
	scene = linked_scene;
	current_frame = -1;
	flash = {};
	flash_power = 0;
	flash_iterations = 0;
	flash_duration = 0;
	total_frames = 0;
	from_erase = to_erase;
	ready = false;

	SetVisible(false);

	if (type != TransitionNone && from_erase && next_erase) {
		transition_type = TransitionNone;
		return;
	}

	snapshot.reset();

	// The old picture is only needed if neither side is black
	if (type != TransitionNone && !from_erase && !next_erase) {
		snapshot = DisplayUi->CaptureScreen();
	}

	total_frames = duration;
	SetVisible(true);

	if (type == TransitionNone) {
		return;
	}

	to_erase = next_erase;
	SetAttributesTransitions();
}

void Transition::SetAttributesTransitions() {
	int w, h, beg_i, mid_i, end_i, length;

	auto init_random_blocks = [&]() {
		random_blocks.resize(Player::screen_width * Player::screen_height / (size_random_blocks * size_random_blocks));
		for (size_t i = 0; i < random_blocks.size(); i++) {
			random_blocks[i] = i;
		}
	};

	switch (transition_type) {
	case TransitionRandomBlocks:
		init_random_blocks();
		std::shuffle(random_blocks.begin(), random_blocks.end(), Rand::GetRNG());
		break;
	case TransitionRandomBlocksDown:
	case TransitionRandomBlocksUp:
		init_random_blocks();
		if (transition_type == TransitionRandomBlocksUp) { std::reverse(random_blocks.begin(), random_blocks.end()); }

		w = Player::screen_width / 4;
		h = Player::screen_height / 4;
		length = 10;
		for (int i = 0; i < h - 1; i++) {
			end_i = (i < length ? 2 * i + 1 : i <= h - length ? i + length : (i + h) / 2) * w;
			std::shuffle(random_blocks.begin() + i * w, random_blocks.begin() + end_i, Rand::GetRNG());

			beg_i = i * w + (i % 2 == 0 ? 0 : 2);
			mid_i = i * w + (i % 2 == 0 ? 1 : 3) + (i > h * 2 / 3 ? 3 : 0);
			auto first = random_blocks.begin();
			if (transition_type == TransitionRandomBlocksDown) {
				std::partial_sort(first + beg_i, first + mid_i, first + end_i);
			} else {
				std::partial_sort(first + beg_i, first + mid_i, first + end_i, std::greater<>());
			}
		}
		break;
	case TransitionZoomIn:
	case TransitionZoomOut:
		zoom_position = std::vector<int>(2);
		if (scene != nullptr && scene->type == Scene::Map) {
			auto map = static_cast<Scene_Map*>(scene);
			zoom_position[0] = std::max(0, std::min(Main_Data::game_player->GetScreenX() + map->spriteset->GetRenderOx(), (int)Player::screen_width));
			zoom_position[1] = std::max(0, std::min(Main_Data::game_player->GetScreenY() - 8 + map->spriteset->GetRenderOy(), (int)Player::screen_height));
		} else {
			zoom_position[0] = Player::screen_width / 2;
			zoom_position[1] = Player::screen_height / 2;
		}
		break;
	case TransitionMosaicIn:
	case TransitionMosaicOut:
		mosaic_random_offset.resize(total_frames);
		for (int i = 0; i < total_frames; ++i) {
			mosaic_random_offset[i] = Rand::GetRandomNumber(0, i);
		}
		break;
	default:
		break;
	}
}

// Darkens dst in place. level: 0 = black, 32 = unchanged. 15 bit pixels.
static void Darken(Bitmap& dst, int level) {
	auto* base = static_cast<uint8_t*>(dst.pixels());
	for (int y = 0; y < dst.height(); ++y) {
		auto* line = reinterpret_cast<uint16_t*>(base + y * dst.pitch());
		for (int x = 0; x < dst.width(); ++x) {
			int c = line[x];
			int r = ((c & 31) * level) >> 5;
			int g = (((c >> 5) & 31) * level) >> 5;
			int b = (((c >> 10) & 31) * level) >> 5;
			line[x] = (c & 0x8000) | (b << 10) | (g << 5) | r;
		}
	}
}

void Transition::Draw(Bitmap& dst) {
	if (!IsActive())
		return;

	const int w = dst.GetWidth();
	const int h = dst.GetHeight();
	const Color black(0, 0, 0, 255);

	// dst already holds the live scene at this point
	if (!ready || transition_type == TransitionNone) {
		if (from_erase) dst.Fill(black);
		else if (snapshot) dst.Blit(0, 0, *snapshot, snapshot->GetRect(), Opacity::Opaque());
		return;
	}

	// The single scratch bitmap, holding a copy of dst
	auto copy_dst = [&]() {
		if (!snapshot) snapshot = Bitmap::Create(w, h, false);
		snapshot->Blit(0, 0, dst, dst.GetRect(), Opacity::Opaque());
	};

	if (flash_iterations > 0) {
		if (from_erase) { dst.Fill(black); return; }
		// With two visible pictures the snapshot is the old one, don't overwrite it
		if (to_erase) copy_dst();
		auto color = Flash::MakeColor(flash.red, flash.green, flash.blue, flash.current_level);
		dst.BlendBlit(0, 0, *snapshot, snapshot->GetRect(), color, 255);
		return;
	}

	const int tf = total_frames - 1;
	const int cf = current_frame;
	const bool both_visible = !from_erase && !to_erase;

	// Paints a region belonging to the new (true) or old (false) picture.
	// The non-black picture is already in dst, so usually only black is painted.
	auto paint = [&](int x, int y, int rw, int rh, bool is_new) {
		if (rw <= 0 || rh <= 0) return;
		if (both_visible) {
			if (!is_new) dst.Blit(x, y, *snapshot, Rect(x, y, rw, rh), Opacity::Opaque());
		} else if (is_new == to_erase) {
			dst.FillRect(Rect(x, y, rw, rh), black);
		}
	};

	auto crossfade = [&](int num, int den) {
		int a = std::max(0, std::min(num, den));
		den = std::max(1, den);
		if (both_visible) {
			dst.Blit(0, 0, *snapshot, snapshot->GetRect(), 255 - 255 * a / den);
		} else {
			Darken(dst, to_erase ? 32 - 32 * a / den : 32 * a / den);
		}
	};

	// Effects moving pixels: with two visible pictures this needs two bitmaps,
	// so crossfade instead.
	bool moves_pixels = false;
	switch (transition_type) {
	case TransitionScrollUpIn: case TransitionScrollUpOut:
	case TransitionScrollDownIn: case TransitionScrollDownOut:
	case TransitionScrollLeftIn: case TransitionScrollLeftOut:
	case TransitionScrollRightIn: case TransitionScrollRightOut:
	case TransitionVerticalCombine: case TransitionVerticalDivision:
	case TransitionHorizontalCombine: case TransitionHorizontalDivision:
	case TransitionCrossCombine: case TransitionCrossDivision:
	case TransitionZoomIn: case TransitionZoomOut:
	case TransitionMosaicIn: case TransitionMosaicOut:
	case TransitionWaveIn: case TransitionWaveOut:
		moves_pixels = true;
		break;
	default:
		break;
	}
	if (both_visible && moves_pixels) {
		crossfade(cf + 1, tf);
		return;
	}

	switch (transition_type) {
	case TransitionFadeIn:
	case TransitionFadeOut:
		crossfade(cf + 1, total_frames - 2);
		break;
	case TransitionRandomBlocks:
	case TransitionRandomBlocksDown:
	case TransitionRandomBlocksUp: {
		size_t done = std::min<size_t>(random_blocks.size(), random_blocks.size() * (cf + 1) / tf);
		size_t first = to_erase ? 0 : done;
		size_t last = to_erase ? done : random_blocks.size();
		const int cols = w / size_random_blocks;
		for (size_t i = first; i < last; i++) {
			paint(random_blocks[i] % cols * size_random_blocks, random_blocks[i] / cols * size_random_blocks,
				size_random_blocks, size_random_blocks, to_erase);
		}
		break;
	}
	case TransitionBlindOpen:
	case TransitionBlindClose: {
		const int k = (cf + 5) / 5;
		const bool open = transition_type == TransitionBlindOpen;
		for (int y = 0; y < h / 8 * 8; y += 8) {
			paint(0, y, w, open ? 8 - k : k, !open);
			paint(0, y + (open ? 8 - k : k), w, open ? k : 8 - k, open);
		}
		break;
	}
	case TransitionVerticalStripesIn:
	case TransitionVerticalStripesOut:
		for (int y = 0; y < h; y += 3) {
			int b = h - 3 - y;
			bool is_new = (y % 6 == 0 && y / 6 <= cf) || (b % 6 == 0 && b / 6 <= cf);
			paint(0, y, w, 3, is_new);
		}
		break;
	case TransitionHorizontalStripesIn:
	case TransitionHorizontalStripesOut:
		for (int x = 0; x < w; x += 4) {
			int b = w - 4 - x;
			bool is_new = (x % 8 == 0 && x / 8 <= cf) || (b % 8 == 0 && b / 8 <= cf);
			paint(x, 0, 4, h, is_new);
		}
		break;
	case TransitionBorderToCenterIn:
	case TransitionBorderToCenterOut:
	case TransitionCenterToBorderIn:
	case TransitionCenterToBorderOut: {
		const bool inner_new = transition_type == TransitionCenterToBorderIn
			|| transition_type == TransitionCenterToBorderOut;
		int x, y, rw, rh;
		if (inner_new) {
			x = w / 2 - (w / 2) * cf / tf; y = h / 2 - (h / 2) * cf / tf;
			rw = w * cf / tf; rh = h * cf / tf;
		} else {
			x = (w / 2) * cf / tf; y = (h / 2) * cf / tf;
			rw = w - w * cf / tf; rh = h - h * cf / tf;
		}
		paint(x, y, rw, rh, inner_new);
		paint(0, 0, w, y, !inner_new);
		paint(0, y + rh, w, h - y - rh, !inner_new);
		paint(0, y, x, rh, !inner_new);
		paint(x + rw, y, w - x - rw, rh, !inner_new);
		break;
	}
	case TransitionScrollUpIn: case TransitionScrollUpOut:
	case TransitionScrollDownIn: case TransitionScrollDownOut:
	case TransitionScrollLeftIn: case TransitionScrollLeftOut:
	case TransitionScrollRightIn: case TransitionScrollRightOut: {
		int dx = 0, dy = 0;
		if (transition_type == TransitionScrollUpIn || transition_type == TransitionScrollUpOut) dy = -1;
		else if (transition_type == TransitionScrollDownIn || transition_type == TransitionScrollDownOut) dy = 1;
		else if (transition_type == TransitionScrollLeftIn || transition_type == TransitionScrollLeftOut) dx = -1;
		else dx = 1;

		int x = dx * (w * cf / tf);
		int y = dy * (h * cf / tf);
		if (!to_erase) { x -= dx * w; y -= dy * h; }

		copy_dst();
		dst.Fill(black);
		dst.Blit(x, y, *snapshot, snapshot->GetRect(), 255);
		break;
	}
	case TransitionVerticalCombine: case TransitionVerticalDivision:
	case TransitionHorizontalCombine: case TransitionHorizontalDivision:
	case TransitionCrossCombine: case TransitionCrossDivision: {
		const auto t = transition_type;
		const bool combine = t == TransitionVerticalCombine || t == TransitionHorizontalCombine || t == TransitionCrossCombine;
		const bool split_x = t != TransitionVerticalCombine && t != TransitionVerticalDivision;
		const bool split_y = t != TransitionHorizontalCombine && t != TransitionHorizontalDivision;
		const int k = combine ? tf - cf : cf;
		const int dx = split_x ? (w / 2) * k / tf : 0;
		const int dy = split_y ? (h / 2) * k / tf : 0;
		const int pw = split_x ? w / 2 : w;
		const int ph = split_y ? h / 2 : h;

		if (combine != to_erase) {
			// The pieces of the picture move
			copy_dst();
			dst.Fill(black);
			for (int y = 0; y < h; y += ph) {
				for (int x = 0; x < w; x += pw) {
					int ox = split_x ? (x == 0 ? -dx : dx) : 0;
					int oy = split_y ? (y == 0 ? -dy : dy) : 0;
					dst.Blit(x + ox, y + oy, *snapshot, Rect(x, y, pw, ph), 255);
				}
			}
		} else {
			// The pieces are black, the picture stays still
			const int bw = split_x ? w / 2 - dx : w;
			const int bh = split_y ? h / 2 - dy : h;
			for (int y = 0; y < (split_y ? 2 : 1); y++) {
				for (int x = 0; x < (split_x ? 2 : 1); x++) {
					dst.FillRect(Rect(x * (w - bw), y * (h - bh), bw, bh), black);
				}
			}
		}
		break;
	}
	case TransitionZoomIn:
	case TransitionZoomOut: {
		const bool out = transition_type == TransitionZoomOut;
		// Zoomed picture is the black one
		if (out == to_erase) { dst.Fill(black); break; }

		int z_cf = std::min(out ? tf - cf : cf, total_frames - 2);
		int length[2] = { w, h };
		int pos[2], size[2];

		for (int i = 0; i < 2; i++) {
			int z_min = length[i] / 4;
			int z_max = length[i] * 3 / 4;
			pos[i] = std::max(z_min, std::min((int)zoom_position[i], z_max)) * z_cf / tf;
			size[i] = length[i] * (tf - z_cf) / tf;

			int z_frame = (zoom_position[i] < z_min) ? (tf * zoom_position[i] / z_min - tf) :
				(zoom_position[i] > z_max) ? (tf * (zoom_position[i] - z_max) / (length[i] - z_max)) : 0;

			if (z_frame != 0 && z_cf > 0) {
				int fixed_pos = pos[i] * std::abs(z_frame) / z_cf;
				int fixed_size = length[i] * (tf - std::abs(z_frame)) / tf;
				pos[i] += z_cf < std::abs(z_frame) ? (z_frame > 0 ? 1 : 0) * (length[i] - size[i]) - pos[i] :
					(z_frame > 0 ? length[i] - fixed_pos - fixed_size : -fixed_pos);
			}
		}

		copy_dst();
		dst.StretchBlit(Rect(0, 0, w, h), *snapshot, Rect(pos[0], pos[1], size[0], size[1]), 255);
		break;
	}
	case TransitionMosaicIn:
	case TransitionMosaicOut: {
		const bool in = transition_type == TransitionMosaicIn;
		if (in == to_erase) { dst.Fill(black); break; }

		const int m_size = in ? total_frames - cf : cf + 1;
		const int rand = mosaic_random_offset[m_size - 1];
		const int off = m_size / 2;

		copy_dst();
		auto* src_pixels = static_cast<uint8_t*>(snapshot->pixels());
		auto* dst_pixels = static_cast<uint8_t*>(dst.pixels());

		for (int row = rand; row < h + rand; ++row) {
			int src_row = std::clamp(((row + off) / m_size) * m_size - off, 0, h - 1);
			auto* src_line = reinterpret_cast<uint16_t*>(src_pixels + src_row * snapshot->pitch());
			auto* dst_line = reinterpret_cast<uint16_t*>(dst_pixels + (row - rand) * dst.pitch());

			for (int col = rand; col < w + rand; ++col) {
				int src_col = std::clamp(((col + off) / m_size) * m_size - off, 0, w - 1);
				dst_line[col - rand] = src_line[src_col];
			}
		}
		break;
	}
	case TransitionWaveIn:
	case TransitionWaveOut: {
		const bool in = transition_type == TransitionWaveIn;
		if (in == to_erase) { dst.Fill(black); break; }

		const int p = in ? total_frames - cf : cf + 1;
		const double phase = p * 5 * M_PI / tf + M_PI;
		copy_dst();
		dst.Fill(black);
		dst.WaverBlit(0, 0, 1, 1, *snapshot, snapshot->GetRect(), p, phase, Opacity::Opaque());
		break;
	}
	case TransitionCutIn:
		paint(0, 0, w, h, true);
		break;
	case TransitionCutOut:
		paint(0, 0, w, h, false);
		break;
	case TransitionNone:
		break;
	}
}

void Transition::Update() {
	if (!IsActive()) {
		return;
	}

	if (transition_type != TransitionNone && !ready) {
		// Wait for all graphics to load before starting
		if (from_erase && AsyncHandler::IsGraphicFilePending()) {
			return;
		}
		if (scene) {
			scene->UpdateGraphics();
		}
		ready = true;
	}

	if (flash_iterations > 0) {
		if (flash.time_left > 0) {
			Flash::Update(flash.current_level, flash.time_left);
			if (flash.time_left > 0) {
				return;
			}
			--flash_iterations;
		}
		if (flash_iterations > 0) {
			flash.current_level = flash_power;
			flash.time_left = flash_duration;
			return;
		}
	}

	current_frame++;

	if (!IsActive()) {
		// Give the memory back as soon as the transition ends
		snapshot.reset();
		std::vector<uint16_t>().swap(random_blocks);
	}
}