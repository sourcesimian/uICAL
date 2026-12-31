#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <uICAL.h>

// WiFi credentials
const char* WIFI_SSID = "...";
const char* WIFI_PASS = "...";

// Public holidays in the USA (provided by Google) as an example
const char* ICAL_URL = "https://calendar.google.com/calendar/ical/en.usa.official%23holiday%40group.v.calendar.google.com/public/basic.ics";

// NTP settings
const char* NTP_HOST = "pool.ntp.org";
const long GMT_OFFSET_SEC = 0;      // UTC+0
const int DAYLIGHT_OFFSET_SEC = 0;

void connectWiFi() {
    Serial.printf("Connecting to %s ", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println(" connected");
}

time_t waitForTime() {
    Serial.printf("Getting time from %s ", NTP_HOST);
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_HOST);

    time_t now = time(nullptr);
    while (now < 1700000000) {
        delay(500);
        Serial.print(".");
        now = time(nullptr);
    }
    Serial.println(" done");
    return now;
}

void halt() {
    while (true) {
        delay(1000);
    }
}

void printHeapInfo(const char* label) {
    Serial.printf("[%s] Heap: free=%u, minFree=%u, maxAlloc=%u, total=%u\n",
                  label,
                  ESP.getFreeHeap(),
                  ESP.getMinFreeHeap(),
                  ESP.getMaxAllocHeap(),
                  ESP.getHeapSize());
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("Running setup...");

    connectWiFi();
    waitForTime();
}

void loop() {
    Serial.printf("Fetching: %s (free heap=%u)\n", ICAL_URL, ESP.getFreeHeap());

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient https;
    https.useHTTP10(true);
    https.setReuse(false);
    https.setConnectTimeout(15000);
    https.setTimeout(20000);
    https.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!https.begin(client, ICAL_URL)) {
        Serial.println("Unable to connect");
        halt();
    }

    int httpCode = https.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("GET failed: HTTP %d\n", httpCode);
        https.end();
        halt();
    }

    time_t now = time(nullptr);
    uICAL::DateTime calBegin(static_cast<uICAL::seconds_t>(now));
    uICAL::DateTime calEnd(static_cast<uICAL::seconds_t>(now + 14 * 86400));

    // Stream directly over HTTPS keeping at most 8 upcoming events in O(k) RAM
    uICAL::istream_Stream istm(https.getStream(), 12000u);
    uICAL::ParseOptions opts;
    opts.maxLineLength = 256;
    opts.requireEndCalendar = true;
    opts.skipMalformedEvents = true;

    std::vector<uICAL::CalendarEntry> upcoming;
    uint32_t heapBeforeParse = ESP.getFreeHeap();
    printHeapInfo("Before parse");

    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        istm, calBegin, calEnd, 8, upcoming, opts);

    uint32_t heapAfterParse = ESP.getFreeHeap();
    printHeapInfo("After parse");
    Serial.printf("[Parse delta] free heap change: %ld bytes\n",
                  static_cast<long>(heapAfterParse) - static_cast<long>(heapBeforeParse));

    https.end();
    printHeapInfo("After https.end");

    if (!st.ok()) {
        Serial.printf("Calendar parse failed: %s\n", st.message.c_str());
        halt();
    }

    Serial.printf("Parsed %u upcoming events (%lu bytes, free heap=%u):\n",
                  static_cast<unsigned>(upcoming.size()),
                  static_cast<unsigned long>(istm.bytesRead()),
                  ESP.getFreeHeap());

    for (const auto& entry : upcoming) {
        Serial.printf("Event @ %s -> %s : %s\n",
                      entry.start().as_str().c_str(),
                      entry.end().as_str().c_str(),
                      entry.summary().c_str());
    }

    halt();
}
