// PC simulator for the BubbleShooter sketch.
//
// Compiles the real sketch (BubbleShooter.ino + its .cpp files) against fake Arduino / M5Unified
// headers, plays the game with a small auto-player that tilts the "device" and presses the buttons,
// and records the screen inside a drawn M5StickC Plus body:
//   demo.gif      the animation shown at the top of the README
//   gameover.png  the game over screen
//
// Usage: bubble_sim <output folder>

#include "Arduino.h"
#include "M5Unified.h"
#include "../../BubbleShooter/BubbleShooter.ino"

#include "GifWriter.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>

// ---------------------------------------------------------------- device frame

static constexpr int SCREEN_W = SimDisplay::PANEL_W, SCREEN_H = SimDisplay::PANEL_H;
static constexpr int PAD_X = 14, PAD_TOP = 20, PAD_BOTTOM = 62, BEZEL = 5;
static constexpr int IMG_W = SCREEN_W + 2 * PAD_X, IMG_H = SCREEN_H + PAD_TOP + PAD_BOTTOM;
static constexpr int SCALE = 2;

static constexpr uint32_t TRANSPARENT_KEY = 0x01000000;   // not a real RGB888 colour
static constexpr uint32_t BODY = 0xFF6A13, BODY_EDGE = 0xC4500C, BEZEL_COLOR = 0x0A0A0C, BUTTON = 0x2A2A30;

static bool InRoundRect(int x, int y, int x0, int y0, int w, int h, int r)
{
	if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return false;
	int cx = x < x0 + r ? x0 + r : (x >= x0 + w - r ? x0 + w - r - 1 : x);
	int cy = y < y0 + r ? y0 + r : (y >= y0 + h - r ? y0 + h - r - 1 : y);
	return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}

static uint32_t Rgb888(uint16_t c)
{
	uint32_t r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
	return (r << 16) | (g << 8) | b;
}

// Screen contents drawn inside a stick-shaped body (no logos, just the shape)
static std::vector<uint32_t> ComposeFrame()
{
	std::vector<uint32_t> img(IMG_W * IMG_H, TRANSPARENT_KEY);
	const int buttonW = 46, buttonH = 18;
	const int buttonX = (IMG_W - buttonW) / 2, buttonY = PAD_TOP + SCREEN_H + BEZEL + 18;
	for (int y = 0; y < IMG_H; y++)
		for (int x = 0; x < IMG_W; x++)
		{
			uint32_t c = TRANSPARENT_KEY;
			if (InRoundRect(x, y, 0, 0, IMG_W, IMG_H, 18)) c = BODY_EDGE;
			if (InRoundRect(x, y, 2, 2, IMG_W - 4, IMG_H - 4, 16)) c = BODY;
			if (InRoundRect(x, y, PAD_X - BEZEL, PAD_TOP - BEZEL, SCREEN_W + 2 * BEZEL, SCREEN_H + 2 * BEZEL, 4)) c = BEZEL_COLOR;
			if (InRoundRect(x, y, buttonX, buttonY, buttonW, buttonH, 6)) c = BUTTON;
			img[y * IMG_W + x] = c;
		}
	for (int y = 0; y < SCREEN_H; y++)
		for (int x = 0; x < SCREEN_W; x++)
			img[(y + PAD_TOP) * IMG_W + x + PAD_X] = Rgb888(M5.Display.readPixel(x, y));
	return img;
}

// ---------------------------------------------------------------- PNG (stored deflate, no zlib needed)

