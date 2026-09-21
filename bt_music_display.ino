#include "BluetoothA2DPSink.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
BluetoothA2DPSink a2dp_sink;

#define BTN_PLAYPAUSE 14
#define BTN_NEXT      12
#define BTN_PREV      13

String currentTrack = "";
String currentArtist = "";
bool isPlaying = false;
bool isConnected = false;
long trackDuration = 0;
unsigned long playStarted = 0;

int trackScrollX = SCREEN_WIDTH;
int artistScrollX = SCREEN_WIDTH;
int trackTextWidth = 0;
int artistTextWidth = 0;

unsigned long lastScroll = 0;
const unsigned long SCROLL_MS = 120;

int animFrame = 0;
unsigned long lastAnim = 0;

String lastAction = "";
unsigned long actionTime = 0;
const unsigned long ACTION_MS = 1000;

String msToTime(long ms) {
  long s = ms / 1000;
  int m = s / 60;
  int sec = s % 60;
  String t = String(m) + ":";
  if (sec < 10) {
    t += "0";
  }
  t += String(sec);
  return t;
}

void drawCenteredText(const char* text, int y) {
  display.setTextSize(1);
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, y);
  display.print(text);
}

void drawMusicNote(int x, int y) {
  display.fillCircle(x + 2, y + 8, 2, SSD1306_WHITE);
  display.fillCircle(x + 7, y + 6, 2, SSD1306_WHITE);
  display.fillRect(x + 4, y + 1, 2, 7, SSD1306_WHITE);
  display.fillRect(x + 9, y, 2, 6, SSD1306_WHITE);
  display.drawLine(x + 4, y + 1, x + 11, y, SSD1306_WHITE);
}

void drawEqBars(int x, int y) {
  const int barHeights[4][4] = {
    {4, 8, 3, 7},
    {7, 3, 8, 4},
    {3, 7, 4, 8},
    {8, 4, 7, 3}
  };

  for (int i = 0; i < 4; i++) {
    int bh = barHeights[animFrame][i];
    display.fillRect(x + i * 4, y + (9 - bh), 3, bh, SSD1306_WHITE);
  }
}

void drawBTIcon(int x, int y) {
  display.drawLine(x + 4, y, x + 4, y + 12, SSD1306_WHITE);
  display.drawLine(x + 4, y, x + 8, y + 3, SSD1306_WHITE);
  display.drawLine(x + 8, y + 3, x, y + 9, SSD1306_WHITE);
  display.drawLine(x, y + 3, x + 8, y + 9, SSD1306_WHITE);
  display.drawLine(x + 8, y + 9, x + 4, y + 12, SSD1306_WHITE);
}

void updateTextWidths() {
  display.setTextSize(1);
  int16_t x1, y1;
  uint16_t w, h;

  display.getTextBounds(currentTrack.c_str(), 0, 0, &x1, &y1, &w, &h);
  trackTextWidth = w;

  display.getTextBounds(currentArtist.c_str(), 0, 0, &x1, &y1, &w, &h);
  artistTextWidth = w;
}

void avrc_metadata_callback(uint8_t id, const uint8_t *text) {
  String value = String((char*)text);

  switch (id) {
    case ESP_AVRC_MD_ATTR_TITLE:
      if (value != currentTrack) {
        currentTrack = value;
        trackScrollX = SCREEN_WIDTH;
        playStarted = millis();
        updateTextWidths();
      }
      break;

    case ESP_AVRC_MD_ATTR_ARTIST:
      if (value != currentArtist) {
        currentArtist = value;
        artistScrollX = SCREEN_WIDTH;
        updateTextWidths();
      }
      break;

    case ESP_AVRC_MD_ATTR_PLAYING_TIME:
      trackDuration = value.toInt();
      break;
  }
}

