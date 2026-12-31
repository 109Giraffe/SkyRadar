// ==========================================
// SKYRADAR - GENERAL ATC RADAR
// EGAA CENTRED GEOGRAPHICAL DISPLAY
// ==========================================

TFT_eSPI tft = TFT_eSPI();

#define BG          0x0000
#define GREEN       0x07E0
#define DARKGREEN   0x0200
#define CYAN        0x5DDF
#define WHITE       0xFFFF
#define GREY        0x7BEF
#define ORANGE      0xFD20
#define BLUE        0x021F
#define GRID        0x10A2
#define LAND        0x3D7A

// ==========================================
// MAP CONFIGURATION
// ==========================================

// Square map area leaves room for the ATC data panel.
const int MAP_LEFT   = 7;
const int MAP_RIGHT  = 189;
const int MAP_TOP    = 34;
const int MAP_BOTTOM = 216;

// EGAA is the exact centre.
const double MAP_CENTER_LAT = 54.6575;
const double MAP_CENTER_LON = -6.2158;

// Approximate 75 km coverage in every direction.
// Matches the 75-unit radius in the existing API URL,
// assuming that endpoint uses kilometres.
const double MAP_LAT_RADIUS = 0.675;
const double MAP_LON_RADIUS = 1.16;

const double MAP_MIN_LAT = MAP_CENTER_LAT - MAP_LAT_RADIUS;
const double MAP_MAX_LAT = MAP_CENTER_LAT + MAP_LAT_RADIUS;
const double MAP_MIN_LON = MAP_CENTER_LON - MAP_LON_RADIUS;
const double MAP_MAX_LON = MAP_CENTER_LON + MAP_LON_RADIUS;

unsigned long lastUpdate = 0;
int aircraftCount = 0;
String statusText = "STARTING";

// ==========================================
// GEOGRAPHICAL CALCULATIONS
// ==========================================

float toRadians(double value) {
  return value * PI / 180.0;
}

float distanceNM(double lat, double lon) {

  double lat1 = toRadians(RADAR_LAT);
  double lat2 = toRadians(lat);

  double dLat = lat2 - lat1;
  double dLon = toRadians(lon - RADAR_LON);

  double a =
    sin(dLat / 2) * sin(dLat / 2) +
    cos(lat1) * cos(lat2) *
    sin(dLon / 2) * sin(dLon / 2);

  double c = 2 * atan2(sqrt(a), sqrt(1 - a));

  return 3440.065 * c;
}

bool geoToScreen(
  double lat,
  double lon,
  int &x,
  int &y
) {

  if (lat < MAP_MIN_LAT || lat > MAP_MAX_LAT ||
      lon < MAP_MIN_LON || lon > MAP_MAX_LON) {
    return false;
  }

  x = MAP_LEFT +
      (lon - MAP_MIN_LON) /
      (MAP_MAX_LON - MAP_MIN_LON) *
      (MAP_RIGHT - MAP_LEFT);

  y = MAP_BOTTOM -
      (lat - MAP_MIN_LAT) /
      (MAP_MAX_LAT - MAP_MIN_LAT) *
      (MAP_BOTTOM - MAP_TOP);

  return true;
}

// ==========================================
// NATURAL EARTH COASTLINE DATA
// Coordinates are stored as latitude, longitude.
// ==========================================

// Coastline coordinates: {latitude, longitude}

struct GeoPoint {
  float lat;
  float lon;
};

const float COAST_1[][2] = {
  {54.689453, -4.911230},
  {54.761377, -5.032324},
  {54.917920, -5.170117},
  {54.985889, -5.172705},
  {55.012256, -5.116699},
  {54.988135, -5.055859},
  {55.149463, -4.965186}
};

const float COAST_2[][2] = {
  {55.389600, -5.556445},
  {55.331445, -5.618457},
  {55.334131, -5.730664},
  {55.362646, -5.768213},
  {55.443457, -5.752100}
};

const float COAST_3[][2] = {
  {55.046973, -7.478418},
  {55.090283, -7.483936}
};