static uint32_t Crc32(const uint8_t* data, size_t len, uint32_t crc = 0)
{
	crc = ~crc;
	for (size_t i = 0; i < len; i++)
	{
		crc ^= data[i];
		for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

static void WritePng(const std::string& path, const std::vector<uint32_t>& img)
{
	const int w = IMG_W * SCALE, h = IMG_H * SCALE;
	std::vector<uint8_t> raw;
	for (int y = 0; y < h; y++)
	{
		raw.push_back(0);   // filter: none
		for (int x = 0; x < w; x++)
		{
			uint32_t c = img[(y / SCALE) * IMG_W + x / SCALE];
			bool clear = c == TRANSPARENT_KEY;
			raw.push_back(clear ? 0 : (c >> 16) & 255);
			raw.push_back(clear ? 0 : (c >> 8) & 255);
			raw.push_back(clear ? 0 : c & 255);
			raw.push_back(clear ? 0 : 255);
		}
	}

	std::vector<uint8_t> z = { 0x78, 0x01 };
	for (size_t pos = 0; pos < raw.size(); pos += 65535)
	{
		size_t n = std::min<size_t>(65535, raw.size() - pos);
		z.push_back(pos + n == raw.size() ? 1 : 0);
		z.push_back(uint8_t(n & 255)); z.push_back(uint8_t(n >> 8));
		z.push_back(uint8_t(~n & 255)); z.push_back(uint8_t((~n >> 8) & 255));
		z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
	}
	uint32_t a = 1, b = 0;
	for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
	uint32_t adler = (b << 16) | a;
	for (int i = 3; i >= 0; i--) z.push_back((adler >> (i * 8)) & 255);

	FILE* f = fopen(path.c_str(), "wb");
	if (!f) { printf("Cannot write %s\n", path.c_str()); return; }
	auto be32 = [&](uint32_t v) { uint8_t t[4] = { uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) }; fwrite(t, 1, 4, f); };
	auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
		be32((uint32_t)data.size());
		std::vector<uint8_t> td(type, type + 4);
		td.insert(td.end(), data.begin(), data.end());
		fwrite(td.data(), 1, td.size(), f);
		be32(Crc32(td.data(), td.size()));
	};
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	std::vector<uint8_t> ihdr = { uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w),
		uint8_t(h >> 24), uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 6, 0, 0, 0 };
	chunk("IHDR", ihdr);
	chunk("IDAT", z);
	chunk("IEND", {});
	fclose(f);
	printf("Wrote %s\n", path.c_str());
}

// ---------------------------------------------------------------- GIF

static void WriteGif(const std::string& path, const std::vector<std::vector<uint32_t>>& frames, int delayCs)
{
	std::map<uint32_t, int> index = { { TRANSPARENT_KEY, 0 } };
	std::vector<uint32_t> palette = { 0 };
	for (auto& f : frames)
		for (uint32_t c : f)
			if (index.emplace(c, (int)palette.size()).second) palette.push_back(c);
	if (palette.size() > 256) { printf("Too many colours for a GIF: %zu\n", palette.size()); return; }

	GifWriter gif;
	if (!gif.Open(path.c_str(), IMG_W, IMG_H, SCALE, palette)) { printf("Cannot write %s\n", path.c_str()); return; }
	gif.SetTransparent(0);
	std::vector<uint8_t> idx(IMG_W * IMG_H);
	for (auto& f : frames)
	{
		for (size_t i = 0; i < f.size(); i++) idx[i] = (uint8_t)index[f[i]];
		gif.AddFrame(idx, delayCs);
	}
	gif.Close();
	printf("Wrote %s (%zu frames, %zu colours)\n", path.c_str(), frames.size(), palette.size());
}

// ---------------------------------------------------------------- auto-player

static constexpr uint32_t FRAME_MS = 33;

// Tilts the simulated IMU so the sketch's tilt formula gives `aimRad`
static void TiltTo(float aimRad)
{
	const float roll = aimRad / (Settings::AIM_GAIN * Settings::TILT_SIGN);
	M5.Imu.ax = sinf(roll);
	M5.Imu.ay = 0;
	M5.Imu.az = cosf(roll);
}

static int HighestRow(const BubbleGame& g)
{
	for (int r = g.Rows(); r >= 0; r--)
		for (int c = 0; c < g.ColsInRow(r); c++)
			if (g.Cell(r, c) != BubbleGame::EMPTY) return r;
	return 0;
}

