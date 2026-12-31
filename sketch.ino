#include <SPI.h>
#include <XPT2046_Touchscreen.h>
// ==========================================
// SKYRADAR - GENERAL ATC RADAR
// EGAA CENTRED GEOGRAPHICAL DISPLAY
// ==========================================

TFT_eSPI tft = TFT_eSPI();

// CYD 2.8-inch resistive touch: dedicated HSPI bus (SquachWatch default).
#define TOUCH_CS 33
#define TOUCH_IRQ 36
#define TOUCH_SCK 25
#define TOUCH_MISO 39
#define TOUCH_MOSI 32
SPIClass touchSPI(HSPI);
XPT2046_Touchscreen touch(TOUCH_CS, TOUCH_IRQ);

#define BG          0x0000
#define GREEN       0x07E0
#define DARKGREEN   0x0180
#define CYAN        0x7BEF
#define WHITE       0xFFFF
#define GREY        0x4208
#define ORANGE      0xBDF7
#define BLUE        0x0000
#define GRID        0x1082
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
// Arrays use [latitude][longitude] values.
// ==========================================

void drawCoastSegment(
  const float points[][2],
  int count
) {

  for (int i = 0; i < count - 1; i++) {

    int x1, y1, x2, y2;

    if (geoToScreen(
          points[i][0],
          points[i][1],
          x1, y1) &&
        geoToScreen(
          points[i + 1][0],
          points[i + 1][1],
          x2, y2)) {

      tft.drawLine(x1, y1, x2, y2, GREY);
    }
  }
}

void drawCoastline() {

  drawCoastSegment(COAST_1, sizeof(COAST_1) / sizeof(COAST_1[0]));
  drawCoastSegment(COAST_2, sizeof(COAST_2) / sizeof(COAST_2[0]));
  drawCoastSegment(COAST_3, sizeof(COAST_3) / sizeof(COAST_3[0]));
  drawCoastSegment(COAST_4, sizeof(COAST_4) / sizeof(COAST_4[0]));
  drawCoastSegment(COAST_5, sizeof(COAST_5) / sizeof(COAST_5[0]));
}

// ==========================================
// AIRPORTS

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

  // Bright green aircraft target, with a short heading vector.
  tft.drawLine(tipX, tipY, leftX, leftY, GREEN);
  tft.drawLine(leftX, leftY, rightX, rightY, GREEN);
  tft.drawLine(rightX, rightY, tipX, tipY, GREEN);
  tft.drawLine(
    x, y,
    x + 11 * sin(h),
    y - 11 * cos(h),
    GREEN
  );
}

// ==========================================
// MAP GRID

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

  // Compact monochrome ATC-style header.
  tft.setTextColor(WHITE, BG);
  tft.drawString("SKYRADAR", 7, 7, 2);

  tft.setTextColor(GREEN, BG);
  tft.drawString("ADS-B  /  LIVE", 220, 10, 1);

  tft.drawFastHLine(5, 27, 310, GREY);

  tft.drawRect(
    MAP_LEFT,
    MAP_TOP,
    MAP_RIGHT - MAP_LEFT,
    MAP_BOTTOM - MAP_TOP,
    GREY
  );

  drawMapGrid();

  // Restrained radar range rings and bearing ticks around EGAA.
  int cx, cy;
  geoToScreen(RADAR_LAT, RADAR_LON, cx, cy);
  const uint16_t RING = 0x0861;
  tft.drawCircle(cx, cy, 24, RING);
  tft.drawCircle(cx, cy, 48, RING);
  tft.drawCircle(cx, cy, 72, RING);
  tft.drawFastHLine(cx - 80, cy, 160, RING);
  tft.drawFastVLine(cx, cy - 80, 160, RING);
  for (int a = 0; a < 360; a += 30) {
    float rad = a * PI / 180.0f;
    int x1 = cx + 78 * sin(rad);
    int y1 = cy - 78 * cos(rad);
    int x2 = cx + 82 * sin(rad);
    int y2 = cy - 82 * cos(rad);
    tft.drawLine(x1, y1, x2, y2, GREY);
  }

  drawCoastline();
  drawGeographicalLabels();
  drawAirports();

  // EGAA reference point.
  tft.drawCircle(cx, cy, 4, WHITE);
  tft.drawFastHLine(cx - 7, cy, 14, WHITE);
  tft.drawFastVLine(cx, cy - 7, 14, WHITE);

  tft.setTextColor(WHITE, BG);
  tft.drawString("N", MAP_RIGHT - 10, MAP_TOP + 4, 1);

  // Map scale indicator.
  tft.drawFastHLine(
    MAP_LEFT + 8, MAP_BOTTOM - 9, 30, GREY
  );
  tft.drawFastVLine(
    MAP_LEFT + 8, MAP_BOTTOM - 12, 6, GREY
  );
  tft.drawFastVLine(
    MAP_LEFT + 38, MAP_BOTTOM - 12, 6, GREY
  );
  tft.setTextColor(GREY, BG);
  tft.drawString("25KM", MAP_LEFT + 43, MAP_BOTTOM - 14, 1);

  // Traffic data panel.
  tft.drawFastVLine(197, 34, 182, GREY);

  tft.setTextColor(GREEN, BG);
  tft.drawString("TRAFFIC", 204, 40, 1);
  tft.drawFastHLine(203, 52, 111, GREY);
}


