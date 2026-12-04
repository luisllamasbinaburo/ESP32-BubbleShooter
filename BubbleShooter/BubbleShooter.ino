/***************************************************
Copyright (c) 2020-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// Bubble shooter for the M5StickC Plus (and other M5Stack boards with IMU):
// tilt the device to aim, button A to shoot, button B to swap with the next bubble.

#include <M5Unified.h>
#include <math.h>
#include "Config.h"
#include "BubbleGame.h"
#include "Renderer.h"

M5Canvas canvas(&M5.Display);
BubbleGame game;

float aim = 0;
uint32_t lastMillis = 0;

// Device roll (left/right tilt) works whether the stick is held upright or lying flat
float ReadTiltAim()
{
	float ax, ay, az;
	if (!M5.Imu.getAccel(&ax, &ay, &az)) return aim;
	const float roll = atan2f(ax, sqrtf(ay * ay + az * az));
	return Settings::TILT_SIGN * roll * Settings::AIM_GAIN;
}

void PlaySounds(uint8_t events)
{
	if (!Settings::SOUND_ENABLED || events == 0) return;
	if (events & EVENT_GAME_OVER) M5.Speaker.tone(220, 400);
	else if (events & EVENT_CLEAR) M5.Speaker.tone(1760, 250);
	else if (events & EVENT_DROP) M5.Speaker.tone(1320, 120);
	else if (events & EVENT_POP) M5.Speaker.tone(990, 80);
	else if (events & EVENT_NEW_ROW) M5.Speaker.tone(330, 120);
	else if (events & EVENT_SHOT) M5.Speaker.tone(660, 25);
}

void setup()
{
	auto m5Config = M5.config();
	M5.begin(m5Config);

	// Portrait on every board: the shooter sits next to button A on the sticks
	M5.Display.setRotation(0);
	if (M5.Display.width() > M5.Display.height()) M5.Display.setRotation(1);

	M5.Speaker.setVolume(Settings::SOUND_VOLUME);

	canvas.setColorDepth(16);
	canvas.setPsram(true);   // falls back to internal RAM on boards without PSRAM
	canvas.createSprite(M5.Display.width(), M5.Display.height());

	randomSeed(esp_random());
	game.Begin(canvas.width(), canvas.height());
	lastMillis = millis();
}

void loop()
{
	M5.update();

	const uint32_t now = millis();
	const float dt = (now - lastMillis) / 1000.0f;
	lastMillis = now;

	// Low-pass filter on the accelerometer so the aim does not jitter
	const float k = 1 - expf(-dt / Settings::AIM_SMOOTHING_S);
	aim += (ReadTiltAim() - aim) * k;
	game.SetAim(aim);

	if (M5.BtnA.wasPressed()) game.Fire();
	if (M5.BtnB.wasPressed()) game.Swap();

	game.Update(dt);
	PlaySounds(game.TakeEvents());

	DrawGame(canvas, game);
	canvas.pushSprite(0, 0);
}