void avrc_playstatus_callback(esp_avrc_playback_stat_t stat) {
  if (stat == ESP_AVRC_PLAYBACK_PLAYING) {
    if (!isPlaying) {
      playStarted = millis();
    }
    isPlaying = true;
  } else {
    isPlaying = false;
  }
}

void connection_state_callback(esp_a2d_connection_state_t state, void *ptr) {
  isConnected = (state == ESP_A2D_CONNECTION_STATE_CONNECTED);

  if (!isConnected) {
    currentTrack = "";
    currentArtist = "";
    isPlaying = false;
  }
}

void checkButtons() {
  unsigned long now = millis();

  if (digitalRead(BTN_NEXT) == LOW && digitalRead(BTN_PREV) == LOW) {
    delay(50);
    if (digitalRead(BTN_NEXT) == LOW && digitalRead(BTN_PREV) == LOW) {
      a2dp_sink.set_volume(min(127, a2dp_sink.get_volume() + 10));
      lastAction = "VOL+";
      actionTime = now;
      delay(200);
      return;
    }
  }

  if (digitalRead(BTN_PLAYPAUSE) == LOW && digitalRead(BTN_NEXT) == LOW) {
    delay(50);
    if (digitalRead(BTN_PLAYPAUSE) == LOW && digitalRead(BTN_NEXT) == LOW) {
      a2dp_sink.set_volume(max(0, a2dp_sink.get_volume() - 10));
      lastAction = "VOL-";
      actionTime = now;
      delay(200);
      return;
    }
  }

  if (digitalRead(BTN_PLAYPAUSE) == LOW) {
    delay(50);
    if (digitalRead(BTN_PLAYPAUSE) == LOW) {
      if (isPlaying) {
        a2dp_sink.pause();
        lastAction = "PAUSE";
      } else {
        a2dp_sink.play();
        lastAction = "PLAY";
        playStarted = millis();
      }
      actionTime = now;
      while (digitalRead(BTN_PLAYPAUSE) == LOW);
    }
  }

  if (digitalRead(BTN_NEXT) == LOW) {
    delay(50);
    if (digitalRead(BTN_NEXT) == LOW) {
      a2dp_sink.next();
      lastAction = "NEXT";
      actionTime = now;
      playStarted = millis();
      while (digitalRead(BTN_NEXT) == LOW);
    }
  }

  if (digitalRead(BTN_PREV) == LOW) {
    delay(50);
    if (digitalRead(BTN_PREV) == LOW) {
      a2dp_sink.previous();
      lastAction = "PREV";
      actionTime = now;
      playStarted = millis();
      while (digitalRead(BTN_PREV) == LOW);
    }
  }
}

