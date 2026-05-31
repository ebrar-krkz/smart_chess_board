#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketsServer_Generic.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

// -------------------- Pin ayarlari --------------------

const uint8_t MUX_S0 = 16;
const uint8_t MUX_S1 = 17;
const uint8_t MUX_S2 = 18;
const uint8_t MUX_S3 = 19;

const uint8_t MUX_SIG[4] = {25, 26, 27, 14};

const uint8_t LED_PIN = 5;
const uint8_t BUZZER_PIN = 23;

const uint8_t OLED_ADDR = 0x3C;
const uint8_t SCREEN_WIDTH = 128;
const uint8_t SCREEN_HEIGHT = 64;

const bool HALL_ACTIVE_LOW = true;
const uint16_t SENSOR_SCAN_DELAY_US = 80;
const uint16_t DEBOUNCE_MS = 45;

const char* WIFI_SSID = "Ebrar";
const char* WIFI_PASS = "12345678";

WebSocketsServer webSocket = WebSocketsServer(81);

// Terfi secimi. Hall sensor tas turunu okuyamadigi icin buradan secilir.
// Gecerli degerler: 'Q', 'R', 'B', 'N'
char PROMOTION_CHOICE = 'Q';

// -------------------- LED/OLED --------------------

Adafruit_NeoPixel leds(64, LED_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

uint32_t C_OFF, C_WHITE, C_GREEN, C_RED, C_BLUE, C_YELLOW, C_PURPLE;

// -------------------- Tahta modeli --------------------

char board[64] = {
  'r','n','b','q','k','b','n','r',
  'p','p','p','p','p','p','p','p',
  '.','.','.','.','.','.','.','.',
  '.','.','.','.','.','.','.','.',
  '.','.','.','.','.','.','.','.',
  '.','.','.','.','.','.','.','.',
  'P','P','P','P','P','P','P','P',
  'R','N','B','Q','K','B','N','R'
};

bool occ[64];
bool lastStableOcc[64];
bool rawPrevOcc[64];
unsigned long rawChangedAt[64];

bool whiteTurn = true;

bool whiteKingMoved = false;
bool blackKingMoved = false;
bool whiteRookAMoved = false;
bool whiteRookHMoved = false;
bool blackRookAMoved = false;
bool blackRookHMoved = false;

int enPassantTarget = -1;
int enPassantPawnSq = -1;

enum GameState {
  WAITING_PICK,
  WAITING_DROP,
  WAITING_CAPTURE_SOURCE,
  WAITING_CAPTURE_DROP,
  WAITING_CASTLE_ROOK_PICK,
  WAITING_CASTLE_ROOK_DROP,
  WAITING_ENPASSANT_CAPTURE_REMOVE,
  GAME_OVER
};

GameState state = WAITING_PICK;

int selectedFrom = -1;
int pendingCaptureSq = -1;
int castleRookFrom = -1;
int castleRookTo = -1;
int castleKingFrom = -1;
int castleKingTo = -1;
int enPassantPendingCapture = -1;
int enPassantMoveFrom = -1;
int enPassantMoveTo = -1;
char enPassantMovedPiece = '.';
bool legalDest[64];

struct MoveInfo {
  bool legal;
  bool castle;
  bool enPassant;
  int rookFrom;
  int rookTo;
  int epCapturedSq;
};

// -------------------- Yardimci fonksiyonlar --------------------

int rowOf(int sq) { return sq / 8; }
int colOf(int sq) { return sq % 8; }
bool isWhitePiece(char p) { return p >= 'A' && p <= 'Z'; }
bool isBlackPiece(char p) { return p >= 'a' && p <= 'z'; }
bool isOwnPiece(char p, bool white) { return white ? isWhitePiece(p) : isBlackPiece(p); }
bool isEnemyPiece(char p, bool white) { return white ? isBlackPiece(p) : isWhitePiece(p); }
char lowerPiece(char p) { return (p >= 'A' && p <= 'Z') ? char(p + 32) : p; }

char promotionPieceFor(bool white) {
  char p = PROMOTION_CHOICE;
  if (p != 'Q' && p != 'R' && p != 'B' && p != 'N') p = 'Q';
  return white ? p : char(p + 32);
}

void squareName(int sq, char *out) {
  out[0] = char('a' + colOf(sq));
  out[1] = char('8' - rowOf(sq));
  out[2] = '\0';
}

const char* pieceName(char p) {
  switch (p) {
    case 'P': return "white_pawn";
    case 'R': return "white_rook";
    case 'N': return "white_knight";
    case 'B': return "white_bishop";
    case 'Q': return "white_queen";
    case 'K': return "white_king";
    case 'p': return "black_pawn";
    case 'r': return "black_rook";
    case 'n': return "black_knight";
    case 'b': return "black_bishop";
    case 'q': return "black_queen";
    case 'k': return "black_king";
    default: return "unknown";
  }
}

void showMessage(const char *line1, const char *line2 = "", const char *line3 = "");

void sendStatusToApp(const char* status) {
  String json = "{";
  json += "\"type\":\"status\",";
  json += "\"status\":\"" + String(status) + "\",";
  json += "\"turn\":\"" + String(whiteTurn ? "white" : "black") + "\"";
  json += "}";
  webSocket.broadcastTXT(json);
  Serial.println(json);
}

void sendMoveToApp(int from, int to, char movedPiece, const char* status = "active") {
  char fromName[3];
  char toName[3];
  squareName(from, fromName);
  squareName(to, toName);

  bool movedWhite = isWhitePiece(movedPiece);
  String json = "{";
  json += "\"type\":\"move\",";
  json += "\"from\":\"" + String(fromName) + "\",";
  json += "\"to\":\"" + String(toName) + "\",";
  json += "\"piece\":\"" + String(pieceName(movedPiece)) + "\",";
  json += "\"side\":\"" + String(movedWhite ? "white" : "black") + "\",";
  json += "\"turn\":\"" + String(movedWhite ? "black" : "white") + "\",";
  json += "\"status\":\"" + String(status) + "\"";
  json += "}";

  webSocket.broadcastTXT(json);
  Serial.println(json);
}

void handleAppCommand(String msg) {
  if (msg.indexOf("\"type\":\"reset\"") >= 0) {
    ESP.restart();
  }

  if (msg.indexOf("\"type\":\"led\"") >= 0) {
    int valueIndex = msg.indexOf("\"value\":");
    if (valueIndex >= 0) {
      int brightness = msg.substring(valueIndex + 8).toInt();
      brightness = constrain(brightness, 0, 100);
      leds.setBrightness(map(brightness, 0, 100, 0, 120));
      leds.show();
    }
  }

  if (msg.indexOf("\"type\":\"sound\"") >= 0) {
    bool enabled = msg.indexOf("\"enabled\":true") >= 0;
    if (enabled) beep(1600, 60);
    sendStatusToApp(enabled ? "sound_on" : "sound_off");
  }

  if (msg.indexOf("\"type\":\"calibration\"") >= 0) {
    sendStatusToApp("calibrated");
  }

  if (msg.indexOf("\"type\":\"analyze\"") >= 0) {
    sendStatusToApp("analyze");
  }
}

void onWebSocketEvent(uint8_t clientId, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_CONNECTED) {
    IPAddress ip = webSocket.remoteIP(clientId);
    Serial.printf("Telefon baglandi: %u / %s\n", clientId, ip.toString().c_str());
    webSocket.sendTXT(clientId, "{\"type\":\"status\",\"status\":\"ready\",\"turn\":\"white\"}");
    showMessage("Telefon baglandi", WiFi.localIP().toString().c_str(), "Port: 81");
  }

  if (type == WStype_DISCONNECTED) {
    Serial.printf("Telefon ayrildi: %u\n", clientId);
    showMessage("Telefon ayrildi");
  }

  if (type == WStype_TEXT) {
    handleAppCommand(String((char*)payload));
  }
}