// ==========================================
// TOUCH-DRAG LABEL STATE
// ==========================================
const int MAX_LABELS = 40;
struct SavedLabel { String hex; int x, y; bool manual; };
struct VisibleLabel { String hex; int x, y, w, h; int anchorX, anchorY; };
SavedLabel savedLabels[MAX_LABELS];
VisibleLabel visibleLabels[MAX_LABELS];
int visibleLabelCount = 0;
int draggedLabel = -1, dragOffsetX = 0, dragOffsetY = 0;
bool touchWasDown = false;
bool dragMoved = false;
unsigned long lastDragRedraw = 0;
JsonDocument latestAircraftDoc;
String selectedHex = "";
String selectedCallsign = "";
String selectedType = "";
String selectedAltitude = "";
String selectedSpeed = "";
String selectedHeading = "";
String selectedRegistration = "";
String selectedSquawk = "";
struct VisibleTarget { String hex; int x, y; };
VisibleTarget visibleTargets[MAX_LABELS];
int visibleTargetCount = 0;
int touchStartX = 0, touchStartY = 0;
bool touchStartedOnLabel = false;

int findSavedLabel(const String &hex) {
  if (!hex.length()) return -1;
  for (int i=0;i<MAX_LABELS;i++) if (savedLabels[i].hex == hex) return i;
  for (int i=0;i<MAX_LABELS;i++) if (!savedLabels[i].hex.length()) {
    savedLabels[i].hex=hex; savedLabels[i].manual=false; return i;
  }
  return -1;
}

// ==========================================
// DRAW AIRCRAFT DATA
// ==========================================

