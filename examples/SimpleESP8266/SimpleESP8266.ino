#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#include <uICAL.h>

const char* WIFI_SSID = "...";
const char* WIFI_PASS = "...";
const char* ICAL_URL = "...";

void stop() {
    Serial.println("Done.");
    while (true) {
        delay(1000);
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.printf("Connecting to %s ", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println(" connected");

    configTime(0, 0, "pool.ntp.org");
    while (time(nullptr) < 1700000000) {
        delay(500);
    }
}

void loop() {
    Serial.printf("Fetching: %s\n", ICAL_URL);

    BearSSL::WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;
    https.useHTTP10(true);
    if (!https.begin(client, ICAL_URL)) {
        Serial.println("Unable to connect");
        stop();
    }

    int httpCode = https.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("GET failed: HTTP %d\n", httpCode);
        https.end();
        stop();
    }

    time_t now = time(nullptr);
    uICAL::DateTime calBegin(static_cast<uICAL::seconds_t>(now));
    uICAL::DateTime calEnd(static_cast<uICAL::seconds_t>(now + 7 * 86400));

    uICAL::istream_Stream istm(https.getStream(), 12000u);
    uICAL::ParseOptions opts;
    opts.maxLineLength = 256;
    opts.requireEndCalendar = true;

    std::vector<uICAL::CalendarEntry> upcoming;
    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        istm, calBegin, calEnd, 5, upcoming, opts);
    https.end();

    if (!st.ok()) {
        Serial.printf("Calendar error: %s\n", st.message.c_str());
        stop();
    }

    for (const auto& entry : upcoming) {
        Serial.printf("Event @ %s -> %s : %s\n",
                      entry.start().as_str().c_str(),
                      entry.end().as_str().c_str(),
                      entry.summary().c_str());
    }
    stop();
}
