/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

#pragma once

#include <stdint.h>
#include "Config.h"

// Game logic only: no drawing and no hardware, so it also runs in the PC simulator.
//
// The board is a hexagonal grid stored as "offset rows": every other row is shifted
// half a bubble to the right and holds one bubble less. Pushing a new row from the top
// flips which rows are shifted, tracked by _parity.

enum class GameState : uint8_t { Aiming, Flying, GameOver };

// Bit flags returned by TakeEvents(), used to play sounds
enum GameEvent : uint8_t
{
	EVENT_SHOT = 1,
	EVENT_STICK = 2,
	EVENT_POP = 4,
	EVENT_DROP = 8,
	EVENT_NEW_ROW = 16,
	EVENT_CLEAR = 32,
	EVENT_GAME_OVER = 64,
};

struct Particle
{
	float x, y, vx, vy, age;
	uint8_t color;
	bool falling;   // false: popped (shrinking ring), true: dropped (falls with gravity)
	bool active;
};

class BubbleGame
{
public:
	static constexpr uint8_t EMPTY = 0xFF;
	static constexpr int MAX_PARTICLES = 96;
	static constexpr float POP_TIME_S = 0.25f;   // duration of the pop animation

	void Begin(int screenWidth, int screenHeight);
	void Reset();

	void SetAim(float radians);   // 0 = straight up, positive = right
	void Fire();                  // shoots, or restarts after game over
	void Swap();                  // swaps the loaded and the next bubble
	void Update(float dt);
	uint8_t TakeEvents();

	// Aim guide: points along the path of the shot (one per `spacing` pixels) until it hits something
	int TraceAim(float* xs, float* ys, int maxPoints, float spacing) const;

	// Geometry
	int ColsInRow(int row) const { return IsShifted(row) ? Settings::GRID_COLS - 1 : Settings::GRID_COLS; }
	float CellX(int row, int col) const { return _left + _radius + col * _diameter + (IsShifted(row) ? _radius : 0); }
	float CellY(int row) const { return _top + _radius + row * _rowHeight; }
	uint8_t Cell(int row, int col) const { return _grid[row][col]; }
	int Rows() const { return _playRows; }
	float Radius() const { return _radius; }
	float Left() const { return _left; }
	float Right() const { return _left + Settings::GRID_COLS * _diameter; }
	float Top() const { return _top; }
	float DeadLineY() const { return _deadLineY; }
	float ShooterX() const { return _shooterX; }
	float ShooterY() const { return _shooterY; }
	int ScreenWidth() const { return _width; }
	int ScreenHeight() const { return _height; }

	// State
	GameState State() const { return _state; }
	float Aim() const { return _aim; }
	uint8_t Loaded() const { return _loaded; }
	uint8_t Next() const { return _next; }
	float ShotX() const { return _shotX; }
	float ShotY() const { return _shotY; }
	long Score() const { return _score; }
	int ShotsUntilNewRow() const { return Settings::SHOTS_PER_NEW_ROW - _shotsSinceRow; }
	const Particle* Particles() const { return _particles; }

private:
	uint8_t _grid[Settings::GRID_MAX_ROWS][Settings::GRID_COLS];
	uint8_t _parity = 0;

	int _width = 0, _height = 0, _playRows = 0;
	float _diameter = 0, _radius = 0, _rowHeight = 0;
	float _left = 0, _top = 0, _shooterX = 0, _shooterY = 0, _deadLineY = 0;

	GameState _state = GameState::Aiming;
	float _aim = 0;
	uint8_t _loaded = 0, _next = 0;
	float _shotX = 0, _shotY = 0, _shotVX = 0, _shotVY = 0;
	int _shotsSinceRow = 0;
	long _score = 0;
	float _gameOverTime = 0;
	uint8_t _events = 0;

	Particle _particles[MAX_PARTICLES];

	bool IsShifted(int row) const { return ((row + _parity) & 1) != 0; }
	bool InGrid(int row, int col) const { return row >= 0 && row < Settings::GRID_MAX_ROWS && col >= 0 && col < ColsInRow(row); }
	int Neighbors(int row, int col, int* rows, int* cols) const;

	bool Step(float& x, float& y, float& vx, float& vy, float dist) const;
	bool Collides(float x, float y) const;
	void Land();
	bool FindCell(float x, float y, int& row, int& col) const;
	int FloodSameColor(int row, int col, bool* mark) const;
	void DropFloating();
	void PushRow();
	void FillRows(int rows);
	uint8_t PickColor() const;
	void LoadNext();
	void CheckGameOver();
	void Spawn(float x, float y, uint8_t color, bool falling);
	void UpdateParticles(float dt);
};