void startWiFiAndWebSocket() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  showMessage("Wi-Fi baglaniyor", WIFI_SSID);

  Serial.print("Wi-Fi baglaniyor");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("ESP32 IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("WebSocket portu: 81");

  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);

  showMessage("Wi-Fi baglandi", WiFi.localIP().toString().c_str(), "Port: 81");
  delay(1200);
}

void setMuxChannel(uint8_t ch) {
  digitalWrite(MUX_S0, ch & 0x01);
  digitalWrite(MUX_S1, ch & 0x02);
  digitalWrite(MUX_S2, ch & 0x04);
  digitalWrite(MUX_S3, ch & 0x08);
}

void beep(uint16_t freq, uint16_t ms) {
  tone(BUZZER_PIN, freq, ms);
  delay(ms);
  noTone(BUZZER_PIN);
}

void beepOk() { beep(1800, 80); }

void beepError() {
  for (int i = 0; i < 3; i++) {
    beep(900, 70);
    delay(45);
  }
}

void beepMate() { beep(1200, 450); }

void clearLeds() {
  for (int i = 0; i < 64; i++) leds.setPixelColor(i, C_OFF);
  leds.show();
}

void showMessage(const char *line1, const char *line2, const char *line3) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(line1);
  display.println();
  display.println(line2);
  display.println(line3);
  display.display();
}

