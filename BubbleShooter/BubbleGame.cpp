/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

#include <Arduino.h>
#include <math.h>
#include "BubbleGame.h"

using namespace Settings;

static constexpr float SQRT3_2 = 0.8660254f;   // row spacing of a hex grid, in diameters
static constexpr float HIT_DISTANCE = 0.85f;   // a shot sticks when closer than this (in diameters) to a bubble
static constexpr float RESTART_DELAY_S = 0.8f; // ignore the fire button right after game over

void BubbleGame::Begin(int screenWidth, int screenHeight)
{
	_width = screenWidth;
	_height = screenHeight;

	// Bubble size: GRID_COLS must fit across, and about 15 diameters down
	_diameter = floorf(fminf((float)_width / GRID_COLS, _height / 15.0f));
	_radius = _diameter / 2;
	_rowHeight = _diameter * SQRT3_2;

	_left = floorf((_width - GRID_COLS * _diameter) / 2);
	_top = 1;
	_shooterX = _width / 2.0f;
	_shooterY = _height - _radius - fmaxf(2, _diameter / 4);
	_deadLineY = _shooterY - _diameter * 1.25f;

	// Rows that fit above the dead line. One extra storage row is kept for the bubble that crosses it.
	_playRows = (int)((_deadLineY - _top - _diameter) / _rowHeight) + 1;
	if (_playRows > GRID_MAX_ROWS - 1) _playRows = GRID_MAX_ROWS - 1;

	Reset();
}

void BubbleGame::Reset()
{
	for (int r = 0; r < GRID_MAX_ROWS; r++)
		for (int c = 0; c < GRID_COLS; c++)
			_grid[r][c] = EMPTY;

	for (auto& p : _particles) p.active = false;

	_parity = 0;
	_score = 0;
	_shotsSinceRow = 0;
	_events = 0;
	FillRows(START_ROWS);

	_next = PickColor();
	LoadNext();
	_state = GameState::Aiming;
}

void BubbleGame::SetAim(float radians)
{
	const float maxAim = MAX_AIM_DEG * (float)M_PI / 180;
	_aim = radians > maxAim ? maxAim : (radians < -maxAim ? -maxAim : radians);
}

void BubbleGame::Fire()
{
	if (_state == GameState::GameOver)
	{
		if (_gameOverTime > RESTART_DELAY_S) Reset();
		return;
	}
	if (_state != GameState::Aiming) return;

	const float speed = SHOT_SPEED * _diameter;
	_shotX = _shooterX;
	_shotY = _shooterY;
	_shotVX = speed * sinf(_aim);
	_shotVY = -speed * cosf(_aim);
	_state = GameState::Flying;
	_events |= EVENT_SHOT;
}

void BubbleGame::Swap()
{
	if (_state != GameState::Aiming) return;
	uint8_t tmp = _loaded;
	_loaded = _next;
	_next = tmp;
}

void BubbleGame::Update(float dt)
{
	if (dt > 0.05f) dt = 0.05f;   // avoid tunnelling through bubbles after a slow frame

	if (_state == GameState::Flying)
	{
		// Move in sub-steps of a quarter bubble so the shot cannot skip over a gap
		const float dist = SHOT_SPEED * _diameter * dt;
		const int steps = (int)ceilf(dist / (_radius * 0.5f));
		for (int i = 0; i < steps; i++)
		{
			if (Step(_shotX, _shotY, _shotVX, _shotVY, dist / steps))
			{
				Land();
				break;
			}
		}
	}
	else if (_state == GameState::GameOver)
	{
		_gameOverTime += dt;
	}

	UpdateParticles(dt);
}

uint8_t BubbleGame::TakeEvents()
{
	uint8_t e = _events;
	_events = 0;
	return e;
}

int BubbleGame::TraceAim(float* xs, float* ys, int maxPoints, float spacing) const
{
	float x = _shooterX, y = _shooterY;
	float vx = sinf(_aim), vy = -cosf(_aim);
	int n = 0;
	while (n < maxPoints)
	{
		bool hit = Step(x, y, vx, vy, spacing);
		xs[n] = x;
		ys[n] = y;
		n++;
		if (hit) break;
	}
	return n;
}

// Moves a point `dist` pixels along (vx, vy), bouncing on the side walls. Returns true on contact.
bool BubbleGame::Step(float& x, float& y, float& vx, float& vy, float dist) const
{
	const float speed = sqrtf(vx * vx + vy * vy);
	x += vx / speed * dist;
	y += vy / speed * dist;

	const float minX = _left + _radius;
	const float maxX = Right() - _radius;
	if (x < minX) { x = 2 * minX - x; vx = -vx; }
	else if (x > maxX) { x = 2 * maxX - x; vx = -vx; }

	return Collides(x, y);
}

