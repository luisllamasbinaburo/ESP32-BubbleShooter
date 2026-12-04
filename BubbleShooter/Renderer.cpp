/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

#include "Renderer.h"
#include <math.h>
#include <stdio.h>

static constexpr uint16_t Rgb(uint8_t r, uint8_t g, uint8_t b)
{
	return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Base colour of each bubble, plus a darker rim and a light highlight
struct BubbleColor { uint16_t base, rim, light; };

static constexpr BubbleColor BUBBLE_COLORS[] = {
	{ Rgb(230,  60,  60), Rgb(120,  25,  30), Rgb(255, 175, 175) },   // red
	{ Rgb(245, 205,  50), Rgb(135, 100,  10), Rgb(255, 240, 170) },   // yellow
	{ Rgb( 70, 200,  90), Rgb( 25, 105,  40), Rgb(180, 245, 185) },   // green
	{ Rgb( 60, 120, 235), Rgb( 20,  50, 130), Rgb(170, 200, 255) },   // blue
	{ Rgb(170,  80, 220), Rgb( 80,  30, 115), Rgb(225, 185, 250) },   // purple
	{ Rgb( 60, 210, 220), Rgb( 15, 105, 115), Rgb(175, 245, 250) },   // cyan
};
static_assert(Settings::NUM_COLORS <= sizeof(BUBBLE_COLORS) / sizeof(BUBBLE_COLORS[0]), "NUM_COLORS too high");

static constexpr BubbleColor GRAY = { Rgb(95, 100, 115), Rgb(50, 52, 62), Rgb(150, 155, 170) };

static constexpr uint16_t COLOR_BACKGROUND = Rgb(14, 18, 34);
static constexpr uint16_t COLOR_WALL = Rgb(60, 70, 100);
static constexpr uint16_t COLOR_DEAD_LINE = Rgb(150, 45, 60);
static constexpr uint16_t COLOR_TEXT = Rgb(235, 235, 245);
static constexpr uint16_t COLOR_PIP_OFF = Rgb(45, 50, 70);

static void DrawBubble(M5Canvas& c, float x, float y, int r, const BubbleColor& color)
{
	const int ix = (int)lroundf(x), iy = (int)lroundf(y);
	c.fillCircle(ix, iy, r, color.rim);
	c.fillCircle(ix, iy, r - 1, color.base);
	// Small highlight up-left gives the bubble some volume
	if (r >= 6) c.fillCircle(ix - r / 3, iy - r / 3, r / 3, color.light);
	else c.fillRect(ix - r / 3 - 1, iy - r / 3 - 1, 2, 2, color.light);
}

static void DrawGuide(M5Canvas& c, const BubbleGame& g, int r)
{
	static float xs[64], ys[64];
	const int n = g.TraceAim(xs, ys, 64, g.Radius());
	const uint16_t color = BUBBLE_COLORS[g.Loaded()].light;
	for (int i = 3; i < n; i += 2)   // skip the points under the shooter
	{
		if (r >= 8) c.fillCircle((int)xs[i], (int)ys[i], 1, color);
		else c.drawPixel((int)xs[i], (int)ys[i], color);
	}
}

static void DrawShooter(M5Canvas& c, const BubbleGame& g, int r)
{
	const float sx = g.ShooterX(), sy = g.ShooterY();
	c.fillCircle((int)sx, (int)sy, r + 3, COLOR_WALL);

	// Pointer: a short thick line in the aim direction
	const float len = r * 2.4f;
	const float dx = sinf(g.Aim()), dy = -cosf(g.Aim());
	for (int o = -1; o <= 1; o++)
	{
		const float ox = -dy * o, oy = dx * o;   // perpendicular offset
		c.drawLine((int)(sx + ox), (int)(sy + oy), (int)(sx + ox + dx * len), (int)(sy + oy + dy * len), COLOR_TEXT);
	}

	if (g.State() != GameState::Flying) DrawBubble(c, sx, sy, r, BUBBLE_COLORS[g.Loaded()]);
}

static void DrawHud(M5Canvas& c, const BubbleGame& g, int r)
{
	const int w = g.ScreenWidth(), h = g.ScreenHeight();

	// Next bubble, smaller, at the bottom left
	DrawBubble(c, g.Left() + r, g.ShooterY(), r * 3 / 4, BUBBLE_COLORS[g.Next()]);

	// Shots left before a new row is pushed, as pips above the score
	const int pipStep = r >= 8 ? 4 : 3;
	for (int i = 0; i < Settings::SHOTS_PER_NEW_ROW; i++)
	{
		const int x = w - 3 - i * pipStep;
		c.fillRect(x - 1, h - 13, 2, 2, i < g.ShotsUntilNewRow() ? COLOR_TEXT : COLOR_PIP_OFF);
	}

	char text[16];
	snprintf(text, sizeof(text), "%ld", g.Score());
	c.setTextSize(1);
	c.setTextColor(COLOR_TEXT);
	c.setTextDatum(textdatum_t::bottom_right);
	c.drawString(text, w - 1, h - 1);
}

static void DrawGameOver(M5Canvas& c, const BubbleGame& g)
{
	const int w = g.ScreenWidth(), h = g.ScreenHeight();
	const int big = w >= 120 ? 2 : 1;
	const int lineH = 8 * big + 4;
	const int boxW = w - 8, boxH = lineH * 2 + 24;
	const int x0 = 4, y0 = (h - boxH) / 2;

	c.fillRect(x0, y0, boxW, boxH, COLOR_BACKGROUND);
	c.drawRect(x0, y0, boxW, boxH, COLOR_DEAD_LINE);

	char text[24];
	c.setTextDatum(textdatum_t::middle_center);
	c.setTextColor(COLOR_TEXT);
	c.setTextSize(big);
	c.drawString("GAME OVER", w / 2, y0 + 6 + lineH / 2);
	snprintf(text, sizeof(text), "SCORE %ld", g.Score());
	c.drawString(text, w / 2, y0 + 6 + lineH + lineH / 2);
	c.setTextSize(1);
	c.drawString("A: play again", w / 2, y0 + boxH - 8);
}

void DrawGame(M5Canvas& c, const BubbleGame& g)
{
	const int r = (int)g.Radius() - 1;   // leave a 1-2 px gap between bubbles
	const bool over = g.State() == GameState::GameOver;

	c.fillScreen(COLOR_BACKGROUND);

	// Frame: ceiling, side walls and the dead line
	c.drawFastHLine(0, 0, g.ScreenWidth(), COLOR_WALL);
	if (g.Left() >= 2)
	{
		c.drawFastVLine((int)g.Left() - 1, 0, g.ScreenHeight(), COLOR_WALL);
		c.drawFastVLine((int)g.Right(), 0, g.ScreenHeight(), COLOR_WALL);
	}
	for (int x = (int)g.Left(); x < (int)g.Right(); x += 4)
		c.drawFastHLine(x, (int)g.DeadLineY(), 2, COLOR_DEAD_LINE);

	// Board
	for (int row = 0; row <= g.Rows(); row++)
		for (int col = 0; col < g.ColsInRow(row); col++)
		{
			uint8_t v = g.Cell(row, col);
			if (v == BubbleGame::EMPTY) continue;
			DrawBubble(c, g.CellX(row, col), g.CellY(row), r, over ? GRAY : BUBBLE_COLORS[v]);
		}

	// Popped bubbles grow into a ring, dropped ones fall
	const Particle* particles = g.Particles();
	for (int i = 0; i < BubbleGame::MAX_PARTICLES; i++)
	{
		const Particle& p = particles[i];
		if (!p.active) continue;
		const BubbleColor& color = BUBBLE_COLORS[p.color];
		if (p.falling)
		{
			DrawBubble(c, p.x, p.y, r, color);
		}
		else
		{
			const float t = p.age / BubbleGame::POP_TIME_S;
			const int ring = (int)(r * (1 + 0.6f * t));
			c.drawCircle((int)p.x, (int)p.y, ring, color.light);
			if (t < 0.5f) c.drawCircle((int)p.x, (int)p.y, ring - 2, color.base);
		}
	}

	if (g.State() == GameState::Aiming) DrawGuide(c, g, r);
	if (g.State() == GameState::Flying) DrawBubble(c, g.ShotX(), g.ShotY(), r, BUBBLE_COLORS[g.Loaded()]);

	DrawShooter(c, g, r);
	DrawHud(c, g, r);

	if (over) DrawGameOver(c, g);
}