// Same-colour bubbles touching the bubble that was just added (found by diffing the boards)
static int SameColorContacts(const BubbleGame& before, const BubbleGame& after, uint8_t color)
{
	for (int r = 0; r <= after.Rows(); r++)
		for (int c = 0; c < after.ColsInRow(r); c++)
		{
			if (before.Cell(r, c) != BubbleGame::EMPTY || after.Cell(r, c) != color) continue;
			int n = 0;
			const float d = after.Radius() * 2 * 1.1f;
			for (int r2 = r - 1; r2 <= r + 1; r2++)
			{
				if (r2 < 0 || r2 > after.Rows()) continue;
				for (int c2 = 0; c2 < after.ColsInRow(r2); c2++)
				{
					if ((r2 == r && c2 == c) || after.Cell(r2, c2) != color) continue;
					float dx = after.CellX(r2, c2) - after.CellX(r, c), dy = after.CellY(r2) - after.CellY(r);
					if (dx * dx + dy * dy < d * d) n++;
				}
			}
			return n;
		}
	return 0;
}

struct Move { bool swap; float aim; };

// Tries every angle (with and without swapping) on a copy of the game and keeps the best one.
// `skill` 0 plays badly on purpose (to reach the game over screen).
static Move Think(float skill, std::mt19937& rng)
{
	const auto savedRng = g_simRng;   // the copies use random() too: keep the real game deterministic
	Move best = { false, 0 };
	float bestValue = -1e9f;
	std::uniform_real_distribution<float> jitter(0, 1);

	for (int swap = 0; swap < 2; swap++)
		for (float deg = -70; deg <= 70; deg += 2.5f)
		{
			BubbleGame sim = game;
			if (swap) sim.Swap();
			const uint8_t color = sim.Loaded();
			sim.SetAim(deg * (float)M_PI / 180);
			sim.Fire();
			for (int i = 0; i < 600 && sim.State() == GameState::Flying; i++) sim.Update(1 / 60.0f);

			float value = (sim.Score() - game.Score()) * 10.0f
				+ SameColorContacts(game, sim, color) * 15.0f
				- HighestRow(sim) * 2.0f
				- (swap ? 3.0f : 0.0f)
				+ jitter(rng) * 6.0f;
			if (sim.State() == GameState::GameOver) value -= 10000;
			value *= skill;
			value += (1 - skill) * jitter(rng) * 100;

			if (value > bestValue) { bestValue = value; best = { swap != 0, deg * (float)M_PI / 180 }; }
		}

	g_simRng = savedRng;
	return best;
}

// Runs one frame of the sketch with the given button presses
static void Frame(bool pressA = false, bool pressB = false)
{
	M5.BtnA.pending = pressA;
	M5.BtnB.pending = pressB;
	SimAdvance(FRAME_MS);
	loop();
}

// Plays one full move: optional swap, tilt until the aim settles, shoot, wait for the shot to land
template <typename OnFrame>
static void PlayMove(float skill, std::mt19937& rng, OnFrame onFrame)
{
	Move m = Think(skill, rng);
	if (m.swap)
	{
		for (int i = 0; i < 4; i++) { Frame(); onFrame(); }
		Frame(false, true); onFrame();
	}
	TiltTo(m.aim);
	for (int i = 0; i < 90 && fabsf(game.Aim() - m.aim) > 0.01f; i++) { Frame(); onFrame(); }
	for (int i = 0; i < 6; i++) { Frame(); onFrame(); }
	Frame(true); onFrame();
	for (int i = 0; i < 200 && game.State() == GameState::Flying; i++) { Frame(); onFrame(); }
}

int main(int argc, char** argv)
{
	std::string out = argc > 1 ? argv[1] : ".";
	if (!out.empty() && out.back() != '/' && out.back() != '\\') out += '/';

	setup();
	std::mt19937 rng(7);

	// Demo: about 14 seconds of good play
	std::vector<std::vector<uint32_t>> frames;
	auto record = [&] { frames.push_back(ComposeFrame()); };
	for (int i = 0; i < 15; i++) { Frame(); record(); }
	while (frames.size() < 420 && game.State() != GameState::GameOver) PlayMove(1.0f, rng, record);
	for (int i = 0; i < 15; i++) { Frame(); record(); }
	WriteGif(out + "demo.gif", frames, FRAME_MS / 10);

	// Game over screen: keep playing badly until the board reaches the dead line
	auto none = [] {};
	for (int moves = 0; moves < 400 && game.State() != GameState::GameOver; moves++) PlayMove(0.0f, rng, none);
	for (int i = 0; i < 30; i++) Frame();
	WritePng(out + "gameover.png", ComposeFrame());

	return 0;
}