bool BubbleGame::Collides(float x, float y) const
{
	if (y - _radius <= _top) return true;

	const float hit2 = (_diameter * HIT_DISTANCE) * (_diameter * HIT_DISTANCE);
	const int r0 = (int)floorf((y - _top - _radius) / _rowHeight);
	for (int r = r0 - 1; r <= r0 + 1; r++)
	{
		if (r < 0 || r >= GRID_MAX_ROWS) continue;
		for (int c = 0; c < ColsInRow(r); c++)
		{
			if (_grid[r][c] == EMPTY) continue;
			float dx = CellX(r, c) - x, dy = CellY(r) - y;
			if (dx * dx + dy * dy < hit2) return true;
		}
	}
	return false;
}

// The shot hit something: snap it to the grid, pop matches, drop what is left hanging
void BubbleGame::Land()
{
	int row, col;
	if (!FindCell(_shotX, _shotY, row, col))
	{
		_state = GameState::Aiming;   // should not happen; just discard the shot
		return;
	}

	_grid[row][col] = _loaded;
	_events |= EVENT_STICK;

	bool mark[GRID_MAX_ROWS * GRID_COLS] = {};
	int count = FloodSameColor(row, col, mark);
	if (count >= MIN_MATCH)
	{
		for (int r = 0; r < GRID_MAX_ROWS; r++)
			for (int c = 0; c < GRID_COLS; c++)
				if (mark[r * GRID_COLS + c])
				{
					Spawn(CellX(r, c), CellY(r), _grid[r][c], false);
					_grid[r][c] = EMPTY;
				}
		_score += (long)count * POINTS_POP;
		_events |= EVENT_POP;
		DropFloating();
	}

	if (++_shotsSinceRow >= SHOTS_PER_NEW_ROW) PushRow();

	bool empty = true;
	for (int c = 0; c < GRID_COLS; c++)
		if (_grid[0][c] != EMPTY) empty = false;
	if (empty)
	{
		// Every bubble hangs from row 0, so an empty top row means an empty board
		_score += POINTS_CLEAR;
		_shotsSinceRow = 0;
		FillRows(START_ROWS);
		_events |= EVENT_CLEAR;
	}

	LoadNext();
	_state = GameState::Aiming;
	CheckGameOver();
}

// Nearest free cell to (x, y) that touches the ceiling or another bubble
bool BubbleGame::FindCell(float x, float y, int& row, int& col) const
{
	const int r0 = (int)floorf((y - _top - _radius) / _rowHeight + 0.5f);
	float best = 1e9f;
	bool found = false;
	for (int pass = 0; pass < 2 && !found; pass++)
	{
		for (int r = r0 - 1; r <= r0 + 1; r++)
		{
			if (r < 0 || r > _playRows) continue;
			for (int c = 0; c < ColsInRow(r); c++)
			{
				if (_grid[r][c] != EMPTY) continue;
				if (pass == 0 && r > 0)
				{
					int nr[6], nc[6];
					int n = Neighbors(r, c, nr, nc);
					bool attached = false;
					for (int i = 0; i < n; i++)
						if (_grid[nr[i]][nc[i]] != EMPTY) attached = true;
					if (!attached) continue;
				}
				float dx = CellX(r, c) - x, dy = CellY(r) - y;
				float d2 = dx * dx + dy * dy;
				if (d2 < best) { best = d2; row = r; col = c; found = true; }
			}
		}
	}
	return found;
}

// Hex neighbours in offset rows: a shifted row touches columns (c, c+1) above and below,
// a non-shifted row touches (c-1, c)
int BubbleGame::Neighbors(int row, int col, int* rows, int* cols) const
{
	int n = 0;
	auto add = [&](int r, int c) {
		if (InGrid(r, c)) { rows[n] = r; cols[n] = c; n++; }
	};
	add(row, col - 1);
	add(row, col + 1);
	const int a = IsShifted(row) ? col : col - 1;
	for (int dr = -1; dr <= 1; dr += 2)
	{
		add(row + dr, a);
		add(row + dr, a + 1);
	}
	return n;
}

int BubbleGame::FloodSameColor(int row, int col, bool* mark) const
{
	const uint8_t color = _grid[row][col];
	int stackR[GRID_MAX_ROWS * GRID_COLS], stackC[GRID_MAX_ROWS * GRID_COLS];
	int top = 0, count = 0;

	stackR[top] = row; stackC[top] = col; top++;
	mark[row * GRID_COLS + col] = true;
	while (top > 0)
	{
		top--;
		int r = stackR[top], c = stackC[top];
		count++;
		int nr[6], nc[6];
		int n = Neighbors(r, c, nr, nc);
		for (int i = 0; i < n; i++)
		{
			int idx = nr[i] * GRID_COLS + nc[i];
			if (mark[idx] || _grid[nr[i]][nc[i]] != color) continue;
			mark[idx] = true;
			stackR[top] = nr[i]; stackC[top] = nc[i]; top++;
		}
	}
	return count;
}