const float COAST_4[][2] = {
  {55.281787, -7.458301},
  {55.298779, -7.301758},
  {55.360205, -7.365967},
  {55.365820, -7.308789},
  {55.237891, -6.961670},
  {55.091992, -7.218652},
  {55.056885, -7.178613},
  {55.048291, -7.100635},
  {55.080615, -7.030762},
  {55.182520, -6.947168},
  {55.193457, -6.698828},
  {55.241016, -6.475049},
  {55.217383, -6.129150},
  {55.144531, -6.035791},
  {55.029688, -5.985742},
  {54.916211, -5.869189},
  {54.817480, -5.716846},
  {54.757080, -5.710742},
  {54.684375, -5.879102},
  {54.641309, -5.878613},
  {54.673047, -5.738623},
  {54.663428, -5.582520},
  {54.619629, -5.527930},
  {54.500195, -5.470410},
  {54.441650, -5.483887},
  {54.512598, -5.568555},
  {54.549756, -5.671094},
  {54.477881, -5.646094},
  {54.381738, -5.655957},
  {54.370996, -5.557812},
  {54.272559, -5.606787},
  {54.235840, -5.826172},
  {54.089062, -5.937744},
  {54.051270, -6.019043},
  {54.088721, -6.218018},
  {54.017236, -6.156934},
  {54.011035, -6.307617},
  {53.987207, -6.345166},
  {53.941309, -6.347607}
};

const float COAST_5[][2] = {
  {55.481055, -5.331494},
  {55.448096, -5.231494},
  {55.448828, -5.105420},
  {55.494336, -5.094727}
};

// ==========================================
// DRAW COASTLINE SEGMENT
// ==========================================

void drawCoastSegment(
  const GeoPoint* points,
  int count
) {

  for (int i = 0; i < count - 1; i++) {

    int x1, y1, x2, y2;

    if (geoToScreen(
          points[i].lat,
          points[i].lon,
          x1, y1) &&
        geoToScreen(
          points[i + 1].lat,
          points[i + 1].lon,
          x2, y2)) {

      tft.drawLine(x1, y1, x2, y2, CYAN);
    }
  }
}

void drawCoastline() {

  drawCoastSegment(
    COAST_1,
    sizeof(COAST_1) / sizeof(COAST_1[0])
  );

  drawCoastSegment(
    COAST_2,
    sizeof(COAST_2) / sizeof(COAST_2[0])
  );

  drawCoastSegment(
    COAST_3,
    sizeof(COAST_3) / sizeof(COAST_3[0])
  );

  drawCoastSegment(
    COAST_4,
    sizeof(COAST_4) / sizeof(COAST_4[0])
  );

  drawCoastSegment(
    COAST_5,
    sizeof(COAST_5) / sizeof(COAST_5[0])
  );
}

// ==========================================
// LOUGH NEAGH
// ==========================================

void drawLoughNeagh() {

  int x, y;

  if (geoToScreen(54.62, -6.42, x, y)) {

    tft.fillEllipse(x, y, 11, 8, BLUE);
    tft.drawEllipse(x, y, 11, 8, CYAN);
  }
}

// ==========================================
// AIRPORTS
// ==========================================

void drawAirport(
  double lat,
  double lon,
  const char* name
) {

  int x, y;

  if (!geoToScreen(lat, lon, x, y)) return;

  // Small airport symbol
  tft.drawLine(x - 3, y, x + 3, y, WHITE);
  tft.drawLine(x, y - 3, x, y + 3, WHITE);

  tft.setTextColor(WHITE, BG);
  tft.drawString(name, x + 4, y + 4, 1);
}

void drawAirports() {

  drawAirport(54.6575, -6.2158, "EGAA");
  drawAirport(54.6181, -5.8725, "EGAC");
  drawAirport(55.0428, -7.1611, "EGAE");
}

// ==========================================
// GEOGRAPHICAL LABELS
// ==========================================

void drawLocationLabel(
  double lat,
  double lon,
  const char* label
) {

  int x, y;

  if (!geoToScreen(lat, lon, x, y)) return;

  tft.setTextColor(GREY, BG);
  tft.drawString(label, x, y, 1);
}

void drawGeographicalLabels() {

  drawLocationLabel(54.91, -6.65, "N IRELAND");
  drawLocationLabel(54.20, -6.95, "IRELAND");
  drawLocationLabel(55.12, -5.25, "SCOTLAND");
}

// ==========================================
// AIRCRAFT SYMBOL
// ==========================================

