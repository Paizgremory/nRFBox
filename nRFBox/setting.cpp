/* ____________________________
   This software is licensed under the MIT License:
   https://github.com/cifertech/nrfbox
   ________________________________________ */

#include "setting.h"
#include "icon.h"
#include "config.h"

RF24 RadioA(NRF_CE_PIN_A, NRF_CSN_PIN_A);
RF24 RadioB(NRF_CE_PIN_B, NRF_CSN_PIN_B);

// Separate hardware SPI buses: RadioA -> HSPI, RadioB -> VSPI
SPIClass hspi(HSPI);
SPIClass vspi(VSPI);

void setRadiosNeutralState() {
  RadioA.stopListening();
  RadioA.setAutoAck(false);
  RadioA.setRetries(0, 0);
  RadioA.powerDown(); 
  digitalWrite(NRF_CE_PIN_A, LOW); 

  RadioB.stopListening();
  RadioB.setAutoAck(false);
  RadioB.setRetries(0, 0);
  RadioB.powerDown(); 
  digitalWrite(NRF_CE_PIN_B, LOW); 
}

void configureNrf(RF24 &radio) {
  radio.begin();
  radio.setAutoAck(false);
  radio.stopListening();
  radio.setRetries(0, 0);
  radio.setPALevel(RF24_PA_MAX, true);
  radio.setDataRate(RF24_2MBPS);
  radio.setCRCLength(RF24_CRC_DISABLED);
}

void setupRadioA() {
  hspi.begin(HSPI_SCK_PIN, HSPI_MISO_PIN, HSPI_MOSI_PIN, NRF_CSN_PIN_A);
  RadioA.begin(&hspi);   // binds RadioA to the HSPI bus (kept for its whole lifetime)
  configureNrf(RadioA);  // applies common radio settings (its radio.begin() just reuses the bound bus)
}

void setupRadioB() {
  vspi.begin(VSPI_SCK_PIN, VSPI_MISO_PIN, VSPI_MOSI_PIN, NRF_CSN_PIN_B);
  RadioB.begin(&vspi);   // binds RadioB to the VSPI bus (kept for its whole lifetime)
  configureNrf(RadioB);
}

void initAllRadios() {
  setupRadioA();
  setupRadioB();
}

void Str(uint8_t x, uint8_t y, const uint8_t* asciiArray, size_t len) {
  char buf[64]; 
  for (size_t i = 0; i < len && i < sizeof(buf) - 1; i++) {
    buf[i] = (char)asciiArray[i];
  }
  buf[len] = '\0';

  u8g2.drawStr(x, y, buf);
}

void CenteredStr(uint8_t screenWidth, uint8_t y, const uint8_t* asciiArray, size_t len, const uint8_t* font) {
  char buf[64];
  for (size_t i = 0; i < len && i < sizeof(buf) - 1; i++) {
    buf[i] = (char)asciiArray[i];
  }
  buf[len] = '\0';

  u8g2.setFont((const uint8_t*)font);
  int16_t w = u8g2.getUTF8Width(buf);
  u8g2.setCursor((screenWidth - w) / 2, y);
  u8g2.print(buf);
}

void utils() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  Str(7, 15, Line_A, sizeof(Line_A));
  Str(12, 35, Line_B, sizeof(Line_B));
  Str(7, 55, Line_C, sizeof(Line_C));
  u8g2.sendBuffer();
}