void drawAircraftData(JsonDocument& doc) {

  JsonArray aircraft = doc["ac"].as<JsonArray>();
  aircraftCount = aircraft.size();

  drawRadarBackground();

  tft.setTextColor(GREEN, BG);
  tft.drawNumber(aircraftCount, 204, 70, 4);

  float closestDistance = 9999;
  String closestCallsign = "NONE";
  String closestType = "---";
  String closestAltitude = "---";
  String closestSpeed = "---";

  // Compact three-line labels:
  // callsign / altitude-hundreds + groundspeed / aircraft type.
  // Label rectangles are collision-tested before drawing.
  int labelX[MAX_LABELS];
  int labelY[MAX_LABELS];
  int labelW[MAX_LABELS];
  int labelH[MAX_LABELS];
  int anchorX[MAX_LABELS];
  int anchorY[MAX_LABELS];
  uint16_t labelColour[MAX_LABELS];
  String line1[MAX_LABELS];
  String line2[MAX_LABELS];
  String line3[MAX_LABELS];
  int labelCount = 0;
  visibleLabelCount = 0;
  visibleTargetCount = 0;

  for (JsonObject plane : aircraft) {

    if (plane["lat"].isNull() || plane["lon"].isNull()) {
      continue;
    }

    double lat = plane["lat"].as<double>();
    double lon = plane["lon"].as<double>();

    int x, y;
    if (!geoToScreen(lat, lon, x, y)) {
      continue;
    }

    String hex = plane["hex"] | "";
    String callsign = plane["flight"] | "UNKNOWN";
    callsign.trim();
    if (callsign.length() > 8) {
      callsign = callsign.substring(0, 8);
    }

    float heading = 0;
    if (plane["track"].is<float>() || plane["track"].is<double>()) {
      heading = plane["track"].as<float>();
    } else if (plane["true_heading"].is<float>() ||
               plane["true_heading"].is<double>()) {
      heading = plane["true_heading"].as<float>();
    }

    drawAircraft(x, y, heading, callsign);
    if (visibleTargetCount < MAX_LABELS) {
      visibleTargets[visibleTargetCount++] = {hex, x, y};
    }

    JsonVariant alt = plane["alt_baro"];
    int altitudeFeet = -1;
    bool onGround = false;

    if (alt.is<const char*>()) {
      String altString = alt.as<const char*>();
      onGround = (altString == "ground");
    } else if (!alt.isNull()) {
      altitudeFeet = alt.as<int>();
    }

    String altitudeHundreds = "---";
    if (onGround) {
      altitudeHundreds = "GND";
    } else if (altitudeFeet >= 0) {
      char altBuffer[5];
      snprintf(altBuffer, sizeof(altBuffer), "%03d",
               altitudeFeet / 100);
      altitudeHundreds = String(altBuffer);
    }

    int speed = plane["gs"] | 0;
    if (speed > 999) speed = 999;

    char dataBuffer[12];
    snprintf(dataBuffer, sizeof(dataBuffer), "%s/%03d",
             altitudeHundreds.c_str(), speed);

    String type = plane["t"] | "---";
    if (type.length() > 4) type = type.substring(0, 4);

    String a = callsign;
    String b = String(dataBuffer);
    String d = type;

    // All three lines are deliberately short enough for the map.
    int longest = max((int)a.length(),
                  max((int)b.length(), (int)d.length()));
    int boxW = longest * 6 + 4;
    const int boxH = 25;

    // Label colours inspired by the reference radar:
    // green for normal traffic, cyan for high-level traffic,
    // yellow for ground/low-level targets, white if altitude unknown.
    uint16_t textColour = GREEN;
    if (onGround || (altitudeFeet >= 0 && altitudeFeet < 10000)) {
      textColour = 0xFFE0; // TFT yellow
    } else if (altitudeFeet >= 30000) {
      textColour = CYAN;
    } else if (altitudeFeet < 0) {
      textColour = WHITE;
    }

    // Try several positions around the target.
    int candidates[8][2] = {
      {x + 9,        y - boxH - 3},
      {x + 9,        y + 4},
      {x - boxW - 9, y - boxH - 3},
      {x - boxW - 9, y + 4},
      {x - boxW / 2, y - boxH - 11},
      {x - boxW / 2, y + 11},
      {x + 13,       y - boxH / 2},
      {x - boxW - 13,y - boxH / 2}
    };

    int chosenX = -1;
    int chosenY = -1;

    for (int candidate = 0; candidate < 8; candidate++) {

      int lx = candidates[candidate][0];
      int ly = candidates[candidate][1];

      if (lx < MAP_LEFT + 2 || ly < MAP_TOP + 2 ||
          lx + boxW > MAP_RIGHT - 2 ||
          ly + boxH > MAP_BOTTOM - 2) {
        continue;
      }

      bool collision = false;

      for (int j = 0; j < labelCount; j++) {
        bool overlaps =
          lx < labelX[j] + labelW[j] + 3 &&
          lx + boxW + 3 > labelX[j] &&
          ly < labelY[j] + labelH[j] + 3 &&
          ly + boxH + 3 > labelY[j];

        if (overlaps) {
          collision = true;
          break;
        }
      }

      if (!collision) {
        chosenX = lx;
        chosenY = ly;
        break;
      }
    }

    int savedIndex = findSavedLabel(hex);
    if (savedIndex >= 0 && savedLabels[savedIndex].manual) {
      chosenX = constrain(savedLabels[savedIndex].x, MAP_LEFT + 2, MAP_RIGHT - boxW - 2);
      chosenY = constrain(savedLabels[savedIndex].y, MAP_TOP + 2, MAP_BOTTOM - boxH - 2);
    }

    if (chosenX >= 0 && labelCount < MAX_LABELS) {
      int i = labelCount++;

      labelX[i] = chosenX;
      labelY[i] = chosenY;
      labelW[i] = boxW;
      labelH[i] = boxH;
      anchorX[i] = x;
      anchorY[i] = y;
      labelColour[i] = textColour;
      line1[i] = a;
      line2[i] = b;
      line3[i] = d;
      if (visibleLabelCount < MAX_LABELS) {
        VisibleLabel &v = visibleLabels[visibleLabelCount++];
        v.hex=hex; v.x=chosenX; v.y=chosenY; v.w=boxW; v.h=boxH;
        v.anchorX=x; v.anchorY=y;
      }
    }

    // Nearest aircraft summary.
    float distance = distanceNM(lat, lon);
    if (distance < closestDistance) {

      closestDistance = distance;
      closestCallsign = callsign;
      closestType = plane["t"] | "---";

      if (alt.is<const char*>()) {
        closestAltitude = alt.as<const char*>();
      } else if (!alt.isNull()) {
        closestAltitude = String(alt.as<int>()) + " FT";
      } else {
        closestAltitude = "---";
      }

      closestSpeed = String(speed) + " KT";
    }
  }

  // Draw labels after plotting all aircraft symbols.
  for (int i = 0; i < labelCount; i++) {

    int centreX = labelX[i] + labelW[i] / 2;
    int centreY = labelY[i] + labelH[i] / 2;

    tft.drawLine(
      anchorX[i], anchorY[i],
      centreX, centreY,
      GREY
    );

    // Small dark backing for readability.
    tft.fillRect(
      labelX[i], labelY[i],
      labelW[i], labelH[i],
      BG
    );

    tft.setTextColor(labelColour[i], BG);
    tft.drawString(line1[i], labelX[i], labelY[i], 1);
    tft.drawString(line2[i], labelX[i], labelY[i] + 8, 1);
    tft.drawString(line3[i], labelX[i], labelY[i] + 16, 1);
  }

  // Selected aircraft details in the traffic panel.
  tft.fillRect(201, 54, 116, 148, BG);
  if (selectedHex.length()) {
    bool found = false;
    for (JsonObject plane : aircraft) {
      String hex = plane["hex"] | "";
      if (hex != selectedHex) continue;
      found = true;
      selectedCallsign = String(plane["flight"] | "NO CALL");
      selectedCallsign.trim();
      selectedType = String(plane["t"] | "---");
      selectedRegistration = String(plane["r"] | "---");
      selectedSquawk = String(plane["squawk"] | "----");
      selectedSpeed = String((int)(plane["gs"] | 0)) + " KT";
      float selectedHdg = 0;
      if (!plane["track"].isNull()) selectedHdg = plane["track"].as<float>();
      else if (!plane["true_heading"].isNull()) selectedHdg = plane["true_heading"].as<float>();
      selectedHeading = String((int)selectedHdg) + " DEG";
      JsonVariant av = plane["alt_baro"];
      selectedAltitude = av.is<const char*>() ? String(av.as<const char*>()) :
                         (av.isNull() ? String("---") : String(av.as<int>()) + " FT");
      break;
    }
    if (!found) selectedHex = "";
  }

  if (selectedHex.length()) {
    tft.setTextColor(CYAN, BG);
    tft.drawString("SELECTED", 204, 58, 1);
    tft.setTextColor(WHITE, BG);
    tft.drawString(selectedCallsign.substring(0, 10), 204, 70, 1);
    tft.setTextColor(GREEN, BG);
    tft.drawString(selectedType.substring(0, 8), 204, 83, 1);
    tft.setTextColor(GREY, BG);
    tft.drawString("ALT " + selectedAltitude, 204, 98, 1);
    tft.drawString("SPD " + selectedSpeed, 204, 111, 1);
    tft.drawString("HDG " + selectedHeading, 204, 124, 1);
    tft.drawString("REG " + selectedRegistration, 204, 137, 1);
    tft.drawString("SQK " + selectedSquawk, 204, 150, 1);
    tft.drawString("HEX " + selectedHex, 204, 163, 1);
    tft.setTextColor(CYAN, BG);
    tft.drawString("TAP TARGET TO CLEAR", 204, 188, 1);
  } else {
    tft.setTextColor(GREY, BG);
    tft.drawString("AIRCRAFT", 204, 60, 1);
    tft.setTextColor(GREEN, BG);
    tft.drawNumber(aircraftCount, 204, 76, 4);
    tft.setTextColor(GREY, BG);
    tft.drawString("Tap a target", 204, 100, 1);
    tft.drawString("for details", 204, 112, 1);
  }

  tft.fillRect(0, 225, 320, 15, BG);
  tft.setTextColor(GREEN, BG);
  tft.drawString("EGAA CENTRE", 7, 226, 1);

  tft.setTextColor(WHITE, BG);
  tft.drawString("ADS-B LIVE", 244, 226, 1);
}

