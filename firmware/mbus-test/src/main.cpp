// M-Bus module test firmware
//
// Wiring (see hardware/kicad):
//   GPIO12 = UART1 TX -> module RXD
//   GPIO13 = UART1 RX <- module TXD
//   GPIO14 <- module OVERLOAD
//   GPIO18 = on-board RGB LED (WS2812)
//
// Control via the USB serial console (115200 baud), type "?" for help.

#include <Arduino.h>

// Default per schematic; "x" swaps them at runtime (module labels may be host-side).
static int PIN_TX = 12;
static int PIN_RX = 13;
static const int PIN_OVERLOAD = 14;
static const int PIN_LED = 18;

enum class TxMode { Uart, ForceHigh, ForceLow };

static TxMode txMode = TxMode::Uart;
static uint32_t baud = 2400;
static bool pattern = false;
static int lastOverload = -1;
static String line;

static void led(uint8_t r, uint8_t g, uint8_t b) { neopixelWrite(PIN_LED, r, g, b); }

static void startUart() {
  Serial1.end();
  Serial1.begin(baud, SERIAL_8E1, PIN_RX, PIN_TX);
  txMode = TxMode::Uart;
  Serial.printf("UART1 on: %lu baud 8E1, TX=GPIO%d RX=GPIO%d, TX idle = HIGH (mark)\n",
                (unsigned long)baud, PIN_TX, PIN_RX);
}

static void forceTx(bool high) {
  pattern = false;
  Serial1.end();
  pinMode(PIN_RX, INPUT_PULLUP);
  pinMode(PIN_TX, OUTPUT);
  digitalWrite(PIN_TX, high ? HIGH : LOW);
  txMode = high ? TxMode::ForceHigh : TxMode::ForceLow;
  Serial.printf("TX (GPIO%d) forced %s -> bus should be at %s level\n", PIN_TX, high ? "HIGH" : "LOW",
                high ? "MARK (~30 V idle)" : "SPACE (~12 V below mark)");
}

static void printHelp();

static bool ensureUart() {
  if (txMode != TxMode::Uart) startUart();
  return true;
}

static void sendShort(uint8_t c, uint8_t a) {
  uint8_t f[5] = {0x10, c, a, (uint8_t)(c + a), 0x16};
  while (Serial1.available()) Serial1.read();
  Serial1.write(f, sizeof(f));
  Serial1.flush();
}

// Reads bytes until `quiet` ms without data or `timeout` ms total.
static size_t readAnswer(uint8_t *buf, size_t max, uint32_t timeout, uint32_t quiet = 60) {
  size_t n = 0;
  uint32_t start = millis(), last = 0;
  while (millis() - start < timeout) {
    if (Serial1.available()) {
      int b = Serial1.read();
      if (n < max) buf[n++] = (uint8_t)b;
      last = millis();
    } else if (n && millis() - last > quiet) {
      break;
    }
  }
  return n;
}

static void dump(const uint8_t *buf, size_t n) {
  for (size_t i = 0; i < n; i++) {
    Serial.printf("%02X ", buf[i]);
    if ((i & 15) == 15) Serial.println();
  }
  Serial.println();
}

static void cmdNke(int addr, bool verbose = true) {
  ensureUart();
  sendShort(0x40, (uint8_t)addr);
  uint8_t buf[8];
  size_t n = readAnswer(buf, sizeof(buf), 300);
  if (n && buf[0] == 0xE5) {
    Serial.printf("addr %3d: ACK (E5)\n", addr);
  } else if (n) {
    Serial.printf("addr %3d: %u bytes: ", addr, (unsigned)n);
    dump(buf, n);
  } else if (verbose) {
    Serial.printf("addr %3d: no answer\n", addr);
  }
}

static void cmdReqUd2(int addr) {
  ensureUart();
  sendShort(0x5B, (uint8_t)addr);
  static uint8_t buf[300];
  size_t n = readAnswer(buf, sizeof(buf), 1500);
  if (!n) { Serial.println("no answer"); return; }
  Serial.printf("%u bytes:\n", (unsigned)n);
  dump(buf, n);
  if (n >= 6 && buf[0] == 0x68 && buf[3] == 0x68) {
    size_t len = buf[1];
    uint8_t sum = 0;
    for (size_t i = 4; i < 4 + len && i < n; i++) sum += buf[i];
    bool ok = n >= len + 6 && buf[4 + len] == sum && buf[5 + len] == 0x16;
    Serial.printf("long frame, L=%u, checksum %s\n", (unsigned)len, ok ? "OK" : "WRONG");
  }
}

