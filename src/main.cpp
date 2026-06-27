/*
    This sketch shows the Ethernet event usage
    + PSRAM test
*/

#include <Arduino.h>
#include <ETH.h>
#include <WiFi.h>
#include <SPI.h>
#include <WebServer.h>
#include <WebSocketsClient.h>

// Set this to 1 to enable dual Ethernet support
#define USE_TWO_ETH_PORTS 0

#ifndef ETH_PHY_TYPE
#define ETH_PHY_TYPE ETH_PHY_W5500
#define ETH_PHY_ADDR 1
#define ETH_PHY_CS   1 // 15
#define ETH_PHY_IRQ  6 // 4
#define ETH_PHY_RST  8 // 5
#endif

// SPI pins
#define ETH_SPI_SCK   18 // 14
#define ETH_SPI_MISO  7  // 12
#define ETH_SPI_MOSI  2  // 13

#if USE_TWO_ETH_PORTS
// Second port on shared SPI bus
#ifndef ETH1_PHY_TYPE
#define ETH1_PHY_TYPE ETH_PHY_W5500
#define ETH1_PHY_ADDR 1
#define ETH1_PHY_CS   32
#define ETH1_PHY_IRQ  33
#define ETH1_PHY_RST  18
#endif
ETHClass ETH1(1);
#endif

// -------------------------------------------------------------------
// WIFI CONFIG
// -------------------------------------------------------------------

const char* WIFI_SSID = "TIM-18373419";
const char* WIFI_PASS = "K9giYCTW4ryRS1MT26oIs7BG";

WebServer server(80);
WebSocketsClient ws;

static bool eth_connected = false;
static bool wifi_connected = false;

void handleRoot() {
  String msg;

  msg += "ESP32-S3 Ethernet OK\n";
  msg += "IP: ";
  msg += ETH.localIP().toString();
  msg += "\n";

  // ---------------------------------------------------
  // WiFi
  // ---------------------------------------------------

  msg += "WiFi connected: ";
  msg += wifi_connected ? "YES" : "NO";
  msg += "\n";

  msg += "WiFi IP: ";
  msg += WiFi.localIP().toString();
  msg += "\n\n";
  // Add PSRAM info
  msg += "PSRAM size: ";
  msg += String(ESP.getPsramSize());
  msg += " bytes\n";

  // ============================================================
  // Add free PSRAM info
  // ============================================================  

  msg += "Free PSRAM: ";
  msg += String(ESP.getFreePsram());
  msg += " bytes\n";

  server.send(200, "text/plain", msg);
}

void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {

  switch(type) {

    case WStype_DISCONNECTED:
      Serial.println("[WS] Disconnected");
      break;

    case WStype_CONNECTED:
      Serial.printf("[WS] Connected to: %s\n", payload);

      // send a test message
      ws.sendTXT("Hello from ESP32-S3");
      break;

    case WStype_TEXT:
      Serial.printf("[WS] Received: %s\n", payload);
      break;

    case WStype_ERROR:
      Serial.println("[WS] Error");
      break;

    default:
      break;
  }
}

void startWebSocket() {

  Serial.println("Starting WebSocket client...");
  ws.disconnect();
  delay(100);
  ws.begin("192.168.1.184", 8765, "/");
  ws.onEvent(webSocketEvent);
  ws.setReconnectInterval(5000);
}

void onEvent(arduino_event_id_t event, arduino_event_info_t info) {
  switch (event) {

    case ARDUINO_EVENT_ETH_START:
      Serial.println("ETH Started");

      // set eth hostname here
      ETH.setHostname("esp32-eth0");
      break;

    case ARDUINO_EVENT_ETH_CONNECTED:
      Serial.println("ETH Connected");
      break;

    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.printf("ETH Got IP: '%s'\n",
                    esp_netif_get_desc(info.got_ip.esp_netif));
      Serial.println(ETH);
      startWebSocket();

#if USE_TWO_ETH_PORTS
      Serial.println(ETH1);
#endif

      eth_connected = true;
      break;

    case ARDUINO_EVENT_ETH_LOST_IP:
      Serial.println("ETH Lost IP");
      eth_connected = false;
      ws.disconnect();
      break;

    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println("ETH Disconnected");
      eth_connected = false;
      ws.disconnect();
      break;

    case ARDUINO_EVENT_ETH_STOP:
      Serial.println("ETH Stopped");
      eth_connected = false;
      ws.disconnect();
      break;

    case ARDUINO_EVENT_WIFI_STA_START:
      Serial.println("WiFi Started");
      break;

    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Serial.println("WiFi Connected");
      break;

    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print("WiFi IP: ");
      Serial.println(WiFi.localIP());

      wifi_connected = true;
      break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("WiFi Disconnected");

      wifi_connected = false;

      // auto reconnect
      WiFi.reconnect();
      break;


    default:
      break;
  }
}

