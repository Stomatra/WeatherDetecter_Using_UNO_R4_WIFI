/*
 Name:		WeatherDetecter_Using_UNO_R4_WIFI.ino
 Created:	2026/1/6 10:31:03
 Author:	yjh12
*/

#include <Wire.h>
#include <WiFiS3.h>
#include <gfxfont.h>
#include <Adafruit_SPITFT_Macros.h>
#include <Adafruit_SPITFT.h>
#include <Adafruit_GrayOLED.h>
#include <Adafruit_GFX.h>
#include <ArduinoJson.h>
#include <ArduinoJson.hpp>
//#include <TFT.h>
#include <Adafruit_ST77xx.h>
#include <Adafruit_ST7796S.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#if defined(ARDUINO_FEATHER_ESP32) // Feather Huzzah32
#define TFT_CS         14
#define TFT_RST        15
#define TFT_DC         32

#elif defined(ESP8266)
#define TFT_CS         4
#define TFT_RST        16
#define TFT_DC         5

#else
#define TFT_CS        10
#define TFT_RST        -1 // Or set to -1 and connect to Arduino RESET pin
#define TFT_DC         7
#endif

//初始化屏幕
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

// WiFi 设置
const char* WIFI_SSID = "Redmi K70 Pro";
const char* WIFI_PASS = "00000000";

// 以 OpenWeather 为例（你也可以换成别的平台）
const char* API_HOST = "api.seniverse.com";
// 示例：/data/2.5/weather?q=Beijing&appid=你的key&units=metric&lang=zh_cn
String API_PATH = "/v3/weather/now.json?key=ST02OB9sce7aUP61a&location=beijing&language=zh-Hans&unit=c";

//SSL客户端,更新周期
WiFiSSLClient client;

unsigned long LastUpdate = 0;
const unsigned long UpdateInterval = 10 * 60 * 1000; // 10 minutes

// 绘制十字线
void DrawLine() {
	tft.drawLine(0, tft.height() / 2, tft.width(), tft.height() / 2, ST77XX_WHITE);
	tft.drawLine(tft.width() / 2, 0, tft.width() / 2, tft.height(), ST77XX_WHITE);
}

void testLocalGateway() {
	IPAddress gw(192, 168, 107, 36); // 你热点的网关
	Serial.println("TCP test: gateway:53");
	WiFiClient c;
	bool ok = c.connect(gw, 53);  // DNS 通常监听 53
	Serial.println(ok ? "Gateway TCP connected" : "Gateway TCP connect failed");
	c.stop();
}

void testGateway80() {
	IPAddress gw(192, 168, 107, 36);
	Serial.println("TCP test: gateway:80");
	WiFiClient c;
	bool ok = c.connect(gw, 80);
	Serial.println(ok ? "Gateway:80 connected" : "Gateway:80 connect failed");
	if (ok) c.stop();
}

void testDnsAndTcp() {
	IPAddress ip;

	Serial.println("DNS test: example.com");
	if (!WiFi.hostByName("example.com", ip)) {
		Serial.println("DNS failed");
	}
	else {
		Serial.print("DNS OK: ");
		Serial.println(ip);
	}

	Serial.println("TCP test: 1.1.1.1:80");
	WiFiClient c;
	IPAddress ip2(1, 1, 1, 1);
	if (!c.connect(ip2, 80)) {
		Serial.println("TCP connect failed");
	}
	else {
		Serial.println("TCP connected OK");
		c.stop();
	}
}

//显示信息
void DisplayInfo(String info, int x, int y, uint16_t color) {
	tft.setCursor(x, y);
	tft.setTextColor(color);
	tft.setTextSize(2);
	tft.print(info);
}

//屏幕显示一个/两行提示
void showMessage(const String& line1, const String& line2 = "") {
	tft.fillScreen(ST77XX_BLUE);
	tft.setTextSize(1);
	tft.setTextColor(ST77XX_WHITE);
	tft.setCursor(0, 0);
	tft.println(line1);
	if (line2.length()) tft.println(line2);
}

//连接 Wi‑Fi（带超时）
bool connectWiFi() {
	showMessage("Connecting WiFi...", WIFI_SSID);

	int status = WL_IDLE_STATUS;
	WiFi.begin(WIFI_SSID, WIFI_PASS);

	unsigned long start = millis();
	while ((status = WiFi.status()) != WL_CONNECTED) {
		delay(500);
		if (millis() - start > 15000) return false;
	}
	return true;
}