void showTurn() {
  showMessage(whiteTurn ? "Sira Beyazda" : "Sira Siyahta");
  sendStatusToApp(whiteTurn ? "white_turn" : "black_turn");
}

void resetLegalDests() {
  for (int i = 0; i < 64; i++) legalDest[i] = false;
}

void resetMoveStateOnly() {
  selectedFrom = -1;
  pendingCaptureSq = -1;
  castleRookFrom = -1;
  castleRookTo = -1;
  castleKingFrom = -1;
  castleKingTo = -1;
  enPassantPendingCapture = -1;
   enPassantMoveFrom = -1;
  enPassantMoveTo = -1;
  enPassantMovedPiece = '.';
  resetLegalDests();
}

// -------------------- Sensor okuma --------------------

void readRawOccupancy(bool out[64]) {
  for (uint8_t ch = 0; ch < 16; ch++) {
    setMuxChannel(ch);
    delayMicroseconds(SENSOR_SCAN_DELAY_US);

    for (uint8_t mux = 0; mux < 4; mux++) {
      int sq = mux * 16 + ch;
      int value = digitalRead(MUX_SIG[mux]);
      out[sq] = HALL_ACTIVE_LOW ? (value == LOW) : (value == HIGH);
    }
  }
}

void updateDebouncedOccupancy() {
  bool raw[64];
  readRawOccupancy(raw);
  unsigned long now = millis();

  for (int i = 0; i < 64; i++) {
    if (raw[i] != rawPrevOcc[i]) {
      rawPrevOcc[i] = raw[i];
      rawChangedAt[i] = now;
    }

    if ((now - rawChangedAt[i]) >= DEBOUNCE_MS) {
      occ[i] = rawPrevOcc[i];
    }
  }
}

// -------------------- Satranc kurallari --------------------

bool pathClear(const char b[64], int from, int to) {
  int fr = rowOf(from), fc = colOf(from);
  int tr = rowOf(to), tc = colOf(to);
  int dr = (tr > fr) ? 1 : (tr < fr ? -1 : 0);
  int dc = (tc > fc) ? 1 : (tc < fc ? -1 : 0);

  int r = fr + dr;
  int c = fc + dc;
  while (r != tr || c != tc) {
    if (b[r * 8 + c] != '.') return false;
    r += dr;
    c += dc;
  }
  return true;
}