void drawAircraft(
  int x,
  int y,
  float heading,
  String callsign
) {

  float h = toRadians(heading);

  int tipX = x + 6 * sin(h);
  int tipY = y - 6 * cos(h);

  int leftX = x + 4 * sin(h + 2.4);
  int leftY = y - 4 * cos(h + 2.4);

  int rightX = x + 4 * sin(h - 2.4);
  int rightY = y - 4 * cos(h - 2.4);

  // Aircraft outline
  tft.drawLine(tipX, tipY, leftX, leftY, GREEN);
  tft.drawLine(leftX, leftY, rightX, rightY, GREEN);
  tft.drawLine(rightX, rightY, tipX, tipY, GREEN);

  // Avoid labels running off the map
  int labelX = x + 7;

  if (labelX > MAP_RIGHT - 43) {
    labelX = x - 43;
  }

  tft.setTextColor(GREEN, BG);
  tft.drawString(callsign, labelX, y - 5, 1);
}

// ==========================================
// MAP GRID
// ==========================================

void drawMapGrid() {

  // Longitude grid
  for (int i = -1; i <= 1; i++) {

    double lon = MAP_CENTER_LON + i * 0.5;

    int x, y1, y2;

    if (geoToScreen(MAP_CENTER_LAT, lon, x, y1)) {

      geoToScreen(MAP_MAX_LAT, lon, x, y1);
      geoToScreen(MAP_MIN_LAT, lon, x, y2);

      tft.drawFastVLine(
        x, y1, y2 - y1, GRID
      );
    }
  }

  // Latitude grid
  for (int i = -1; i <= 1; i++) {

    double lat = MAP_CENTER_LAT + i * 0.3;

    int x1, y, x2;

    geoToScreen(lat, MAP_MIN_LON, x1, y);
    geoToScreen(lat, MAP_MAX_LON, x2, y);

    tft.drawFastHLine(
      x1, y, x2 - x1, GRID
    );
  }
}

// ==========================================
// RADAR BACKGROUND
// ==========================================

void drawRadarBackground() {

  tft.fillScreen(BG);

  // Header
  tft.setTextColor(CYAN, BG);
  tft.drawString("SKYRADAR", 7, 7, 2);

  tft.setTextColor(GREEN, BG);
  tft.drawString("SURVEILLANCE", 220, 10, 1);

  tft.drawFastHLine(5, 27, 310, DARKGREEN);

  // Map frame
  tft.drawRect(
    MAP_LEFT,
    MAP_TOP,
    MAP_RIGHT - MAP_LEFT,
    MAP_BOTTOM - MAP_TOP,
    DARKGREEN
  );

  // Geographic grid
  drawMapGrid();

  // Coastline and geography
  drawCoastline();
  drawLoughNeagh();
  drawGeographicalLabels();

  // Airports
  drawAirports();

  // EGAA centre marker
  int cx, cy;

  geoToScreen(RADAR_LAT, RADAR_LON, cx, cy);

  tft.drawCircle(cx, cy, 5, ORANGE);
  tft.drawFastHLine(cx - 8, cy, 16, ORANGE);
  tft.drawFastVLine(cx, cy - 8, 16, ORANGE);

  // North indicator
  tft.setTextColor(WHITE, BG);
  tft.drawString("N", MAP_RIGHT - 10, MAP_TOP + 4, 1);

  // 25 km scale bar
  tft.drawFastHLine(
    MAP_LEFT + 8,
    MAP_BOTTOM - 9,
    30,
    WHITE
  );

  tft.drawFastVLine(
    MAP_LEFT + 8,
    MAP_BOTTOM - 12,
    6,
    WHITE
  );

  tft.drawFastVLine(
    MAP_LEFT + 38,
    MAP_BOTTOM - 12,
    6,
    WHITE
  );

  tft.setTextColor(WHITE, BG);
  tft.drawString("25KM", MAP_LEFT + 43, MAP_BOTTOM - 14, 1);

  // Information panel
  tft.drawFastVLine(197, 34, 182, DARKGREEN);

  tft.setTextColor(CYAN, BG);
  tft.drawString("TRAFFIC", 204, 40, 1);

  tft.setTextColor(GREY, BG);
  tft.drawString("AIRCRAFT", 204, 56, 1);

  tft.drawFastHLine(203, 104, 111, DARKGREEN);

  tft.setTextColor(CYAN, BG);
  tft.drawString("NEAREST", 204, 114, 1);
}

