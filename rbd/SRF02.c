/* *********************************************************************************** */
/*                                                                                     */
/*  Control of a SRF02 sonar sensor                                                    */
/*                                                                                     */
/* *********************************************************************************** */
/*                                                                                     */
/*  Copyright 2025 by Bodo Bauer <bb@bb-zone.com>                                      */
/*                                                                                     */
/*  This program is free software: you can redistribute it and/or modify               */
/*  it under the terms of the GNU General Public License as published by               */
/*  the Free Software Foundation, either version 3 of the License, or                  */
/*  (at your option) any later version.                                                */
/*                                                                                     */
/*  This program is distributed in the hope that it will be useful,                    */
/*  but WITHOUT ANY WARRANTY; without even the implied warranty of                     */
/*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                      */
/*  GNU General Public License for more details.                                       */
/*                                                                                     */
/*  You should have received a copy of the GNU General Public License                  */
/*  along with this program.  If not, see <http://www.gnu.org/licenses/>.              */
/* *********************************************************************************** */

#define _POSIX_C_SOURCE 200809L

#include <unistd.h>

#include <wiringPi.h>
#include <wiringPiI2C.h>

#include "SRF02.h"

/** Poll interval used by srf02GetDistance() in milliseconds. */
#define SRF02_POLL_INTERVAL_MS  5

int srf02Init(int addr) {
    int dev = -1;

    if ((addr >= SRF02_ADDR_MIN) && (addr <= SRF02_ADDR_MAX)) {
        dev = wiringPiI2CSetup(addr);
        if (dev >= 0) {
            // Register 0 is write-only on the SRF02; reading it returns the
            // software revision and therefore proves that the device responds.
            if (wiringPiI2CReadReg8(dev, SRF02_COMMAND_REG) < 0) {
                srf02Close(dev);
                dev = -1;
            }
        }
    }
    return dev;
}

int srf02Ping(int dev, int mode) {
    int status = -1;

    if ((dev >= 0) && (wiringPiI2CWriteReg8(dev, SRF02_COMMAND_REG, mode) != -1)) {
        status = 0;
    }
    return status;
}

int srf02Read(int dev) {
    int distance = -1;
    int msb;
    int lsb;

    if (dev >= 0) {
        msb = wiringPiI2CReadReg8(dev, SRF02_RANGE_REG_1);
        lsb = wiringPiI2CReadReg8(dev, SRF02_RANGE_REG_2);
        if ((msb >= 0) && (lsb >= 0) && !((msb == 0xFF) && (lsb == 0xFF))) {
            distance = (msb << 8) | lsb;
        }
    }
    return distance;
}

int srf02GetDistance(int dev, int mode, int *timeout) {
    int distance = -1;
    int wait;

    if ((timeout != NULL) && (srf02Ping(dev, mode) == 0)) {
        while ((distance < 0) && (*timeout > 0)) {
            wait = (*timeout < SRF02_POLL_INTERVAL_MS) ? *timeout : SRF02_POLL_INTERVAL_MS;
            delay((unsigned int)wait);
            *timeout -= wait;
            distance = srf02Read(dev);
        }
    }
    return distance;
}

int srf02Close(int dev) {
    int status = -1;

    if ((dev >= 0) && (close(dev) == 0)) {
        status = 0;
    }
    return status;
}