// ==========================================
// ==========================================
// API FETCH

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

    latestAircraftDoc.clear();

    DeserializationError error =
      deserializeJson(latestAircraftDoc, payload);

    if (!error && latestAircraftDoc["ac"].is<JsonArray>()) {

      drawAircraftData(latestAircraftDoc);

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

struct TouchSample { float rx; float ry; };
TouchSample touchCorners[3];
bool touchCalibrated = false;
float touchAX,touchBX,touchCX,touchAY,touchBY,touchCY;
bool readRawTouch(uint16_t &rx,uint16_t &ry) {
  if (!touch.tirqTouched() || !touch.touched()) return false;
  TS_Point p=touch.getPoint(); rx=p.x; ry=p.y; return true;
}
void waitForTouchRelease() {
  uint16_t rx,ry; while(readRawTouch(rx,ry)) delay(10); delay(160);
}
void runTouchCalibration() {
  const int px[3]={24,296,24}, py[3]={42,42,216};
  tft.fillScreen(BG); tft.setTextColor(WHITE,BG);
  tft.drawCentreString("TOUCH CALIBRATION",160,8,2);
  tft.setTextColor(CYAN,BG); tft.drawCentreString("Tap each target",160,30,1);
  for(int i=0;i<3;i++) {
    tft.fillCircle(px[i],py[i],9,GREY); tft.drawCircle(px[i],py[i],12,GREEN);
    tft.setTextColor(WHITE,BG); tft.drawCentreString(String(i+1),px[i],py[i]-4,1);
    uint32_t sx=0,sy=0; int n=0; uint16_t rx=0,ry=0;
    while(!readRawTouch(rx,ry)) delay(10); delay(80);
    for(int j=0;j<10;j++){if(readRawTouch(rx,ry)){sx+=rx;sy+=ry;n++;}delay(12);}
    if(!n){sx=rx;sy=ry;n=1;}
    touchCorners[i].rx=(float)sx/n; touchCorners[i].ry=(float)sy/n;
    tft.fillCircle(px[i],py[i],9,GREEN); waitForTouchRelease();
  }
  float x1=touchCorners[0].rx,y1=touchCorners[0].ry;
  float x2=touchCorners[1].rx,y2=touchCorners[1].ry;
  float x3=touchCorners[2].rx,y3=touchCorners[2].ry;
  float det=x1*(y2-y3)+x2*(y3-y1)+x3*(y1-y2);
  if(fabs(det)<100.0f){touchCalibrated=false;tft.fillScreen(BG);tft.setTextColor(ORANGE,BG);tft.drawCentreString("CALIBRATION FAILED",160,100,2);delay(2000);return;}
  float sx1=px[0],sx2=px[1],sx3=px[2],sy1=py[0],sy2=py[1],sy3=py[2];
  touchAX=(sx1*(y2-y3)+sx2*(y3-y1)+sx3*(y1-y2))/det;
  touchBX=(sx1*(x3-x2)+sx2*(x1-x3)+sx3*(x2-x1))/det;
  touchCX=(sx1*(x2*y3-x3*y2)+sx2*(x3*y1-x1*y3)+sx3*(x1*y2-x2*y1))/det;
  touchAY=(sy1*(y2-y3)+sy2*(y3-y1)+sy3*(y1-y2))/det;
  touchBY=(sy1*(x3-x2)+sy2*(x1-x3)+sy3*(x2-x1))/det;
  touchCY=(sy1*(x2*y3-x3*y2)+sy2*(x3*y1-x1*y3)+sy3*(x1*y2-x2*y1))/det;
  touchCalibrated=true; tft.fillScreen(BG); tft.setTextColor(GREEN,BG);
  tft.drawCentreString("TOUCH READY",160,100,2); delay(700);
}
bool getTouchPosition(int &x,int &y) {
  if(!touchCalibrated)return false; uint16_t rx,ry;
  if(!readRawTouch(rx,ry))return false;
  x=constrain((int)(touchAX*rx+touchBX*ry+touchCX),0,319);
  y=constrain((int)(touchAY*rx+touchBY*ry+touchCY),0,239); return true;
}
void handleLabelTouch() {
  int tx, ty;
  bool down = getTouchPosition(tx, ty);

  if (down && !touchWasDown) {
    touchStartX = tx;
    touchStartY = ty;
    draggedLabel = -1;
    touchStartedOnLabel = false;
    dragMoved = false;

    for (int i = visibleLabelCount - 1; i >= 0; i--) {
      VisibleLabel &v = visibleLabels[i];
      if (tx >= v.x && tx <= v.x + v.w && ty >= v.y && ty <= v.y + v.h) {
        draggedLabel = i;
        touchStartedOnLabel = true;
        dragOffsetX = tx - v.x;
        dragOffsetY = ty - v.y;
        break;
      }
    }
  }

  if (down && draggedLabel >= 0 && draggedLabel < visibleLabelCount) {
    VisibleLabel &v = visibleLabels[draggedLabel];
    if (abs(tx - touchStartX) > 4 || abs(ty - touchStartY) > 4) dragMoved = true;
    if (dragMoved && millis() - lastDragRedraw > 110) {
      lastDragRedraw = millis();
      int nx = constrain(tx - dragOffsetX, MAP_LEFT + 2, MAP_RIGHT - v.w - 2);
      int ny = constrain(ty - dragOffsetY, MAP_TOP + 2, MAP_BOTTOM - v.h - 2);
      int si = findSavedLabel(v.hex);
      if (si >= 0) {
        savedLabels[si].x = nx;
        savedLabels[si].y = ny;
        savedLabels[si].manual = true;
        drawAircraftData(latestAircraftDoc);
      }
    }
  }

  if (!down && touchWasDown) {
    if (!touchStartedOnLabel) {
      // Tap an aircraft symbol to select it; tap the selected symbol again to clear.
      int best = -1, bestD2 = 13 * 13;
      for (int i = 0; i < visibleTargetCount; i++) {
        int dx = touchStartX - visibleTargets[i].x;
        int dy = touchStartY - visibleTargets[i].y;
        int d2 = dx * dx + dy * dy;
        if (d2 < bestD2) { bestD2 = d2; best = i; }
      }
      if (best >= 0) {
        String hitHex = visibleTargets[best].hex;
        selectedHex = (selectedHex == hitHex) ? "" : hitHex;
        drawAircraftData(latestAircraftDoc);
      }
    } else if (!dragMoved) {
      // A short tap on a label selects its associated aircraft.
      if (draggedLabel >= 0 && draggedLabel < visibleLabelCount) {
        selectedHex = visibleLabels[draggedLabel].hex;
        drawAircraftData(latestAircraftDoc);
      }
    }
    draggedLabel = -1;
    dragMoved = false;
    touchStartedOnLabel = false;
  }
  touchWasDown = down;
}

// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(BG);

  touchSPI.begin(TOUCH_SCK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
  touch.begin(touchSPI);
  touch.setRotation(0);

  runTouchCalibration();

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
  handleLabelTouch();
  if(millis()-lastUpdate>=REFRESH_INTERVAL){
    lastUpdate=millis();
    fetchAircraft();
  }
}