//发 HTTPS 请求，拿到 JSON 字符串
bool fetchWeather(String& outJson) {
	Serial.print("Connecting to host: ");
	Serial.println(API_HOST);
	IPAddress ip;
	if (!WiFi.hostByName("api.seniverse.com", ip)) {
		Serial.print("IP: "); Serial.println(WiFi.localIP());
		Serial.print("Subnet: "); Serial.println(WiFi.subnetMask());
		Serial.print("Gateway: "); Serial.println(WiFi.gatewayIP());
		Serial.print("DNS: "); Serial.println(WiFi.dnsIP());
		Serial.println("DNS failed (hostByName)");
		return false;
	}
	Serial.print("Resolved IP: ");
	Serial.println(ip);

	Serial.println("Connecting SSL...");
	if (!client.connect(ip, 443)) {
		Serial.println("Connection failed (SSL connect)");
		return false;
	}
	Serial.println("SSL connected");

	// 下面再发 HTTP GET（略）

	if (!client.connect(API_HOST, 443)) {
		Serial.println("Connection failed");
		return false;
	}

	client.print(String("GET ") + API_PATH + " HTTP/1.1\r\n");
	client.print(String("Host: ") + API_HOST + "\r\n");
	client.print("Connection: close\r\n\r\n");

	//跳过 HTTP header，只保留 body(JSON)
	bool headersEnded = false;
	outJson = "";

	unsigned long start = millis();
	while (client.connected() || client.available()) {
		if (millis() - start > 10000) break;

		while (client.available()) {
			String line = client.readStringUntil('\n');

			if (!headersEnded) {
				if (line == "\r") {
					headersEnded = true;
				}
			}
			else {
				outJson += line + "\n";
			}
		}
	}

	client.stop();
	Serial.println("Disconnected from server");
	return headersEnded && outJson.length() > 0;
}

//解析 JSON 并显示
bool parseAndDisplayWeather(const String& json) {
	DynamicJsonDocument doc(4096); // 心知返回可能比 OpenWeather 略长，先给大一点更稳

	DeserializationError err = deserializeJson(doc, json);
	if (err) return false;

	JsonObject r0 = doc["results"][0];

	const char* city = r0["location"]["name"] | "Unknown";
	const char* text = r0["now"]["text"] | "N/A";
	const char* tempStr = r0["now"]["temperature"] | "--";
	const char* lastUpdate = r0["last_update"] | "";

	// 有的返回里 humidity 可能不存在，所以给默认值
	const char* humidityStr = r0["now"]["humidity"] | "";

	tft.fillScreen(ST77XX_BLUE);
	tft.setTextSize(1);
	tft.setTextColor(ST77XX_WHITE);

	tft.setCursor(0, 0);
	tft.print("City: ");
	tft.println(city);

	tft.setCursor(0, 16);
	tft.print("Temp: ");
	tft.print(tempStr);
	tft.println(" C");

	tft.setCursor(0, 28);
	tft.print("Weather: ");
	tft.println(text);

	tft.setCursor(0, 40);
	tft.print("Hum: ");
	if (strlen(humidityStr) > 0) {
		tft.print(humidityStr);
		tft.println(" %");
	}
	else {
		tft.println("N/A");
	}

	tft.setCursor(0, 52);
	tft.print("Upd: ");
	Serial.println(json);
	return true;
}

// the setup function runs once when you press reset or power the board
void setup() {
	Serial.begin(115200);
	Serial.println("Weather Detecter Using UNO R4 WIFI");
	Serial.println("Serial Inited");

	pinMode(D9, OUTPUT);
	digitalWrite(D9, HIGH);

	tft.init(240, 320);
	tft.setRotation(3);

	tft.fillScreen(ST77XX_BLUE);

	if (!connectWiFi()) {
		showMessage("WiFi failed", "Check SSID/PASS");
	}
	else {
		IPAddress ip = WiFi.localIP();
		showMessage("WiFi connected", ip.toString());
		Serial.print("WiFi status: "); Serial.println(WiFi.status());
		Serial.print("IP: "); Serial.println(WiFi.localIP());
		Serial.print("Gateway: "); Serial.println(WiFi.gatewayIP());
		Serial.print("RSSI: "); Serial.println(WiFi.RSSI());
		Serial.print("DNS: "); Serial.println(WiFi.dnsIP());
		testDnsAndTcp();
		testGateway80();
		testLocalGateway();
	}
}

// the loop function runs over and over again until power down or reset
void loop() {
	if (WiFi.status() != WL_CONNECTED) {
		connectWiFi();
	}

	if (millis() - LastUpdate > UpdateInterval || LastUpdate == 0) {
		LastUpdate = millis();
		showMessage("Updating weather...");

		String json;
		if (!fetchWeather(json)) {
			showMessage("Fetch failed");
			return;
		}

		if (!parseAndDisplayWeather(json)) {
			showMessage("JSON parse failed");
			return;
		}
	}

	delay(200);
}