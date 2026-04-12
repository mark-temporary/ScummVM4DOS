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
 * Allegro 4 AUDIOSTREAM-based mixer for DOS.
 *
 * How Allegro's AUDIOSTREAM works
 * --------------------------------
 * play_audio_stream(bufLen, bits, stereo, freq, vol, pan)
 *   Creates a double-buffered DMA stream.  Returns an AUDIOSTREAM*.
 *   `bufLen` is the size in *samples* of ONE half-buffer.
 *
 * get_audio_stream_buffer(stream)
 *   Returns a pointer to the next free half-buffer, or NULL if the
 *   DMA engine hasn't finished with it yet.  The buffer is in the
 *   native sample format we asked for (16-bit signed in our case).
 *
 * free_audio_stream_buffer(stream)
 *   Marks the half-buffer as ready for the DMA engine to play.
 *
 * We call get/free from the main thread (no interrupts needed).
 * The DMA hardware alternates between the two halves automatically.
 *
 * Buffer sizing
 * -------------
 * At 22050 Hz, a 512-sample half-buffer gives ~23 ms of audio per fill.
 * update() is called once per pollEvent() iteration; as long as the main
 * loop runs faster than ~20 ms this is sufficient.  If the loop is slower,
 * the DMA will underrun and produce a brief click – acceptable for DOS.
 */

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#define LONG_LONG 1
#define ALLEGRO_HAVE_STDINT_H 1

#include <allegro.h>

#include "backends/mixer/dos/dos-mixer.h"
#include "common/debug.h"
#include "common/textconsole.h"

// Output parameters
static const uint32 kOutputRate   = 22050;
static const uint32 kBufSamples   = 512;   // samples per half-buffer (per channel)
static const int    kBitsPerSample = 16;
static const int    kStereo        = TRUE;
// bytes per stereo 16-bit sample pair
static const uint32 kBytesPerFrame = 4;

DosMixerManager::DosMixerManager()
	: _stream(nullptr),
	  _outputRate(kOutputRate),
	  _bufSamples(kBufSamples),
	  _mixBuf(nullptr) {
}

DosMixerManager::~DosMixerManager() {
	if (_stream) {
		stop_audio_stream(reinterpret_cast<AUDIOSTREAM *>(_stream));
		_stream = nullptr;
	}
	delete[] _mixBuf;
}

void DosMixerManager::init() {
	// install_sound must have been called before this point (done in
	// dos.cpp with DIGI_AUTODETECT / MIDI_NONE).
	_mixBuf = new uint8[_bufSamples * kBytesPerFrame];

	AUDIOSTREAM *as = play_audio_stream(
		static_cast<int>(_bufSamples),
		kBitsPerSample,
		kStereo,
		static_cast<int>(_outputRate),
		255,   // volume (0-255)
		128    // pan (128 = centre)
	);

	if (!as) {
		warning("DosMixerManager: play_audio_stream failed – audio will be silent");
		// Fall back to running without DMA output; _stream stays null.
		// We still create a functional MixerImpl so OPL and other
		// non-sample engines work correctly.
	} else {
		_stream = as;
		debug(1, "DosMixerManager: Allegro audio stream started at %u Hz, %u sample half-buffer",
		      _outputRate, _bufSamples);
	}

	_mixer = new Audio::MixerImpl(_outputRate, true, _bufSamples * 2);
	assert(_mixer);
	_mixer->setReady(true);
}

void DosMixerManager::update() {
	if (_audioSuspended || !_mixer)
		return;

	if (!_stream) {
		// No DMA output – just keep the mixer ticking so timer callbacks
		// (OPL, MIDI, etc.) fire on schedule. The buffer contents are
		// discarded, so no signed→unsigned conversion is needed here.
		_mixer->mixCallback(_mixBuf, static_cast<uint32>(_bufSamples) * kBytesPerFrame);
		return;
	}

	AUDIOSTREAM *as = reinterpret_cast<AUDIOSTREAM *>(_stream);
	void *buf = get_audio_stream_buffer(as);
	if (!buf)
		return; // DMA still consuming the previous half – come back later

	// ScummVM's MixerImpl outputs signed int16 (centre = 0).
	// Allegro 4's 16-bit AUDIOSTREAM expects unsigned int16 (centre = 32768).
	// Mix into our temporary buffer, then convert signed→unsigned by XORing
	// the high bit of every 16-bit word (equivalent to adding 32768).
	_mixer->mixCallback(_mixBuf, static_cast<uint32>(_bufSamples) * kBytesPerFrame);

	const uint32 numWords = _bufSamples * 2; // stereo → 2 words per frame
	const uint16 *src = reinterpret_cast<const uint16 *>(_mixBuf);
	uint16 *dst = reinterpret_cast<uint16 *>(buf);
	for (uint32 i = 0; i < numWords; ++i)
		dst[i] = src[i] ^ 0x8000u;

	free_audio_stream_buffer(as);
}

void DosMixerManager::suspendAudio() {
	_audioSuspended = true;
}

int DosMixerManager::resumeAudio() {
	if (!_audioSuspended)
		return -2;
	_audioSuspended = false;
	return 0;
}
