#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>
#include <TinyGPS++.h>
#include <LittleFS.h>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "TextEdit.hpp"

constexpr uint8_t TFT_MISO = 12;
constexpr uint8_t TFT_MOSI = 13;
constexpr uint8_t TFT_SCLK = 14;
constexpr uint8_t TFT_CS = 15;
constexpr uint8_t TFT_DC = 2;
constexpr int8_t TFT_RST = -1;
constexpr uint8_t TOUCH_CS = 33;
constexpr uint8_t TFT_BACKLIGHT = 21;
constexpr uint32_t GPS_BAUD = 9600;
constexpr uint8_t GPS_RX = 35;
// GPS RX remains wired to the original UART header; this TX pin is unused.
constexpr uint8_t GPS_TX_UNUSED = 17;
constexpr double COORD_SCALE = 1000000.0;

struct StoreCoordinate {
  int32_t latE6;
  int32_t lonE6;
};

Adafruit_ILI9341 display(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen touch(TOUCH_CS);
TinyGPSPlus gps;
TextEdit welcomeText(0, 0, 1, ILI9341_WHITE, display, touch);
TextEdit gpsStatusText(0, 32, 1, ILI9341_GREEN, display, touch);
TextEdit gpsLatitudeText(0, 48, 1, ILI9341_WHITE, display, touch);
TextEdit gpsLongitudeText(0, 64, 1, ILI9341_WHITE, display, touch);
TextEdit gpsSatellitesText(0, 80, 1, ILI9341_WHITE, display, touch);
TextEdit gpsTimeText(0, 96, 1, ILI9341_WHITE, display, touch);
TextEdit gpsCountText(0, 112, 1, ILI9341_YELLOW, display, touch);
TextEdit gpsRawText(0, 128, 1, ILI9341_CYAN, display, touch);
TextEdit gpsParserText(0, 144, 1, ILI9341_YELLOW, display, touch);
TextEdit nearestStoreText(0, 160, 1, ILI9341_GREEN, display, touch);
TextEdit storeDistanceText(0, 176, 1, ILI9341_WHITE, display, touch);
bool storeFilesystemReady = false;
String gpsLineBuffer;
uint32_t gpsBytesReceived = 0;
uint32_t lastGpsCountUpdate = 0;

bool parseStoreRow(char* row, StoreCoordinate& coordinate) {
  char* firstSeparator = strpbrk(row, "\t,");
  if (firstSeparator == nullptr) {
    return false;
  }
  *firstSeparator = '\0';
  char* longitudeText = firstSeparator + 1;
  char* secondSeparator = strpbrk(longitudeText, "\t,");
  if (secondSeparator != nullptr) {
    *secondSeparator = '\0';
  }

  char* latitudeEnd = nullptr;
  char* longitudeEnd = nullptr;
  const double latitude = strtod(row, &latitudeEnd);
  const double longitude = strtod(longitudeText, &longitudeEnd);
  if (latitudeEnd == row || longitudeEnd == longitudeText ||
      latitude < -90.0 || latitude > 90.0 ||
      longitude < -180.0 || longitude > 180.0) {
    return false; // Also skips the @lat/@lon header.
  }

  coordinate.latE6 = static_cast<int32_t>(latitude * COORD_SCALE);
  coordinate.lonE6 = static_cast<int32_t>(longitude * COORD_SCALE);
  return true;
}

void updateNearestStore(double currentLat, double currentLon) {
  if (!storeFilesystemReady) {
    nearestStoreText.write("Nearest McD: CSV unavailable");
    storeDistanceText.write("Distance: --");
    return;
  }

  File file = LittleFS.open("/mcdonalds.csv", "r");
  if (!file) {
    nearestStoreText.write("Nearest McD: CSV open failed");
    storeDistanceText.write("Distance: --");
    return;
  }

  const double latRadians = currentLat * (PI / 180.0);
  const double longitudeScale = cos(latRadians);
  double bestDistanceSquared = HUGE_VAL;
  StoreCoordinate nearest{};
  bool foundStore = false;
  char row[64];

  // Equirectangular distance is enough to rank nearby stores efficiently.
  // Compute the final displayed distance with TinyGPSPlus's great-circle method.
  while (file.available()) {
    const size_t length = file.readBytesUntil('\n', row, sizeof(row) - 1);
    row[length] = '\0';
    StoreCoordinate coordinate;
    if (!parseStoreRow(row, coordinate)) {
      continue;
    }
    const double storeLat = coordinate.latE6 / COORD_SCALE;
    const double storeLon = coordinate.lonE6 / COORD_SCALE;
    const double northMeters = (storeLat - currentLat) * 111320.0;
    const double eastMeters = (storeLon - currentLon) *
                              longitudeScale * 111320.0;
    const double distanceSquared = northMeters * northMeters +
                                   eastMeters * eastMeters;
    if (distanceSquared < bestDistanceSquared) {
      bestDistanceSquared = distanceSquared;
      nearest = coordinate;
      foundStore = true;
    }
  }
  file.close();

  if (!foundStore) {
    nearestStoreText.write("Nearest McD: no CSV rows");
    storeDistanceText.write("Distance: --");
    return;
  }

  const double nearestLat = nearest.latE6 / COORD_SCALE;
  const double nearestLon = nearest.lonE6 / COORD_SCALE;
  const double distanceKm = TinyGPSPlus::distanceBetween(
      currentLat, currentLon, nearestLat, nearestLon) / 1000.0;
  nearestStoreText.write("Nearest McD: " + String(nearestLat, 5) + "," +
                         String(nearestLon, 5));
  storeDistanceText.write("Distance: " + String(distanceKm, 2) + " km");
}

void setup() {
  // GPS TX is spliced to GPIO35; use UART2 so the GPS input is independent
  // of the board's USB/UART0 connection.
  Serial.begin(115200);
  Serial2.begin(GPS_BAUD, SERIAL_8N1, GPS_RX, GPS_TX_UNUSED);
  pinMode(TFT_BACKLIGHT, OUTPUT);
  digitalWrite(TFT_BACKLIGHT, HIGH);
  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI);
  display.begin();
  display.setRotation(1);
  display.fillScreen(ILI9341_BLACK);
  welcomeText.write("Welcome to espMBTA!");
  gpsStatusText.write("Waiting for GPS data on IO35...");
  gpsLatitudeText.write("Lat: --");
  gpsLongitudeText.write("Lon: --");
  gpsSatellitesText.write("Satellites: --");
  gpsTimeText.write("UTC: --");
  gpsCountText.write("IO35 bytes: 0");
  gpsRawText.write("NMEA: --");
  gpsParserText.write("Checksum ok: 0 bad: 0 fix: 0");
  storeFilesystemReady = LittleFS.begin(false) &&
                         LittleFS.exists("/mcdonalds.csv");
  nearestStoreText.write(storeFilesystemReady
                             ? "Nearest McD: waiting for GPS"
                             : "Nearest McD: CSV unavailable");
  storeDistanceText.write("Distance: --");
}