bool basicPieceMove(const char b[64], int from, int to, bool white, bool includeEnPassant) {
  if (from < 0 || from >= 64 || to < 0 || to >= 64 || from == to) return false;

  char p = b[from];
  char target = b[to];
  if (!isOwnPiece(p, white)) return false;
  if (isOwnPiece(target, white)) return false;

  int fr = rowOf(from), fc = colOf(from);
  int tr = rowOf(to), tc = colOf(to);
  int dr = tr - fr;
  int dc = tc - fc;
  char lp = lowerPiece(p);

  if (lp == 'p') {
    int dir = white ? -1 : 1;
    int startRow = white ? 6 : 1;

    if (dc == 0 && dr == dir && target == '.') return true;
    if (dc == 0 && dr == 2 * dir && fr == startRow && target == '.') {
      int mid = (fr + dir) * 8 + fc;
      return b[mid] == '.';
    }
    if (abs(dc) == 1 && dr == dir && isEnemyPiece(target, white)) return true;
    if (includeEnPassant && abs(dc) == 1 && dr == dir && to == enPassantTarget) return true;
    return false;
  }

  if (lp == 'n') return (abs(dr) == 2 && abs(dc) == 1) || (abs(dr) == 1 && abs(dc) == 2);
  if (lp == 'b') return abs(dr) == abs(dc) && pathClear(b, from, to);
  if (lp == 'r') return (dr == 0 || dc == 0) && pathClear(b, from, to);
  if (lp == 'q') return ((dr == 0 || dc == 0) || abs(dr) == abs(dc)) && pathClear(b, from, to);
  if (lp == 'k') return abs(dr) <= 1 && abs(dc) <= 1;

  return false;
}

bool squareAttackedBy(const char b[64], int sq, bool attackerWhite) {
  int sr = rowOf(sq), sc = colOf(sq);

  for (int from = 0; from < 64; from++) {
    char p = b[from];
    if (!isOwnPiece(p, attackerWhite)) continue;

    int fr = rowOf(from), fc = colOf(from);
    int dr = sr - fr;
    int dc = sc - fc;
    char lp = lowerPiece(p);

    if (lp == 'p') {
      int dir = attackerWhite ? -1 : 1;
      if (dr == dir && abs(dc) == 1) return true;
      continue;
    }

    if (lp == 'k') {
      if (abs(dr) <= 1 && abs(dc) <= 1) return true;
      continue;
    }

    if (basicPieceMove(b, from, sq, attackerWhite, false)) return true;
  }

  return false;
}

int findKing(const char b[64], bool white) {
  char k = white ? 'K' : 'k';
  for (int i = 0; i < 64; i++) {
    if (b[i] == k) return i;
  }
  return -1;
}

bool inCheck(const char b[64], bool white) {
  int k = findKing(b, white);
  if (k < 0) return true;
  return squareAttackedBy(b, k, !white);
}

bool castleAllowed(const char b[64], bool white, bool kingSide) {
  if (white) {
    if (whiteKingMoved) return false;
    if (kingSide && whiteRookHMoved) return false;
    if (!kingSide && whiteRookAMoved) return false;
  } else {
    if (blackKingMoved) return false;
    if (kingSide && blackRookHMoved) return false;
    if (!kingSide && blackRookAMoved) return false;
  }

  int kingFrom = white ? 60 : 4;
  int rookFrom = white ? (kingSide ? 63 : 56) : (kingSide ? 7 : 0);
  int step1 = kingSide ? kingFrom + 1 : kingFrom - 1;
  int step2 = kingSide ? kingFrom + 2 : kingFrom - 2;

  if (b[kingFrom] != (white ? 'K' : 'k')) return false;
  if (b[rookFrom] != (white ? 'R' : 'r')) return false;
  if (inCheck(b, white)) return false;

  if (kingSide) {
    if (b[kingFrom + 1] != '.' || b[kingFrom + 2] != '.') return false;
  } else {
    if (b[kingFrom - 1] != '.' || b[kingFrom - 2] != '.' || b[kingFrom - 3] != '.') return false;
  }

  if (squareAttackedBy(b, step1, !white)) return false;
  if (squareAttackedBy(b, step2, !white)) return false;

  return true;
}

