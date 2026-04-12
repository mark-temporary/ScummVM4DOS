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
 * DOS hardware OPL2/OPL3 driver.
 *
 * Hardware register map
 * ---------------------
 *   OPL2 (AdLib):
 *     0x388  – address/status port (bank 0)
 *     0x389  – data port           (bank 0)
 *
 *   OPL3 (SB Pro 2 / AdLib Gold):
 *     0x388  – address port  bank 0
 *     0x389  – data port     bank 0
 *     0x38A  – address port  bank 1
 *     0x38B  – data port     bank 1
 *
 * Write timing (from Yamaha datasheet and AdLib SDK):
 *   After writing the register address, wait ≥3.3 µs  (≈6 I/O reads).
 *   After writing the data value,     wait ≥23  µs  (≈35 I/O reads).
 *   OPL3 relaxes this slightly but we keep the OPL2 timing to be safe
 *   on all hardware.  Under djgpp an inportb(0x80) read takes ~1–2 µs
 *   on a typical DOS machine.
 *
 * Detection
 * ---------
 *   OPL2 : Reset timers (reg 0x04 = 0x60, then 0x80), then read status.
 *           Bits 7:6 must be 0x00.  Set timer 1 (reg 0x02/0x04), wait,
 *           read status.  Bits 7:6 must be 0xC0.
 *   OPL3 : After the OPL2 check, read status port; if bits 7:5 == 0x06
 *           (OPL3 version tag) an OPL3 is present.
 */

#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include "backends/platform/dos/dos-opl.h"
#include "common/debug.h"
#include "common/textconsole.h"

#include <pc.h>      // djgpp: inportb / outportb
#include <dos.h>     // delay()

