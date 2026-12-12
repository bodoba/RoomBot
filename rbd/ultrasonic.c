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

#define _GNU_SOURCE                                     /* enable pthread np functions */

#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <wiringPi.h>

#include "logging.h"
#include "mqtt.h"
#include "SRF02.h"
#include "ultrasonic.h"

/** Time a single sensor may take to return a reading, in milliseconds. */
#define ULTRASONIC_MEASURE_TIMEOUT_MS   100

/** Nominal duration of one measurement cycle, in milliseconds. */
#define ULTRASONIC_CYCLE_MS             250

/** Size of the JSON message buffer. */
#define ULTRASONIC_JSON_MAX             512

/** Sensor configuration, fixed for the lifetime of the thread. */
static ultrasonicSensor_t sensorConfig[ULTRASONIC_MAX_SENSORS];
static int                sensorCount = 0;
static bool               threadStarted = false;

/**
 * @brief Monotonic time in milliseconds.
 *
 * @return Milliseconds since an arbitrary start point.
 */
static uint64_t nowMs(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/**
 * @brief Format all sensor readings as one JSON object.
 *
 * @param cm   Measured distances in centimetres, -1 for a failed reading.
 * @param seq  Message sequence number.
 * @param buf  Output buffer.
 * @param size Size of the output buffer.
 *
 * @return Number of characters written, or -1 if the buffer was too small.
 */
static int toJson(const int *cm, uint64_t seq, char *buf, size_t size) {
    size_t used = 0;
    bool   ok = true;
    int    n;
    int    i;

    n = snprintf(buf, size, "{\"seq\":%" PRIu64 ",\"sensors\":[", seq);
    if (n < 0 || (size_t)n >= size) {
        ok = false;
    } else {
        used = (size_t)n;
    }

    for (i = 0; ok && i < sensorCount; i++) {
        n = snprintf(buf + used, size - used,
                     "%s{\"id\":\"%s\",\"cm\":%d}",
                     (i > 0) ? "," : "", sensorConfig[i].id, cm[i]);
        if (n < 0 || (size_t)n >= size - used) {
            ok = false;
        } else {
            used += (size_t)n;
        }
    }

    if (ok) {
        n = snprintf(buf + used, size - used, "]}");
        if (n < 0 || (size_t)n >= size - used) {
            ok = false;
        } else {
            used += (size_t)n;
        }
    }
    return ok ? (int)used : -1;
}

/**
 * @brief Check a sensor ID for use as a JSON string.
 *
 * @param id NUL terminated sensor ID.
 *
 * @return true if the ID is non-empty, fits into the ID field and needs no JSON
 *         escaping, false otherwise.
 */
static bool idIsValid(const char *id) {
    bool   valid = (id != NULL) && (id[0] != '\0');
    size_t i;

    for (i = 0; valid && (i < ULTRASONIC_ID_MAX) && (id[i] != '\0'); i++) {
        unsigned char c = (unsigned char)id[i];

        if (c < 0x20 || c == '"' || c == '\\') {
            valid = false;
        }
    }
    if (valid && i >= ULTRASONIC_ID_MAX) {
        valid = false;
    }
    return valid;
}

/**
 * @brief Check the sensor configuration passed by the caller.
 *
 * @param sensors Array of sensor configurations.
 * @param count   Number of entries in @p sensors.
 *
 * @return true if the configuration is usable, false otherwise.
 */
static bool configIsValid(const ultrasonicSensor_t *sensors, int count) {
    bool valid = true;
    int  i;
    int  j;

    for (i = 0; i < count; i++) {
        if (sensors[i].addr < SRF02_ADDR_MIN || sensors[i].addr > SRF02_ADDR_MAX) {
            writeLog(LOG_ERR, "Ultrasonic sensor %d: invalid I2C address 0x%02x",
                     i, sensors[i].addr);
            valid = false;
        }
        if (!idIsValid(sensors[i].id)) {
            writeLog(LOG_ERR, "Ultrasonic sensor %d: invalid ID", i);
            valid = false;
        }
        for (j = 0; j < i; j++) {
            if (sensors[i].addr == sensors[j].addr) {
                writeLog(LOG_ERR, "Ultrasonic sensor %d: duplicate I2C address 0x%02x",
                         i, sensors[i].addr);
                valid = false;
            }
            if (strcmp(sensors[i].id, sensors[j].id) == 0) {
                writeLog(LOG_ERR, "Ultrasonic sensor %d: duplicate ID '%s'",
                         i, sensors[i].id);
                valid = false;
            }
        }
    }
    return valid;
}

int ultrasonicStart(const ultrasonicSensor_t *sensors, int count, pthread_t *thread) {
    pthread_t tid;
    int       status = -1;
    int       rc;

    if (sensors == NULL || count < 1 || count > ULTRASONIC_MAX_SENSORS) {
        writeLog(LOG_ERR, "Ultrasonic: need 1 to %d sensors, got %d",
                 ULTRASONIC_MAX_SENSORS, count);
    } else if (threadStarted) {
        writeLog(LOG_ERR, "Ultrasonic thread is already running");
    } else if (!configIsValid(sensors, count)) {
        writeLog(LOG_ERR, "Ultrasonic sensor configuration rejected");
    } else {
        memcpy(sensorConfig, sensors, (size_t)count * sizeof(sensorConfig[0]));
        sensorCount = count;

        rc = pthread_create(&tid, NULL, threadUltrasonic, NULL);
        if (rc == 0) {
            threadStarted = true;
            if (thread != NULL) {
                *thread = tid;
            }
            status = 0;
        } else {
            sensorCount = 0;
            writeLog(LOG_ERR, "Cannot create ultrasonic thread: %s", strerror(rc));
        }
    }
    return status;
}

void *threadUltrasonic(void *arg) {
    int      dev[ULTRASONIC_MAX_SENSORS];
    int      cm[ULTRASONIC_MAX_SENSORS];
    uint64_t seq = 0;
    char     json[ULTRASONIC_JSON_MAX];
    int      i;

    (void)arg;

    #ifdef __APPLE__                             /* avoid warning on host build system */
        pthread_setname_np("rbd_ultrasonic");
    #else
        pthread_setname_np(pthread_self(), "rbd_ultrasonic");
    #endif

    for (i = 0; i < sensorCount; i++) {
        dev[i] = srf02Init(sensorConfig[i].addr);
        if (dev[i] < 0) {
            writeLog(LOG_ERR, "Cannot initialize SRF02 sensor '%s' at address 0x%02x",
                     sensorConfig[i].id, sensorConfig[i].addr);
        } else {
            writeLog(LOG_INFO, "SRF02 sensor '%s' at address 0x%02x initialized",
                     sensorConfig[i].id, sensorConfig[i].addr);
        }
    }

    for (;;) {
        uint64_t start = nowMs();
        uint64_t elapsed;

        for (i = 0; i < sensorCount; i++) {
            int timeout = ULTRASONIC_MEASURE_TIMEOUT_MS;

            cm[i] = -1;
            if (dev[i] >= 0) {
                cm[i] = srf02GetDistance(dev[i], SRF02_CENTIMETERS, &timeout);
                if (cm[i] < 0) {
                    writeLog(LOG_DEBUG, "SRF02 sensor '%s': no reading",
                             sensorConfig[i].id);
                }
            }
        }

        if (toJson(cm, seq, json, sizeof(json)) >= 0) {
            if (!mqttPublish(ULTRASONIC_TOPIC, 0, "%s", json)) {
                writeLog(LOG_WARNING, "Cannot publish ultrasonic sensor reading");
            }
            seq++;
        } else {
            writeLog(LOG_ERR, "Ultrasonic sensor JSON message truncated");
        }

        elapsed = nowMs() - start;
        if (elapsed < ULTRASONIC_CYCLE_MS) {
            delay((unsigned int)(ULTRASONIC_CYCLE_MS - elapsed));
        }
    }
    return NULL;
}
