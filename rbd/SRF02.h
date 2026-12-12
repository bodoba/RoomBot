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
#ifndef SONARSRF02_H
#define SONARSRF02_H

/** @name Measurement modes */
/*@{*/
#define SRF02_INCHES         0x50
#define SRF02_CENTIMETERS    0x51
#define SRF02_MICROSECONDS   0x52
/*@}*/

/** @name Register set */
/*@{*/
#define SRF02_COMMAND_REG    0x00
#define SRF02_RANGE_REG_1    0x02
#define SRF02_RANGE_REG_2    0x03
/*@}*/

/** Lowest valid 7-bit I2C address of an SRF02 sensor. */
#define SRF02_ADDR_MIN       0x08
/** Highest valid 7-bit I2C address of an SRF02 sensor. */
#define SRF02_ADDR_MAX       0x77

/**
 * @brief Initialise an SRF02 sensor over I2C.
 *
 * wiringPi must have been initialised by the caller (wiringPiSetup()) before
 * this function is used.
 *
 * @param addr 7-bit I2C address of the sensor (SRF02_ADDR_MIN..SRF02_ADDR_MAX)
 * @return device descriptor, or -1 on failure
 */
int srf02Init(int addr);

/**
 * @brief Start a sonar measurement.
 *
 * The result becomes available after roughly 70 ms. Poll it with srf02Read()
 * or let srf02GetDistance() do the polling.
 *
 * @param dev  device descriptor returned by srf02Init()
 * @param mode measurement mode, one of SRF02_INCHES, SRF02_CENTIMETERS or
 *             SRF02_MICROSECONDS
 * @return 0 on success, -1 if the command could not be sent
 */
int srf02Ping(int dev, int mode);

/**
 * @brief Read the result of the last measurement.
 *
 * Requires that a measurement was started at least 65 ms ago.
 *
 * @param dev device descriptor returned by srf02Init()
 * @return measured distance in the unit selected by srf02Ping(), or -1 if no
 *         valid measurement is available
 */
int srf02Read(int dev);

/**
 * @brief Measure a distance by pinging and polling the sensor.
 *
 * Sends a ping and polls the sensor until a result is available or the timeout
 * expires. On return @p timeout holds the time that was not used.
 *
 * @param dev     device descriptor returned by srf02Init()
 * @param mode    measurement mode, see srf02Ping()
 * @param timeout maximum time to wait in milliseconds; must not be NULL.
 *                Updated with the remaining time.
 * @return measured distance, or -1 if no measurement was received in time
 */
int srf02GetDistance(int dev, int mode, int *timeout);

/**
 * @brief Close an SRF02 device.
 *
 * @param dev device descriptor returned by srf02Init()
 * @return 0 on success, -1 on failure or if @p dev is invalid
 */
int srf02Close(int dev);

#endif