MoveInfo getMoveInfo(int from, int to, bool white) {
  MoveInfo m;
  m.legal = false;
  m.castle = false;
  m.enPassant = false;
  m.rookFrom = -1;
  m.rookTo = -1;
  m.epCapturedSq = -1;

  char p = board[from];
  if (!isOwnPiece(p, white)) return m;

  if (lowerPiece(p) == 'k' && abs(colOf(to) - colOf(from)) == 2 && rowOf(from) == rowOf(to)) {
    bool kingSide = colOf(to) > colOf(from);
    if (castleAllowed(board, white, kingSide)) {
      char tmp[64];
      memcpy(tmp, board, 64);
      tmp[to] = tmp[from];
      tmp[from] = '.';
      if (!inCheck(tmp, white)) {
        m.legal = true;
        m.castle = true;
        m.rookFrom = white ? (kingSide ? 63 : 56) : (kingSide ? 7 : 0);
        m.rookTo = white ? (kingSide ? 61 : 59) : (kingSide ? 5 : 3);
      }
    }
    return m;
  }

  if (!basicPieceMove(board, from, to, white, true)) return m;

  char tmp[64];
  memcpy(tmp, board, 64);

  bool ep = false;
  int epCap = -1;
  if (lowerPiece(p) == 'p' && to == enPassantTarget && board[to] == '.') {
    ep = true;
    epCap = enPassantPawnSq;
    tmp[epCap] = '.';
  }

  tmp[to] = tmp[from];
  tmp[from] = '.';
  if (tmp[to] == 'P' && rowOf(to) == 0) tmp[to] = promotionPieceFor(true);
  if (tmp[to] == 'p' && rowOf(to) == 7) tmp[to] = promotionPieceFor(false);

  if (inCheck(tmp, white)) return m;

  m.legal = true;
  m.enPassant = ep;
  m.epCapturedSq = epCap;
  return m;
}

void updateCastlingRightsFromMove(int from, int to, char moved) {
  if (moved == 'K') whiteKingMoved = true;
  if (moved == 'k') blackKingMoved = true;
  if (from == 56 || to == 56) whiteRookAMoved = true;
  if (from == 63 || to == 63) whiteRookHMoved = true;
  if (from == 0 || to == 0) blackRookAMoved = true;
  if (from == 7 || to == 7) blackRookHMoved = true;
}

void applyNormalMoveToBoard(int from, int to, MoveInfo m) {
  char moved = board[from];
  if (m.enPassant) board[m.epCapturedSq] = '.';

  board[to] = board[from];
  board[from] = '.';

  if (board[to] == 'P' && rowOf(to) == 0) board[to] = promotionPieceFor(true);
  if (board[to] == 'p' && rowOf(to) == 7) board[to] = promotionPieceFor(false);

  updateCastlingRightsFromMove(from, to, moved);

  enPassantTarget = -1;
  enPassantPawnSq = -1;
  if (lowerPiece(moved) == 'p' && abs(rowOf(to) - rowOf(from)) == 2) {
    enPassantTarget = ((rowOf(from) + rowOf(to)) / 2) * 8 + colOf(from);
    enPassantPawnSq = to;
  }
}

void applyCastleKingOnly(int from, int to, MoveInfo m) {
  char moved = board[from];
  board[to] = board[from];
  board[from] = '.';
  updateCastlingRightsFromMove(from, to, moved);
  castleRookFrom = m.rookFrom;
  castleRookTo = m.rookTo;
  castleKingFrom = from;
  castleKingTo = to;
  enPassantTarget = -1;
  enPassantPawnSq = -1;
}

void applyCastleRookOnly() {
  board[castleRookTo] = board[castleRookFrom];
  board[castleRookFrom] = '.';
}

bool hasAnyLegalMove(bool white) {
  for (int from = 0; from < 64; from++) {
    if (!isOwnPiece(board[from], white)) continue;
    for (int to = 0; to < 64; to++) {
      if (getMoveInfo(from, to, white).legal) return true;
    }
  }
  return false;
}