void conf() {
  u8g2.setBitmapMode(1);

  // --- Nama brand besar "FyzzX" dengan efek glitch ---
  const char* brandText = "FyzzX";

  // Progress bar: total durasi ~3 detik, 30 langkah @ 100ms
  const int totalSteps = 30;
  const int stepDelayMs = 100;
  const int barX = 14;
  const int barY = 52;
  const int barW = 100;
  const int barH = 8;

  randomSeed(micros());

  for (int step = 0; step <= totalSteps; step++) {
    u8g2.clearBuffer();
    u8g2.setDrawColor(1);

    u8g2.setFont(u8g2_font_logisoso24_tr);
    int16_t textW = u8g2.getUTF8Width(brandText);
    int baseX = (128 - textW) / 2;
    int baseY = 38;

    // Jitter posisi kecil tiap frame -> kesan layar "goyang"
    int jitterX = random(-2, 3);
    int jitterY = random(-1, 2);
    u8g2.setCursor(baseX + jitterX, baseY + jitterY);
    u8g2.print(brandText);

    // Sesekali gambar "ghost" kedua dengan offset -> kesan double-exposure
    if (random(0, 100) < 35) {
      u8g2.setCursor(baseX + jitterX + random(-5, 6), baseY + jitterY);
      u8g2.print(brandText);
    }

    // Glitch bar: potongan horizontal dihapus secara acak dari area teks
    int glitchBars = random(0, 4);
    for (int g = 0; g < glitchBars; g++) {
      int gy = baseY - 22 + random(0, 28);
      int gh = random(1, 4);
      u8g2.setDrawColor(0);
      u8g2.drawBox(0, gy, 128, gh);
      u8g2.setDrawColor(1);
    }

    // Noise pixel acak di sekitar area teks
    int noiseDots = random(0, 12);
    for (int n = 0; n < noiseDots; n++) {
      int nx = random(0, 128);
      int ny = random(10, 50);
      u8g2.drawPixel(nx, ny);
    }

    // Progress bar tetap stabil (tidak ikut glitch)
    u8g2.drawFrame(barX, barY, barW, barH);
    int fillW = (barW - 2) * step / totalSteps;
    if (fillW > 0) {
      u8g2.drawBox(barX + 1, barY + 1, fillW, barH - 2);
    }

    u8g2.sendBuffer();
    delay(stepDelayMs);
  }

  u8g2.clearBuffer();
  u8g2.drawXBMP(0, 0, 128, 64, cred); 
  u8g2.sendBuffer();
  delay(250);
}

namespace Setting {

#define EEPROM_ADDRESS_BRIGHTNESS 1

int currentOption = 0;
int totalOptions = 2;

// Mode navigasi menu vs mode edit nilai (khusus opsi yang punya nilai, mis. Brightness)
bool inEditMode = false;

bool buttonUpPressed = false;
bool buttonDownPressed = false;
bool buttonSelectPressed = false;   // BTN_PIN_RIGHT -> SELECT
bool buttonCancelPressed = false;   // BTN_PIN_LEFT  -> CANCEL

void updateFirmware() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 15, "Updating Firmware.");
  u8g2.sendBuffer();

  u8g2.setFont(u8g2_font_5x8_tr);
  if (!SD.begin(SD_CS_PIN)) {
    u8g2.drawStr(0, 30, "[ SD Init Failed ]");
    u8g2.sendBuffer();
    delay(2000);
    return;
  }

  if (!SD.exists(FIRMWARE_FILE)) {
    u8g2.drawStr(0, 30, "[ File Not Found ]");
    u8g2.sendBuffer();
    delay(2000);
    return;
  }

  File firmware = SD.open(FIRMWARE_FILE);
  if (!firmware) {
    u8g2.drawStr(0, 30, "[ Open Failed ]");
    u8g2.sendBuffer();
    delay(2000);
    return;
  }

  if (firmware) {
    u8g2.drawStr(0, 30, "[ Wait a Moment ]");
    u8g2.sendBuffer();
  }

  if (!Update.begin(firmware.size())) {
    u8g2.drawStr(0, 30, "[ Update Init Failed ]");
    u8g2.sendBuffer();
    firmware.close();
    delay(2000);
    return;
  }

  Update.writeStream(firmware);
  if (Update.end(true)) {
    u8g2.drawStr(0, 45, "[ Update Success! ]");
    u8g2.sendBuffer();
    delay(1000);
    ESP.restart();
  } else {
    u8g2.drawStr(0, 45, "[ Update Failed ]");
    u8g2.sendBuffer();
    delay(2000);
  }

  firmware.close();
}

void adjustBrightness(bool increase) {
  int brightnessPercent = map(oledBrightness, 0, 255, 0, 100);
  if (increase) {
    brightnessPercent = min(brightnessPercent + 10, 100);
  } else {
    brightnessPercent = max(brightnessPercent - 10, 0);
  }
  oledBrightness = map(brightnessPercent, 0, 100, 0, 255);

  u8g2.setContrast(oledBrightness);
  EEPROM.write(EEPROM_ADDRESS_BRIGHTNESS, oledBrightness);
  EEPROM.commit();

  Serial.print("Brightness set to: ");
  Serial.print(brightnessPercent);
  Serial.println("%");
}