// Anything not connected to the ceiling falls
void BubbleGame::DropFloating()
{
	bool attached[GRID_MAX_ROWS * GRID_COLS] = {};
	int stackR[GRID_MAX_ROWS * GRID_COLS], stackC[GRID_MAX_ROWS * GRID_COLS];
	int top = 0;

	for (int c = 0; c < ColsInRow(0); c++)
	{
		if (_grid[0][c] == EMPTY) continue;
		attached[c] = true;
		stackR[top] = 0; stackC[top] = c; top++;
	}
	while (top > 0)
	{
		top--;
		int nr[6], nc[6];
		int n = Neighbors(stackR[top], stackC[top], nr, nc);
		for (int i = 0; i < n; i++)
		{
			int idx = nr[i] * GRID_COLS + nc[i];
			if (attached[idx] || _grid[nr[i]][nc[i]] == EMPTY) continue;
			attached[idx] = true;
			stackR[top] = nr[i]; stackC[top] = nc[i]; top++;
		}
	}

	for (int r = 0; r < GRID_MAX_ROWS; r++)
		for (int c = 0; c < GRID_COLS; c++)
			if (_grid[r][c] != EMPTY && !attached[r * GRID_COLS + c])
			{
				Spawn(CellX(r, c), CellY(r), _grid[r][c], true);
				_grid[r][c] = EMPTY;
				_score += POINTS_DROP;
				_events |= EVENT_DROP;
			}
}

// Moves the whole board one row down and fills a new row at the top
void BubbleGame::PushRow()
{
	for (int r = GRID_MAX_ROWS - 1; r > 0; r--)
		for (int c = 0; c < GRID_COLS; c++)
			_grid[r][c] = _grid[r - 1][c];
	_parity ^= 1;   // keeps every moved row with the same shift it had

	for (int c = 0; c < GRID_COLS; c++) _grid[0][c] = EMPTY;
	for (int c = 0; c < ColsInRow(0); c++) _grid[0][c] = PickColor();

	_shotsSinceRow = 0;
	_events |= EVENT_NEW_ROW;
}

void BubbleGame::FillRows(int rows)
{
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < ColsInRow(r); c++)
			_grid[r][c] = (uint8_t)random(NUM_COLORS);
}

// Random colour among those still on the board, so the end of a round does not drag on
uint8_t BubbleGame::PickColor() const
{
	bool present[NUM_COLORS] = {};
	int count = 0;
	for (int r = 0; r < GRID_MAX_ROWS; r++)
		for (int c = 0; c < GRID_COLS; c++)
		{
			uint8_t v = _grid[r][c];
			if (v != EMPTY && !present[v]) { present[v] = true; count++; }
		}
	if (count == 0) return (uint8_t)random(NUM_COLORS);

	int pick = random(count);
	for (int i = 0; i < NUM_COLORS; i++)
		if (present[i] && pick-- == 0) return (uint8_t)i;
	return 0;
}

void BubbleGame::LoadNext()
{
	bool present = false;
	for (int r = 0; r < GRID_MAX_ROWS && !present; r++)
		for (int c = 0; c < GRID_COLS; c++)
			if (_grid[r][c] == _next) { present = true; break; }

	_loaded = present ? _next : PickColor();
	_next = PickColor();
}

void BubbleGame::CheckGameOver()
{
	for (int r = _playRows; r < GRID_MAX_ROWS; r++)
		for (int c = 0; c < GRID_COLS; c++)
			if (_grid[r][c] != EMPTY)
			{
				_state = GameState::GameOver;
				_gameOverTime = 0;
				_events |= EVENT_GAME_OVER;
				return;
			}
}

void BubbleGame::Spawn(float x, float y, uint8_t color, bool falling)
{
	for (auto& p : _particles)
	{
		if (p.active) continue;
		p.x = x;
		p.y = y;
		p.color = color;
		p.falling = falling;
		p.age = 0;
		p.vx = falling ? (random(201) - 100) / 100.0f * _diameter * 1.5f : 0;
		p.vy = falling ? -random(101) / 100.0f * _diameter * 3 : 0;
		p.active = true;
		return;
	}
}

void BubbleGame::UpdateParticles(float dt)
{
	const float gravity = _diameter * 40;
	for (auto& p : _particles)
	{
		if (!p.active) continue;
		p.age += dt;
		if (p.falling)
		{
			p.vy += gravity * dt;
			p.x += p.vx * dt;
			p.y += p.vy * dt;
			if (p.y > _height + _radius) p.active = false;
		}
		else if (p.age > POP_TIME_S)
		{
			p.active = false;
		}
	}
}
