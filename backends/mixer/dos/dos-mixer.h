/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

/*
 * DOS audio mixer built on top of Allegro 4's stream API.
 *
 * Allegro 4 provides AUDIOSTREAM, a double-buffered DMA-backed PCM output
 * that works with both Sound Blaster and GUS cards.  We fill its buffers
 * from ScummVM's software mixer in the pollMixer() call, which must be
 * invoked regularly from the main event loop.
 *
 * Output format: 16-bit signed stereo, 22050 Hz.
 *   (Allegro auto-resamples to whatever the hardware supports.)
 */

#ifndef BACKENDS_MIXER_DOS_H
#define BACKENDS_MIXER_DOS_H

#include "backends/mixer/mixer.h"

class DosMixerManager : public MixerManager {
public:
	DosMixerManager();
	~DosMixerManager() override;

	void init() override;

	// Call from the main loop / pollEvent() to pump audio.
	void update();

	void suspendAudio() override;
	int  resumeAudio() override;

	bool isNullDevice() const override { return false; }

private:
	// Allegro AUDIOSTREAM handle (opaque pointer so we can keep
	// allegro.h out of this header).
	void  *_stream;

	uint32 _outputRate;
	uint32 _bufSamples;    // samples per half-buffer (per channel)
	uint8 *_mixBuf;        // temporary 16-bit stereo mix buffer
};

#endif // BACKENDS_MIXER_DOS_H