// ==========================================
// DRAW AIRCRAFT DATA
// ==========================================

void drawAircraftData(JsonDocument& doc) {

  JsonArray aircraft = doc["ac"].as<JsonArray>();

  aircraftCount = aircraft.size();

  drawRadarBackground();

  // Traffic count
  tft.setTextColor(GREEN, BG);
  tft.drawNumber(aircraftCount, 204, 70, 4);

  float closestDistance = 9999;

  String closestCallsign = "NONE";
  String closestType = "---";
  String closestAltitude = "---";
  String closestSpeed = "---";

  for (JsonObject plane : aircraft) {

    if (plane["lat"].isNull() ||
        plane["lon"].isNull()) {
      continue;
    }

    double lat = plane["lat"].as<double>();
    double lon = plane["lon"].as<double>();

    int x, y;

    // Only plot aircraft inside the geographical map
    if (!geoToScreen(lat, lon, x, y)) {
      continue;
    }

    String callsign = plane["flight"] | "UNKNOWN";
    callsign.trim();

    float heading = 0;

    if (plane["track"].is<float>() ||
        plane["track"].is<double>()) {

      heading = plane["track"].as<float>();

    } else if (plane["true_heading"].is<float>() ||
               plane["true_heading"].is<double>()) {

      heading = plane["true_heading"].as<float>();
    }

    drawAircraft(x, y, heading, callsign);

    float distance = distanceNM(lat, lon);

    if (distance < closestDistance) {

      closestDistance = distance;
      closestCallsign = callsign;
      closestType = plane["t"] | "---";

      JsonVariant alt = plane["alt_baro"];

      if (alt.is<const char*>()) {

        closestAltitude = alt.as<const char*>();

      } else if (!alt.isNull()) {

        closestAltitude =
          String(alt.as<int>()) + " FT";

      } else {

        closestAltitude = "---";
      }

      closestSpeed =
        String(plane["gs"] | 0.0, 0) + " KT";
    }
  }

  // Nearest aircraft information
  tft.setTextColor(WHITE, BG);
  tft.drawString(closestCallsign, 204, 132, 1);

  tft.setTextColor(GREEN, BG);
  tft.drawString(closestType, 204, 147, 1);

  tft.setTextColor(GREY, BG);
  tft.drawString("ALT", 204, 164, 1);
  tft.drawString(closestAltitude, 204, 176, 1);

  tft.drawString(closestSpeed, 204, 192, 1);

  // Footer
  tft.fillRect(0, 225, 320, 15, BG);

  tft.setTextColor(GREEN, BG);
  tft.drawString("EGAA CENTRE", 7, 226, 1);

  tft.setTextColor(CYAN, BG);
  tft.drawString("ADS-B LIVE", 244, 226, 1);
}

// ==========================================
// API FETCH
// ==========================================

void fetchAircraft() {

  if (WiFi.status() != WL_CONNECTED) {
    statusText = "NO WIFI";
    return;
  }

  HTTPClient http;

  http.begin(API_URL);
  http.addHeader("X-Api-Key", API_KEY);
  http.setTimeout(15000);

  int response = http.GET();

  Serial.printf("HTTP status: %d\n", response);

  if (response == 200) {

    String payload = http.getString();

    JsonDocument doc;

    DeserializationError error =
      deserializeJson(doc, payload);

    if (!error && doc["ac"].is<JsonArray>()) {

      drawAircraftData(doc);

      statusText = "LIVE";

      Serial.printf(
        "Aircraft received: %d\n",
        aircraftCount
      );

    } else {

      statusText = "JSON ERROR";

      Serial.print("JSON error: ");
      Serial.println(error.c_str());
    }

  } else {

    statusText = "API ERROR";
  }

  http.end();
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(BG);

  tft.setTextColor(CYAN, BG);
  tft.drawCentreString(
    "SKYRADAR",
    160,
    90,
    4
  );

  tft.setTextColor(GREEN, BG);
  tft.drawCentreString(
    "CONNECTING TO WIFI",
    160,
    135,
    2
  );

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");

  fetchAircraft();

  lastUpdate = millis();
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  if (millis() - lastUpdate >= REFRESH_INTERVAL) {

    lastUpdate = millis();

    fetchAircraft();
  }
}
