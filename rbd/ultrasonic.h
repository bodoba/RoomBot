/* *********************************************************************************** */
/*                                                                                     */
/*  Copyright (c) 2026 by Bodo Bauer <bb@bb-zone.com>                                  */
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
#ifndef ULTRASONIC_H
#define ULTRASONIC_H

#include <pthread.h>

/** Maximum number of SRF02 sensors supported by the ultrasonic thread. */
#define ULTRASONIC_MAX_SENSORS  5

/** MQTT topic the ultrasonic readings are published to. */
#define ULTRASONIC_TOPIC        "roombot/sensor/ultrasonic"

/** Maximum length of a sensor ID including the terminating NUL. */
#define ULTRASONIC_ID_MAX       16

/**
 * @struct ultrasonicSensor_t
 * @brief Configuration of a single SRF02 sensor.
 */
typedef struct ultrasonicSensor_t {
    int  addr;                      /**< 7-bit I2C address (0x08..0x77) */
    char id[ULTRASONIC_ID_MAX];     /**< Logical sensor ID reported in the MQTT message */
} ultrasonicSensor_t;

/**
 * @brief Start the ultrasonic sensor thread.
 *
 * The configuration is copied, so the caller may release @p sensors after the
 * call. The number of sensors is fixed for the lifetime of the thread; sensors
 * cannot be added at runtime. Addresses and IDs must be unique, otherwise the
 * configuration is rejected. An ID must be a non-empty string shorter than
 * ULTRASONIC_ID_MAX that contains no control characters, double quotes or
 * backslashes.
 *
 * wiringPi must have been initialised by the caller (wiringPiSetup()) and MQTT
 * must be connected before the thread is started.
 *
 * @param sensors Array of sensor configurations, at least one entry.
 * @param count   Number of entries in @p sensors (1..ULTRASONIC_MAX_SENSORS).
 * @param thread  Receives the thread ID; may be NULL.
 *
 * @return 0 on success, -1 on invalid configuration or if the thread could not
 *         be created or was already started
 */
int ultrasonicStart(const ultrasonicSensor_t *sensors, int count, pthread_t *thread);

/**
 * @brief Ultrasonic Sensor Thread
 *
 * Reads all configured SRF02 sensors in sequence and publishes one JSON coded
 * MQTT message per cycle. This is the thread entry point used by
 * ultrasonicStart() and is not meant to be called directly.
 *
 * @param arg Unused.
 * @return Never returns.
 */
void *threadUltrasonic(void *arg);

#endif