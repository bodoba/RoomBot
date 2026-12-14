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
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>

#include "remotecontrol.h"
#include "commands.h"
#include "mqtt.h"
#include "logging.h"
#include "json.h"
#include "watchdog.h"

#define PAYLOAD_MAX 128                 /**< Largest payload we accept */

/**
 * @brief Copy an MQTT payload into a NUL terminated buffer.
 *
 * MQTT payloads are not guaranteed to be NUL terminated.
 *
 * @param payload    MQTT payload.
 * @param payloadlen Length of the payload.
 * @param buf        Output buffer of PAYLOAD_MAX bytes.
 *
 * @return 0 on success, -1 if the payload is missing or too long.
 */
static int copyPayload(const char *payload, int payloadlen, char *buf) {
    if (payload == NULL || payloadlen <= 0 || payloadlen >= PAYLOAD_MAX)
        return -1;
    memcpy(buf, payload, (size_t)payloadlen);
    buf[payloadlen] = '\0';
    return 0;
}

void  mqttDrive(char *payload, int payloadlen, char *topic, void *user_data) {
    char buf[PAYLOAD_MAX];
    long velocity, radius;

    (void)topic;
    (void)user_data;
    writeLog(LOG_DEBUG, "mqttDrive() called with payload: %.*s", payloadlen, payload);

    if (copyPayload(payload, payloadlen, buf) < 0) {
        writeLog(LOG_WARNING, "mqttDrive(): invalid payload length %d", payloadlen);
        return;
    }
    /* The GUI sends "velocity", the header documents "speed": accept both. */
    if (jsonInt(buf, "velocity", &velocity) < 0 &&
        jsonInt(buf, "speed", &velocity) < 0) {
        writeLog(LOG_WARNING, "mqttDrive(): no velocity in payload");
        return;
    }
    if (jsonInt(buf, "radius", &radius) < 0)
        radius = DRIVE_RADIUS_STRAIGHT;     /* default: straight */

    /* Feed or disarm BEFORE sending, so a late watchdog stop cannot
     * override this command. */
    if (velocity != 0)
        watchdogFeed();
    else
        watchdogDisarm();

    if (commandDrive((int)velocity, (int)radius) < 0)
        writeLog(LOG_ERR, "mqttDrive(): commandDrive failed: %s", strerror(errno));
}

void  mqttStart(char *payload, int payloadlen, char *topic, void *user_data) {
    (void)topic;
    (void)user_data;
    writeLog(LOG_DEBUG, "mqttStart() called with payload: %.*s", payloadlen, payload);

    if (commandWake() < 0) {
        writeLog(LOG_ERR, "mqttStart(): commandWake failed: %s", strerror(errno));
        return;
    }
    if (commandStart() < 0) {
        writeLog(LOG_ERR, "mqttStart(): commandStart failed: %s", strerror(errno));
        return;
    }
    if (commandStreamStart() < 0)
        writeLog(LOG_ERR, "mqttStart(): commandStreamStart failed: %s", strerror(errno));
}

void  mqttPowerDown(char *payload, int payloadlen, char *topic, void *user_data) {
    (void)topic;
    (void)user_data;
    writeLog(LOG_DEBUG, "mqttPowerDown() called with payload: %.*s", payloadlen, payload);

    watchdogDisarm();

    if (commandPowerDown() < 0)
        writeLog(LOG_ERR, "mqttPowerDown(): commandPowerDown failed: %s", strerror(errno));
}

void  mqttDisplay(char *payload, int payloadlen, char *topic, void *user_data) {
    char buf[PAYLOAD_MAX];
    char text[DISPLAY_DIGITS + 1];

    (void)topic;
    (void)user_data;
    writeLog(LOG_DEBUG, "mqttDisplay() called with payload: %.*s", payloadlen, payload);

    if (copyPayload(payload, payloadlen, buf) < 0 ||
        jsonString(buf, "text", text, sizeof(text)) < 0) {
        writeLog(LOG_WARNING, "mqttDisplay(): no text in payload");
        return;
    }
    if (commandDisplay(text) < 0)
        writeLog(LOG_ERR, "mqttDisplay(): commandDisplay failed: %s", strerror(errno));
}

/**
 * @brief Map a mode name from an MQTT payload to an OI mode.
 *
 * @param name Mode name, case insensitive.
 * @param mode Receives the OI mode on success.
 *
 * @return 0 on success, -1 if the name is unknown.
 */
static int modeFromName(const char *name, OiMode *mode) {
    int status = -1;

    if (strcasecmp(name, "passive") == 0) {
        *mode = OI_MODE_PASSIVE;
        status = 0;
    } else if (strcasecmp(name, "safe") == 0) {
        *mode = OI_MODE_SAFE;
        status = 0;
    } else if (strcasecmp(name, "full") == 0) {
        *mode = OI_MODE_FULL;
        status = 0;
    }
    return status;
}

void  mqttMode(char *payload, int payloadlen, char *topic, void *user_data) {
    char buf[PAYLOAD_MAX];
    char text[16];
    OiMode mode;

    (void)topic;
    (void)user_data;
    writeLog(LOG_DEBUG, "mqttMode() called with payload: %.*s", payloadlen, payload);

    if (copyPayload(payload, payloadlen, buf) < 0 ||
        jsonString(buf, "mode", text, sizeof(text)) < 0) {
        writeLog(LOG_WARNING, "mqttMode(): no mode in payload");
        return;
    }
    if (modeFromName(text, &mode) < 0) {
        writeLog(LOG_WARNING, "mqttMode(): unknown mode '%s'", text);
        return;
    }
    /* START inside commandSetMode resets the OI, so the stream is restarted
     * afterwards to keep the sensor data flowing. */
    if (commandSetMode(mode) < 0) {
        writeLog(LOG_ERR, "mqttMode(): commandSetMode failed: %s", strerror(errno));
        return;
    }
    if (commandStreamStart() < 0) {
        writeLog(LOG_ERR, "mqttMode(): commandStreamStart failed: %s", strerror(errno));
        return;
    }
    writeLog(LOG_INFO, "OI mode set to %s", commandModeName(mode));
}