namespace OPL {
namespace DOS {

// ---------------------------------------------------------------------------
// I/O port constants
// ---------------------------------------------------------------------------

static const int kOplBasePort = 0x388;

// Bank 0: 0x388 (addr), 0x389 (data)
// Bank 1: 0x38A (addr), 0x38B (data)  — OPL3 only
static inline int addrPort(int bank) { return kOplBasePort + (bank * 2); }
static inline int dataPort(int bank) { return kOplBasePort + (bank * 2) + 1; }

// ---------------------------------------------------------------------------
// Timing helpers
// ---------------------------------------------------------------------------

// Wait by doing dummy I/O reads to port 0x80 (POST diagnostic port).
// Each read takes ~0.5–2 µs on real hardware; we overshoot slightly to
// stay safe across CPU speeds from 8 MHz to fast 486s.
static inline void ioDelay(int iterations) {
	for (int i = 0; i < iterations; ++i)
		inportb(0x80);
}

// Address write: need ≥3.3 µs → 8 dummy reads
static inline void addrDelay() { ioDelay(8); }

// Data write:    need ≥23 µs → 40 dummy reads
static inline void dataDelay() { ioDelay(40); }

// ---------------------------------------------------------------------------
// Low-level write
// ---------------------------------------------------------------------------

void OPL::writeHW(int bank, int reg, int val) {
	// On OPL2 there is only one bank; silently drop bank-1 writes.
	if (bank != 0 && _type == Config::kOpl2)
		return;

	outportb(addrPort(bank), reg & 0xFF);
	addrDelay();

	outportb(dataPort(bank), val & 0xFF);
	dataDelay();
}

// ---------------------------------------------------------------------------
// Detection
// ---------------------------------------------------------------------------

/* static */
bool OPL::detectOPL(int basePort) {
	// Step 1 – reset both timers
	outportb(basePort,     0x04);  addrDelay();
	outportb(basePort + 1, 0x60);  dataDelay();
	outportb(basePort,     0x04);  addrDelay();
	outportb(basePort + 1, 0x80);  dataDelay();

	// Step 2 – read status; bits 7:6 must be 00
	uint8 status1 = inportb(basePort) & 0xE0;
	if (status1 != 0x00)
		return false;

	// Step 3 – start timer 1
	outportb(basePort,     0x02);  addrDelay();
	outportb(basePort + 1, 0xFF);  dataDelay();
	outportb(basePort,     0x04);  addrDelay();
	outportb(basePort + 1, 0x21);  dataDelay();

	// Wait for timer to expire (~80 µs)
	delay(1);

	// Step 4 – read status; bits 7:6 must be 11 (timer 1 expired)
	uint8 status2 = inportb(basePort) & 0xE0;

	// Reset timers again
	outportb(basePort,     0x04);  addrDelay();
	outportb(basePort + 1, 0x60);  dataDelay();
	outportb(basePort,     0x04);  addrDelay();
	outportb(basePort + 1, 0x80);  dataDelay();

	return (status2 == 0xC0);
}

/* static */
bool OPL::detectOPL3(int basePort) {
	// OPL3 reports version 0x06 in bits 7:5 of the status register.
	// (OPL2 reports 0x00.)
	uint8 status = inportb(basePort);
	return ((status & 0x06) == 0x06);
}

// ---------------------------------------------------------------------------
// OPL implementation
// ---------------------------------------------------------------------------

OPL::OPL(Config::OplType type) : _type(type) {
}

OPL::~OPL() {
	stop();
	// Silence the chip on destruction.
	reset();
}

bool OPL::init() {
	if (!detectOPL(kOplBasePort)) {
		warning("DOS OPL: No OPL2/OPL3 hardware detected at port 0x%03X", kOplBasePort);
		return false;
	}

	if (_type == Config::kOpl3 || _type == Config::kDualOpl2) {
		if (!detectOPL3(kOplBasePort)) {
			warning("DOS OPL: OPL3 requested but not detected; falling back to OPL2 mode");
			_type = Config::kOpl2;
		}
	}

	debug(1, "DOS OPL: Hardware detected (%s)",
	      _type == Config::kOpl2     ? "OPL2"     :
	      _type == Config::kDualOpl2 ? "Dual OPL2 on OPL3" : "OPL3");

	reset();
	return true;
}

void OPL::reset() {
	// Zero every register in all banks.
	// Bank 0 (both OPL2 and OPL3)
	for (int r = 0x01; r <= 0xF5; ++r)
		writeHW(0, r, 0x00);

	// Bank 1 (OPL3 only)
	if (_type != Config::kOpl2) {
		// Enable OPL3 mode first so bank-1 writes take effect.
		writeHW(0, 0x05, 0x01);   // NEW bit (OPL3 enable)
		for (int r = 0x01; r <= 0xF5; ++r)
			writeHW(1, r, 0x00);
	}

	// For DualOPL2 emulation on OPL3, configure panning.
	if (_type == Config::kDualOpl2)
		initDualOpl2OnOpl3(_type);
}

void OPL::write(int port, int val) {
	val &= 0xFF;

	// The port encoding mirrors what the emulated backends use:
	//   bit 0  : 0 = address write, 1 = data write
	//   bit 1  : bank select (0 = bank 0, 1 = bank 1)
	//   bit 3  : broadcast to both chips (DualOPL2 "global" writes)
	int bank     = (port >> 1) & 1;
	bool isData  = (port & 1) != 0;

	// Static address latch per bank.
	static int addrLatch[2] = {0, 0};

	if (!isData) {
		// Address write
		switch (_type) {
		case Config::kOpl2:
			addrLatch[0] = val;
			outportb(addrPort(0), val);
			addrDelay();
			break;
		case Config::kDualOpl2:
			if (port & 8) {
				// Broadcast
				addrLatch[0] = addrLatch[1] = val;
				outportb(addrPort(0), val); addrDelay();
				outportb(addrPort(1), val); addrDelay();
			} else {
				addrLatch[bank] = val;
				outportb(addrPort(bank), val);
				addrDelay();
			}
			break;
		case Config::kOpl3:
			addrLatch[bank] = val;
			outportb(addrPort(bank), val);
			addrDelay();
			break;
		}
	} else {
		// Data write
		switch (_type) {
		case Config::kOpl2:
			outportb(dataPort(0), val);
			dataDelay();
			break;
		case Config::kDualOpl2:
			if (port & 8) {
				outportb(dataPort(0), val); dataDelay();
				outportb(dataPort(1), val); dataDelay();
			} else {
				outportb(dataPort(bank), val);
				dataDelay();
			}
			break;
		case Config::kOpl3:
			outportb(dataPort(bank), val);
			dataDelay();
			break;
		}
	}

	(void)addrLatch; // suppresses unused-variable warning if optimised away
}

void OPL::writeReg(int r, int v) {
	// r >= 0x100 addresses bank 1 on an OPL3.
	int bank = (r >= 0x100) ? 1 : 0;
	int reg  = r & 0xFF;

	switch (_type) {
	case Config::kOpl2:
		writeHW(0, reg, v);
		break;
	case Config::kDualOpl2:
		if (!emulateDualOpl2OnOpl3(r, v, _type))
			return;
		writeHW(bank, reg, v);
		break;
	case Config::kOpl3:
		writeHW(bank, reg, v);
		break;
	}
}

// ---------------------------------------------------------------------------
// Factory
// ---------------------------------------------------------------------------

OPL *create(Config::OplType type) {
	return new OPL(type);
}

} // End of namespace DOS
} // End of namespace OPL