void testClient(const char *host, uint16_t port) {
  Serial.print("\nconnecting to ");
  Serial.println(host);

  NetworkClient client;

  if (!client.connect(host, port)) {
    Serial.println("connection failed");
    return;
  }

  client.printf("GET / HTTP/1.1\r\nHost: %s\r\n\r\n", host);

  while (client.connected() && !client.available());

  while (client.available()) {
    Serial.write(client.read());
  }

  Serial.println("closing connection\n");
  client.stop();
}

// -------------------------------------------------------------------
// PSRAM TEST
// -------------------------------------------------------------------

void testPSRAM() {

  Serial.println("\n========== PSRAM TEST ==========");

  if (!psramFound()) {
    Serial.println("PSRAM NOT FOUND!");
    return;
  }

  Serial.println("PSRAM found");

  size_t psramSize = ESP.getPsramSize();
  size_t freePsram = ESP.getFreePsram();

  Serial.printf("Total PSRAM: %u bytes (%.2f MB)\n",
                psramSize,
                psramSize / (1024.0 * 1024.0));

  Serial.printf("Free PSRAM : %u bytes (%.2f MB)\n",
                freePsram,
                freePsram / (1024.0 * 1024.0));

  // Allocate 1 MB in PSRAM
  const size_t testSize = 1024 * 1024;

  Serial.printf("Allocating %u bytes in PSRAM...\n", testSize);

  uint8_t *buf = (uint8_t *)ps_malloc(testSize);

  if (!buf) {
    Serial.println("PSRAM allocation FAILED!");
    return;
  }

  Serial.println("Allocation OK");

  // Write test pattern
  Serial.println("Writing test pattern...");

  for (size_t i = 0; i < testSize; i++) {
    buf[i] = (uint8_t)(i & 0xFF);
  }

  // Verify test pattern
  Serial.println("Verifying test pattern...");

  bool ok = true;

  for (size_t i = 0; i < testSize; i++) {

    if (buf[i] != (uint8_t)(i & 0xFF)) {

      Serial.printf("PSRAM ERROR at %u: expected %02X got %02X\n",
                    i,
                    (uint8_t)(i & 0xFF),
                    buf[i]);

      ok = false;
      break;
    }
  }

  if (ok) {
    Serial.println("PSRAM TEST PASSED");
  } else {
    Serial.println("PSRAM TEST FAILED");
  }

  free(buf);

  Serial.printf("Free PSRAM after free(): %u bytes\n",
                ESP.getFreePsram());

  Serial.println("================================\n");
}

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println("\nStarting Ethernet example");

  // Run PSRAM test
  testPSRAM();

  Network.onEvent(onEvent);

  Serial.println("Initializing SPI...");
  SPI.begin(ETH_SPI_SCK, ETH_SPI_MISO, ETH_SPI_MOSI);

  pinMode(ETH_PHY_RST, OUTPUT);

  digitalWrite(ETH_PHY_RST, LOW);
  delay(100);

  digitalWrite(ETH_PHY_RST, HIGH);
  delay(200);

  Serial.println("Initializing Ethernet...");

  bool ret = ETH.begin(
      ETH_PHY_TYPE,
      ETH_PHY_ADDR,
      ETH_PHY_CS,
      ETH_PHY_IRQ,
      ETH_PHY_RST,
      SPI);

  Serial.printf("ETH.begin returned: %s\n",
                ret ? "true" : "false");
  // -----------------------------------------------------------------
  // WIFI INIT
  // -----------------------------------------------------------------
  Serial.println("Initializing WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  // -----------------------------------------------------------------
  // WEBSOCKET AND WEBSERVER INIT
  // -----------------------------------------------------------------
  server.on("/", handleRoot);
  server.begin();

  startWebSocket();
}

void loop() {

  server.handleClient();
  ws.loop();
}