int findCheckingAttacker(bool checkedWhite) {
  int kingSq = findKing(board, checkedWhite);
  for (int from = 0; from < 64; from++) {
    if (!isOwnPiece(board[from], !checkedWhite)) continue;
    if (basicPieceMove(board, from, kingSq, !checkedWhite, false)) return from;
  }
  return -1;
}

void markLineBetween(int from, int to, uint32_t color) {
  if (from < 0 || to < 0) return;
  int fr = rowOf(from), fc = colOf(from);
  int tr = rowOf(to), tc = colOf(to);
  int dr = (tr > fr) ? 1 : (tr < fr ? -1 : 0);
  int dc = (tc > fc) ? 1 : (tc < fc ? -1 : 0);

  if (!((dr == 0) || (dc == 0) || (abs(tr - fr) == abs(tc - fc)))) return;

  int r = fr + dr;
  int c = fc + dc;
  while (r != tr || c != tc) {
    leds.setPixelColor(r * 8 + c, color);
    r += dr;
    c += dc;
  }
}

void computeLegalDests(int from) {
  resetLegalDests();
  for (int to = 0; to < 64; to++) {
    legalDest[to] = getMoveInfo(from, to, whiteTurn).legal;
  }
}

void showLegalDests(int from) {
  clearLeds();
  leds.setPixelColor(from, C_BLUE);
  for (int i = 0; i < 64; i++) {
    if (legalDest[i]) leds.setPixelColor(i, C_WHITE);
  }
  leds.show();
}

void showMoveResult(int sq, bool ok) {
  clearLeds();
  leds.setPixelColor(sq, ok ? C_GREEN : C_RED);
  leds.show();
}

void showCheckOrMate() {
  bool sideToMove = whiteTurn;
  int kingSq = findKing(board, sideToMove);

  if (!inCheck(board, sideToMove)) {
    showTurn();
    return;
  }

  int attacker = findCheckingAttacker(sideToMove);
  clearLeds();
  if (attacker >= 0) leds.setPixelColor(attacker, C_PURPLE);
  if (kingSq >= 0) {
    markLineBetween(attacker, kingSq, C_YELLOW);
    leds.setPixelColor(kingSq, C_RED);
  }
  leds.show();

  if (hasAnyLegalMove(sideToMove)) {
    showMessage("SAH", sideToMove ? "Beyaz sah altinda" : "Siyah sah altinda");
    sendStatusToApp("check");
    beepError();
  } else {
    showMessage("SAH MAT", sideToMove ? "Siyah kazandi" : "Beyaz kazandi");
    sendStatusToApp("checkmate");
    beepMate();
    state = GAME_OVER;
  }
}

void finishTurn() {
  whiteTurn = !whiteTurn;
  resetMoveStateOnly();
  showCheckOrMate();
  if (state != GAME_OVER) state = WAITING_PICK;
}

void rejectMove(const char *msg) {
  showMessage("Hatali Hamle", msg);
  sendStatusToApp("illegal");
  beepError();
  clearLeds();
  resetMoveStateOnly();
  state = WAITING_PICK;
  delay(300);
  showTurn();
}

void acceptNormalMove(int from, int to, MoveInfo m) {
  char movedPiece = board[from];
  applyNormalMoveToBoard(from, to, m);
  showMoveResult(to, true);
  beepOk();
  delay(250);
  sendMoveToApp(from, to, movedPiece, "active");
  finishTurn();
}

void acceptCastleKingMove(int from, int to, MoveInfo m) {
  applyCastleKingOnly(from, to, m);
  showMoveResult(to, true);
  beepOk();
  clearLeds();
  leds.setPixelColor(castleRookFrom, C_BLUE);
  leds.setPixelColor(castleRookTo, C_WHITE);
  leds.show();
  showMessage("Rok", "Kaleyi tasiyin");
  state = WAITING_CASTLE_ROOK_PICK;
}

