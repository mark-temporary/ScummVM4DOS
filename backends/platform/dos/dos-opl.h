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
 * DOS hardware OPL driver for ScummVM.
 *
 * Talks directly to the OPL2 (AdLib, port 0x388) or OPL3
 * (Sound Blaster Pro 2 / AdLib Gold, ports 0x388 and 0x38A) chip
 * via djgpp outportb() / inportb() calls.
 *
 * OPL2  – single chip at 0x388/0x389
 * DualOPL2 – two OPL2 chips; uses OPL3 hardware, same ports as OPL3
 * OPL3  – two register banks at 0x388/0x389 (bank 0) and 0x38A/0x38B (bank 1)
 *
 * The driver is a RealChip: it drives the actual hardware and uses the
 * system timer for the ScummVM callback, producing no audio samples itself.
 * The game engines write register values; we forward them straight to the
 * hardware.
 */

#ifndef BACKENDS_PLATFORM_DOS_DOS_OPL_H
#define BACKENDS_PLATFORM_DOS_DOS_OPL_H

#include "audio/fmopl.h"
#include "audio/chip.h"

namespace OPL {
namespace DOS {

/**
 * Hardware OPL driver using direct I/O port access via djgpp.
 *
 * Inherits RealChip so that ScummVM's timer infrastructure drives the
 * OPL callback at the right frequency without any audio sample mixing.
 */
class OPL : public ::OPL::OPL, public Audio::RealChip {
public:
	explicit OPL(Config::OplType type);
	~OPL() override;

	// OPL interface
	bool init() override;
	void reset() override;
	void write(int port, int val) override;
	void writeReg(int r, int v) override;

	bool isStereo() const { return _type != Config::kOpl2; }

private:
	Config::OplType _type;

	// Write a value to OPL register r on chip bank c (0 or 1).
	// Bank 1 only exists on OPL3 hardware.
	void writeHW(int bank, int reg, int val);

	// Detect the OPL chip type at the given base port.
	// Returns true when at least an OPL2 is present.
	static bool detectOPL(int basePort);

	// Detect OPL3 presence (checks the version bits in the status register).
	static bool detectOPL3(int basePort);
};

// Factory used by the OPL subsystem (fmopl.cpp)
OPL *create(Config::OplType type);

} // End of namespace DOS
} // End of namespace OPL

#endif // BACKENDS_PLATFORM_DOS_DOS_OPL_H