// --- console commands: one table row per key, help is generated from it --------

static void cmdHigh(long) { forceTx(true); led(16, 16, 0); }
static void cmdLow(long) { forceTx(false); led(16, 16, 0); }
static void cmdUart(long) { pattern = false; startUart(); led(0, 16, 0); }
static void cmdPattern(long) {
  ensureUart();
  pattern = !pattern;
  Serial.printf("pattern %s\n", pattern ? "ON (0x55 continuous)" : "OFF");
  led(0, pattern ? 0 : 16, pattern ? 16 : 0);
}
static void cmdBaud(long arg) {
  if (arg > 0) { baud = arg; startUart(); } else Serial.println("usage: b <baud>");
}
static void cmdNkeArg(long arg) {
  if (arg >= 0 && arg <= 255) cmdNke(arg); else Serial.println("usage: n <addr>");
}
static void cmdReqArg(long arg) {
  if (arg >= 0 && arg <= 255) cmdReqUd2(arg); else Serial.println("usage: r <addr>");
}
static void cmdScan(long) {
  Serial.println("scanning 0..250 ...");
  for (int a = 0; a <= 250; a++) cmdNke(a, false);
  Serial.println("scan done");
}
static void cmdSwap(long) {
  bool wasForced = txMode != TxMode::Uart;
  bool wasHigh = txMode == TxMode::ForceHigh;
  Serial1.end();
  pinMode(PIN_TX, INPUT_PULLUP);
  int t = PIN_TX; PIN_TX = PIN_RX; PIN_RX = t;
  Serial.printf("swapped: TX=GPIO%d RX=GPIO%d\n", PIN_TX, PIN_RX);
  if (wasForced) forceTx(wasHigh); else startUart();
}
static void cmdOverload(long) { Serial.printf("OVERLOAD = %s\n", digitalRead(PIN_OVERLOAD) ? "HIGH" : "LOW"); }
static void cmdHelp(long) { printHelp(); }

struct Command {
  char key;
  void (*run)(long arg);
  const char *usage;
  const char *help;
};

static const Command COMMANDS[] = {
    {'h', cmdHigh, "h", "force TX HIGH (bus idle / mark)  -> measure bus voltage"},
    {'l', cmdLow, "l", "force TX LOW (bus space)         -> measure bus voltage"},
    {'u', cmdUart, "u", "back to UART mode (TX idles HIGH)"},
    {'p', cmdPattern, "p", "toggle continuous 0x55 pattern (scope / meter average)"},
    {'b', cmdBaud, "b <baud>", "set baud rate (default 2400, 8E1)"},
    {'n', cmdNkeArg, "n <addr>", "send SND_NKE to primary address (0..250, 254 = broadcast)"},
    {'r', cmdReqArg, "r <addr>", "send REQ_UD2 and dump the answer"},
    {'s', cmdScan, "s", "scan primary addresses 0..250 with SND_NKE"},
    {'x', cmdSwap, "x", "swap TX/RX pins (GPIO12 <-> GPIO13)"},
    {'o', cmdOverload, "o", "show OVERLOAD input level"},
    {'?', cmdHelp, "?", "this help"},
};

static void printHelp() {
  Serial.println();
  Serial.println("M-Bus test firmware - commands:");
  for (const auto &c : COMMANDS) Serial.printf("  %-10s %s\n", c.usage, c.help);
  Serial.println("LED: green = UART idle, blue = pattern, yellow = TX forced, red = OVERLOAD changed to active");
}

static void handle(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;
  long arg = cmd.length() > 1 ? cmd.substring(1).toInt() : -1;
  for (const auto &c : COMMANDS)
    if (c.key == cmd[0]) { c.run(arg); return; }
  Serial.println("unknown command, ? for help");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_OVERLOAD, INPUT_PULLUP);
  delay(500);
  startUart();
  led(0, 16, 0);
  printHelp();
}

void loop() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { handle(line); line = ""; }
    else line += ch;
  }
  if (pattern && txMode == TxMode::Uart && Serial1.availableForWrite() > 8) {
    Serial1.write(0x55);
  }
  if (txMode == TxMode::Uart && !pattern) {
    while (Serial1.available()) Serial.printf("RX: %02X\n", Serial1.read());
  }
  int ov = digitalRead(PIN_OVERLOAD);
  if (ov != lastOverload) {
    Serial.printf("OVERLOAD -> %s\n", ov ? "HIGH" : "LOW");
    if (lastOverload != -1) led(16, 0, 0);
    lastOverload = ov;
  }
}