void acceptEnPassantStep(int from, int to, MoveInfo m) {
  enPassantMoveFrom = from;
  enPassantMoveTo = to;
  enPassantMovedPiece = board[from];
  applyNormalMoveToBoard(from, to, m);
  enPassantPendingCapture = m.epCapturedSq;
  clearLeds();
  leds.setPixelColor(to, C_GREEN);
  leds.setPixelColor(enPassantPendingCapture, C_RED);
  leds.show();
  beepOk();
  showMessage("En passant", "Alinan piyonu", "kaldirin");
  state = WAITING_ENPASSANT_CAPTURE_REMOVE;
}

// -------------------- Fiziksel hamle akisi --------------------

void handleRemovedSquare(int sq) {
  char p = board[sq];

  if (state == WAITING_PICK) {
    if (p == '.') return;

    if (isOwnPiece(p, whiteTurn)) {
      selectedFrom = sq;
      computeLegalDests(sq);
      showLegalDests(sq);

      char name[3];
      squareName(sq, name);
      showMessage("Tas kaldirildi", name);
      state = WAITING_DROP;
      return;
    }

    if (isEnemyPiece(p, whiteTurn)) {
      pendingCaptureSq = sq;
      clearLeds();
      leds.setPixelColor(sq, C_YELLOW);
      leds.show();
      showMessage("Rakip tas alindi", "Kendi tasinizi", "kaldirin");
      state = WAITING_CAPTURE_SOURCE;
      return;
    }
  }

  if (state == WAITING_CAPTURE_SOURCE) {
    if (!isOwnPiece(p, whiteTurn)) {
      rejectMove("Sira sizde degil");
      return;
    }

    selectedFrom = sq;
    computeLegalDests(sq);
    if (!legalDest[pendingCaptureSq]) {
      rejectMove("Bu tas alamaz");
      return;
    }

    clearLeds();
    leds.setPixelColor(selectedFrom, C_BLUE);
    leds.setPixelColor(pendingCaptureSq, C_WHITE);
    leds.show();
    showMessage("Alma hamlesi", "Hedef kareye koyun");
    state = WAITING_CAPTURE_DROP;
    return;
  }

  if (state == WAITING_CASTLE_ROOK_PICK) {
    if (sq == castleRookFrom) {
      clearLeds();
      leds.setPixelColor(castleRookTo, C_WHITE);
      leds.show();
      showMessage("Rok", "Kaleyi hedefe koyun");
      state = WAITING_CASTLE_ROOK_DROP;
    } else {
      rejectMove("Yanlis kale");
    }
    return;
  }

  if (state == WAITING_ENPASSANT_CAPTURE_REMOVE) {
    if (sq == enPassantPendingCapture) {
      showMoveResult(sq, true);
      delay(250);
      sendMoveToApp(enPassantMoveFrom, enPassantMoveTo, enPassantMovedPiece, "en_passant");
      finishTurn();
    } else {
      rejectMove("Alinan piyon degil");
    }
    return;
  }

  if (state == WAITING_DROP || state == WAITING_CAPTURE_DROP || state == WAITING_CASTLE_ROOK_DROP) {
    rejectMove("Once hamleyi tamamla");
  }
}

void handlePlacedSquare(int sq) {
  if (state == WAITING_DROP) {
    if (selectedFrom < 0) {
      rejectMove("Kaynak yok");
      return;
    }

    MoveInfo m = getMoveInfo(selectedFrom, sq, whiteTurn);
    if (!m.legal) {
      showMoveResult(sq, false);
      rejectMove("Gecersiz hedef");
      return;
    }

    if (m.castle) {
      acceptCastleKingMove(selectedFrom, sq, m);
    } else if (m.enPassant) {
      acceptEnPassantStep(selectedFrom, sq, m);
    } else {
      acceptNormalMove(selectedFrom, sq, m);
    }
    return;
  }

  if (state == WAITING_CAPTURE_DROP) {
    if (sq != pendingCaptureSq) {
      showMoveResult(sq, false);
      rejectMove("Yanlis hedef");
      return;
    }

    MoveInfo m = getMoveInfo(selectedFrom, pendingCaptureSq, whiteTurn);
    if (!m.legal || m.castle || m.enPassant) {
      rejectMove("Gecersiz alma");
      return;
    }

    acceptNormalMove(selectedFrom, pendingCaptureSq, m);
    return;
  }

  if (state == WAITING_CASTLE_ROOK_DROP) {
    if (sq == castleRookTo) {
      applyCastleRookOnly();
      showMoveResult(sq, true);
      beepOk();
      delay(250);
      sendMoveToApp(castleKingFrom, castleKingTo, whiteTurn ? 'K' : 'k', "castle");
      finishTurn();
    } else {
      rejectMove("Yanlis hedef");
    }
    return;
  }

  if (state == WAITING_PICK) {
    bool expected = board[sq] != '.';
    if (occ[sq] != expected) rejectMove("Beklenmeyen tas");
  }
}