void drawScreen() {
  display.clearDisplay();
  display.setTextWrap(false);
  display.drawRoundRect(0, 0, 128, 64, 2, SSD1306_WHITE);

  if (!isConnected) {
    drawBTIcon(57, 12);
    drawCenteredText("Waiting for", 32);
    drawCenteredText("connection...", 43);
    if ((millis() / 500) % 2 == 0) {
      display.fillCircle(64, 57, 2, SSD1306_WHITE);
    }
    display.display();
    return;
  }

  if (currentTrack == "") {
    drawBTIcon(57, 12);
    drawCenteredText("Connected!", 32);
    drawCenteredText("Play something!", 43);
    display.display();
    return;
  }

  unsigned long now = millis();

  if (lastAction != "" && now - actionTime < ACTION_MS) {
    display.setTextSize(1);
    display.setCursor(22, 4);
    if (lastAction == "NEXT") {
      display.print(">> Next Track");
    } else if (lastAction == "PREV") {
      display.print("<< Prev Track");
    } else if (lastAction == "PLAY") {
      display.print("   Playing   ");
    } else if (lastAction == "PAUSE") {
      display.print("   Paused    ");
    } else if (lastAction == "VOL+") {
      display.print("  Volume Up  ");
    } else if (lastAction == "VOL-") {
      display.print(" Volume Down ");
    }
  } else {
    display.fillCircle(8, 11, 2, SSD1306_WHITE);
    display.fillCircle(13, 9, 2, SSD1306_WHITE);
    display.fillRect(10, 3, 2, 8, SSD1306_WHITE);
    display.fillRect(15, 1, 2, 7, SSD1306_WHITE);
    display.drawLine(10, 3, 17, 1, SSD1306_WHITE);

    display.setTextSize(1);
    display.setCursor(22, 4);
    display.print(isPlaying ? "NOW PLAYING" : "  PAUSED  ");

    drawBTIcon(113, 2);
    if (isPlaying) {
      drawEqBars(95, 3);
    }
  }

  display.drawLine(3, 16, 124, 16, SSD1306_WHITE);

  display.setTextSize(1);
  if (trackTextWidth > SCREEN_WIDTH - 6) {
    display.setCursor(trackScrollX, 20);
  } else {
    display.setCursor((SCREEN_WIDTH - trackTextWidth) / 2, 20);
  }
  display.print(currentTrack);

  if (artistTextWidth > SCREEN_WIDTH - 6) {
    display.setCursor(artistScrollX, 31);
  } else {
    display.setCursor((SCREEN_WIDTH - artistTextWidth) / 2, 31);
  }
  display.print(currentArtist);

  display.drawLine(3, 43, 124, 43, SSD1306_WHITE);

  long estimated = 0;
  if (isPlaying) {
    estimated = (long)(now - playStarted);
    if (trackDuration > 0 && estimated > trackDuration) {
      estimated = trackDuration;
    }
  }

  int bx = 5, by = 47, bw = 118, bh = 5;
  display.drawRoundRect(bx, by, bw, bh, 2, SSD1306_WHITE);
  if (trackDuration > 0 && estimated > 0) {
    int filled = (int)map(estimated, 0, trackDuration, 0, bw - 2);
    if (filled > 0) {
      display.fillRoundRect(bx + 1, by + 1, filled, bh - 2, 1, SSD1306_WHITE);
    }
  }

  String progStr = msToTime(estimated);
  String durStr = trackDuration > 0 ? msToTime(trackDuration) : "--:--";

  display.setCursor(5, 55);
  display.print(progStr);

  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(durStr.c_str(), 0, 0, &x1, &y1, &w, &h);
  display.setCursor(SCREEN_WIDTH - w - 5, 55);
  display.print(durStr);

  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  pinMode(BTN_PLAYPAUSE, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);
  pinMode(BTN_PREV, INPUT_PULLUP);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while (true);
  }

  display.setTextColor(SSD1306_WHITE);
  display.clearDisplay();
  drawBTIcon(57, 14);
  drawCenteredText("BT Music Display", 34);
  drawCenteredText("Starting...", 45);
  display.display();
  delay(800);

  a2dp_sink.set_avrc_metadata_callback(avrc_metadata_callback);
  a2dp_sink.set_avrc_rn_playstatus_callback(avrc_playstatus_callback);
  a2dp_sink.set_on_connection_state_changed(connection_state_callback);
  a2dp_sink.start("ESP32 Music");
}

void loop() {
  unsigned long now = millis();

  checkButtons();

  if (now - lastScroll >= SCROLL_MS) {
    lastScroll = now;
    if (currentTrack != "") {
      if (trackTextWidth > SCREEN_WIDTH - 6) {
        if (--trackScrollX < -(trackTextWidth + 16)) {
          trackScrollX = SCREEN_WIDTH;
        }
      }
      if (artistTextWidth > SCREEN_WIDTH - 6) {
        if (--artistScrollX < -(artistTextWidth + 16)) {
          artistScrollX = SCREEN_WIDTH;
        }
      }
    }
  }

  if (now - lastAnim >= 180) {
    lastAnim = now;
    animFrame = (animFrame + 1) % 4;
  }

  drawScreen();
  delay(25);
}
