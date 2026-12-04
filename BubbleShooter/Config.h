/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

#pragma once

// Game and control settings. Sizes are derived from the screen at runtime,
// so the same values work on 80x160, 135x240 and 240x320 displays.
namespace Settings
{
	// Board
	constexpr int GRID_COLS = 8;            // bubbles in an even row (odd rows hold one less)
	constexpr int GRID_MAX_ROWS = 24;       // storage; the playable rows depend on the screen height
	constexpr int START_ROWS = 5;           // rows filled at the start of each round
	constexpr int NUM_COLORS = 6;           // 2..6 (see BUBBLE_COLORS in Renderer.cpp)
	constexpr int MIN_MATCH = 3;            // bubbles of the same colour needed to pop
	constexpr int SHOTS_PER_NEW_ROW = 8;    // a new row is pushed from the top every N shots

	// Shot
	constexpr float SHOT_SPEED = 14.0f;     // bubble diameters per second
	constexpr float MAX_AIM_DEG = 75.0f;    // aim limit, measured from vertical

	// Tilt aiming
	constexpr float AIM_GAIN = 1.6f;        // aim angle = device roll * gain
	constexpr float AIM_SMOOTHING_S = 0.08f;// low-pass time constant for the accelerometer
	constexpr float TILT_SIGN = 1.0f;       // set to -1 if the aim moves the wrong way on your board

	// Scoring
	constexpr int POINTS_POP = 10;          // per popped bubble
	constexpr int POINTS_DROP = 20;         // per bubble that falls off
	constexpr int POINTS_CLEAR = 500;       // board cleared

	// Sound (buzzer / speaker, if the board has one)
	constexpr bool SOUND_ENABLED = true;
	constexpr int SOUND_VOLUME = 64;        // 0..255
}