void processSensorChanges() {
  for (int sq = 0; sq < 64; sq++) {
    if (occ[sq] == lastStableOcc[sq]) continue;

    bool wasOccupied = lastStableOcc[sq];
    bool isOccupied = occ[sq];
    lastStableOcc[sq] = occ[sq];

    if (state == GAME_OVER) return;

    if (wasOccupied && !isOccupied) {
      handleRemovedSquare(sq);
    } else if (!wasOccupied && isOccupied) {
      handlePlacedSquare(sq);
    }
  }
}

// -------------------- Baslangic esitleme --------------------

void waitForInitialPosition() {
  showMessage("Baslangic kontrol", "Taslari dizin");

  while (true) {
    webSocket.loop();
    updateDebouncedOccupancy();

    int mismatch = 0;
    for (int i = 0; i < 64; i++) {
      bool expected = board[i] != '.';
      if (occ[i] != expected) mismatch++;
    }

    clearLeds();
    for (int i = 0; i < 64; i++) {
      bool expected = board[i] != '.';
      if (occ[i] != expected) leds.setPixelColor(i, C_RED);
    }
    leds.show();

    if (mismatch == 0) {
      memcpy(lastStableOcc, occ, 64);
      memcpy(rawPrevOcc, occ, 64);
      clearLeds();
      showMessage("Tahta hazir", "Sira Beyazda");
      sendStatusToApp("ready");
      beepOk();
      delay(600);
      return;
    }

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Baslangic kontrol");
    display.println();
    display.print("Hatali kare: ");
    display.println(mismatch);
    display.println("Kirmizi kareleri");
    display.println("duzeltin.");
    display.display();

    delay(250);
  }
}

// -------------------- Arduino yasam dongusu --------------------

void setup() {
  Serial.begin(115200);

  pinMode(MUX_S0, OUTPUT);
  pinMode(MUX_S1, OUTPUT);
  pinMode(MUX_S2, OUTPUT);
  pinMode(MUX_S3, OUTPUT);

  for (int i = 0; i < 4; i++) {
    pinMode(MUX_SIG[i], HALL_ACTIVE_LOW ? INPUT_PULLUP : INPUT);
  }

  pinMode(BUZZER_PIN, OUTPUT);

  leds.begin();
  leds.setBrightness(35);

  C_OFF = leds.Color(0, 0, 0);
  C_WHITE = leds.Color(45, 45, 45);
  C_GREEN = leds.Color(0, 80, 0);
  C_RED = leds.Color(100, 0, 0);
  C_BLUE = leds.Color(0, 0, 80);
  C_YELLOW = leds.Color(80, 55, 0);
  C_PURPLE = leds.Color(60, 0, 80);

  clearLeds();

  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    while (true) {
      beepError();
      delay(1000);
    }
  }

  startWiFiAndWebSocket();

  for (int i = 0; i < 64; i++) {
    occ[i] = false;
    lastStableOcc[i] = false;
    rawPrevOcc[i] = false;
    rawChangedAt[i] = millis();
  }

  showMessage("Akilli Satranc", "Sistem basliyor");
  delay(700);
  waitForInitialPosition();
  showTurn();
}

void loop() {
  webSocket.loop();
  updateDebouncedOccupancy();
  processSensorChanges();
  delay(8);
}