void handleButtons() {
  // --- UP ---
  if (!digitalRead(BUTTON_UP_PIN)) {
    if (!buttonUpPressed) {
      buttonUpPressed = true;
      if (inEditMode) {
        // Mode edit: UP menaikkan nilai opsi yang sedang dibuka
        if (currentOption == 0) {
          adjustBrightness(true);
        }
      } else {
        // Mode navigasi: UP pindah opsi ke atas
        currentOption = (currentOption - 1 + totalOptions) % totalOptions;
      }
    }
  } else {
    buttonUpPressed = false;
  }

  // --- DOWN ---
  if (!digitalRead(BUTTON_DOWN_PIN)) {
    if (!buttonDownPressed) {
      buttonDownPressed = true;
      if (inEditMode) {
        // Mode edit: DOWN menurunkan nilai opsi yang sedang dibuka
        if (currentOption == 0) {
          adjustBrightness(false);
        }
      } else {
        // Mode navigasi: DOWN pindah opsi ke bawah
        currentOption = (currentOption + 1) % totalOptions;
      }
    }
  } else {
    buttonDownPressed = false;
  }

  // --- SELECT (BTN_PIN_RIGHT) ---
  if (!digitalRead(BTN_PIN_RIGHT)) {
    if (!buttonSelectPressed) {
      buttonSelectPressed = true;
      if (!inEditMode) {
        if (currentOption == 0) {
          // Masuk mode edit untuk Brightness
          inEditMode = true;
        } else if (currentOption == 1) {
          // Update Firmware langsung dijalankan dengan SELECT
          updateFirmware();
        }
      } else {
        // Sudah di mode edit -> SELECT keluar dan menyimpan (adjustBrightness sudah commit tiap langkah)
        inEditMode = false;
      }
    }
  } else {
    buttonSelectPressed = false;
  }

  // --- CANCEL (BTN_PIN_LEFT) ---
  if (!digitalRead(BTN_PIN_LEFT)) {
    if (!buttonCancelPressed) {
      buttonCancelPressed = true;
      if (inEditMode) {
        // Keluar dari mode edit tanpa aksi tambahan
        inEditMode = false;
      }
      // Di menu utama (navigasi), CANCEL tidak punya efek
    }
  } else {
    buttonCancelPressed = false;
  }
}

void displayMenu() {
  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 10, "Settings:");

  u8g2.setFont(u8g2_font_5x8_tr);

  // Tanda kursor: ">" normal, "*" saat opsi itu sedang dalam mode edit
  const char* brightnessCursor = "  ";
  if (currentOption == 0) brightnessCursor = inEditMode ? "* " : "> ";

  const char* firmwareCursor = "  ";
  if (currentOption == 1) firmwareCursor = "> ";

  char lineBuf[24];
  snprintf(lineBuf, sizeof(lineBuf), "%sBrightness: ", brightnessCursor);
  u8g2.drawStr(0, 30, lineBuf);

  snprintf(lineBuf, sizeof(lineBuf), "%sUpdate Firmware", firmwareCursor);
  u8g2.drawStr(0, 45, lineBuf);

  u8g2.setCursor(80, 30);
  uint8_t brightnessPercent = map(oledBrightness, 0, 255, 0, 100);
  u8g2.print(brightnessPercent);
  u8g2.print("%");

  u8g2.setFont(u8g2_font_4x6_tr);
  if (inEditMode) {
    u8g2.drawStr(0, 64, "UP/DN:+/-   SEL/CNL:Back");
  } else {
    u8g2.drawStr(0, 64, "UP/DN:Nav   SEL:Open/Run");
  }

  u8g2.sendBuffer();
}

void settingSetup() {
  Serial.begin(115200);

  EEPROM.begin(512);

  oledBrightness = EEPROM.read(EEPROM_ADDRESS_BRIGHTNESS);
  
  if (oledBrightness > 255) oledBrightness = 128; 
  u8g2.setContrast(oledBrightness);

  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  pinMode(BTN_PIN_LEFT, INPUT_PULLUP);
  pinMode(BTN_PIN_RIGHT, INPUT_PULLUP);
}

void settingLoop() {
  handleButtons();
  displayMenu();
  }
} 