void loop() {
  while (Serial2.available()) {
    const char c = static_cast<char>(Serial2.read());
    ++gpsBytesReceived;
    gps.encode(c);
    if (c == '\n') {
      gpsLineBuffer.trim();
      if (gpsLineBuffer.length() > 0) {
        gpsRawText.write("NMEA: " + gpsLineBuffer.substring(0, 46));
      }
      gpsLineBuffer = "";
    } else if (c != '\r' && gpsLineBuffer.length() < 120) {
      gpsLineBuffer += c;
    }
  }

  const uint32_t now = millis();
  if (now - lastGpsCountUpdate >= 1000) {
    gpsCountText.write("IO35 bytes: " + String(gpsBytesReceived));
    if (gpsBytesReceived == 0) {
      gpsStatusText.write("Waiting for GPS bytes on IO35");
    } else if (gps.location.isValid() && gps.location.age() < 5000) {
      gpsStatusText.write("GPS fix data received");
      const double currentLat = gps.location.lat();
      const double currentLon = gps.location.lng();
      gpsLatitudeText.write("Lat: " + String(currentLat, 6));
      gpsLongitudeText.write("Lon: " + String(currentLon, 6));
      updateNearestStore(currentLat, currentLon);
    } else if (gps.passedChecksum() > 0) {
      gpsStatusText.write("Valid NMEA; no fresh position fix");
      gpsLatitudeText.write("Lat: --");
      gpsLongitudeText.write("Lon: --");
      nearestStoreText.write("Nearest McD: waiting for GPS");
      storeDistanceText.write("Distance: --");
    } else {
      gpsStatusText.write("Bytes received; no valid NMEA yet");
      nearestStoreText.write("Nearest McD: waiting for GPS");
      storeDistanceText.write("Distance: --");
    }

    if (gps.satellites.isValid()) {
      gpsSatellitesText.write("Satellites: " + String(gps.satellites.value()));
    }
    if (gps.time.isValid()) {
      char timeBuffer[20];
      snprintf(timeBuffer, sizeof(timeBuffer), "UTC: %02u:%02u:%02u",
               static_cast<unsigned>(gps.time.hour()),
               static_cast<unsigned>(gps.time.minute()),
               static_cast<unsigned>(gps.time.second()));
      gpsTimeText.write(timeBuffer);
    }
    gpsParserText.write("Checksum ok: " + String(gps.passedChecksum()) +
                        " bad: " + String(gps.failedChecksum()) +
                        " fix: " + String(gps.sentencesWithFix()));
    if (gpsLineBuffer.length() > 0) {
      gpsRawText.write("NMEA: " + gpsLineBuffer.substring(0, 46));
    }
    lastGpsCountUpdate = now;
  }
}
