#include <Arduino.h>
#include <SoftwareSerial.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
// #define MQTT_MAX_PACKET_SIZE 2048
#include <esp_wifi.h>
#include <WiFi.h>

#include <PubSubClient.h>

const char *mqtt_server = "mqtt3.thingspeak.com"; // mqtt server
const char *ssid = "";
const char *password = "";
#define mqttPort 1883
#define channelID 368051 // 1.5   // 3001695  1 m rockfolow //  //your channel ID for solar radiatioon
#define fieldID 1        // field ID for solar radiation
                  // 1.5 m                         //1 m
const char mqttUserName[] = "LCQwGh05IAgnCykLJRYRAC0"; //"Gis3Iz0BEzwhJRwkLjEyDTY"; //
const char clientID[] = "LCQwGh05IAgnCykLJRYRAC0";     //"Gis3Iz0BEzwhJRwkLjEyDTY" ;    //
const char mqttPass[] = "";                            //"hazaXhOTSiPWLTi6qY7kbksG" ;   //
WiFiClient espClient;
PubSubClient mqttclient(espClient); // lib required for mqtt

// PubSubClient mqttClient( client );
int status = WL_IDLE_STATUS;
long lastPublishMillis = 0;
int connectionDelay = 1;
int updateInterval = 15;

SoftwareSerial mySerial(16, 17);
uint8_t Com[8] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
int TSR;
void readMacAddress()
{
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK)
  {
    Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
                  baseMac[0], baseMac[1], baseMac[2],
                  baseMac[3], baseMac[4], baseMac[5]);
  }
  else
  {
    Serial.println("Failed to read MAC address");
  }
}
// Function to handle messages from MQTT subscription.
void mqttSubscriptionCallback(char *topic, byte *payload, unsigned int length)
{
  // Print the details of the message that was received to the serial monitor.
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  for (int i = 0; i < length; i++)
  {
    Serial.print((char)payload[i]);
  }
  Serial.println();
}

void connectWifi()
{
  Serial.print("Connecting to Wi-Fi...");

// Loop until WiFi connection is successful
#ifdef ESP8266BOARD
  while (WiFi.waitForConnectResult() != WL_CONNECTED)
  {
#else
  while (WiFi.status() != WL_CONNECTED)
  {
#endif
    WiFi.begin(ssid, password);
    delay(connectionDelay * 1000);
    Serial.print(WiFi.status());
  }
  Serial.println("Connected to Wi-Fi.");
}
// Connect to MQTT server.
void mqttConnect()
{
  // Loop until connected.
  while (!mqttclient.connected())
  {
    // Connect to the MQTT broker.
    if (mqttclient.connect(clientID, mqttUserName, mqttPass))
    {
      Serial.print("MQTT to ");
      Serial.print(mqtt_server);
      Serial.print(" at port ");
      Serial.print(mqttPort);
      Serial.println(" successful.");
    }
    else
    {
      Serial.print("MQTT connection failed, rc = ");
      // See https://pubsubclient.knolleary.net/api.html#state for the failure code explanation.
      Serial.print(mqttclient.state());
      Serial.println(" Will try again in a few seconds");
      delay(connectionDelay * 1000);
    }
  }
}
void setup()
{
  Serial.begin(115200);
  mySerial.begin(4800);
  WiFi.mode(WIFI_STA);
  // WIFI_STA.begin();
  readMacAddress();
  WiFi.begin(ssid, password);
  Serial.println("connected");
  mqttclient.setServer(mqtt_server, 1883); // connecting to mqtt server
  mqttclient.setCallback(mqttSubscriptionCallback);
  delay(5000);
  mqttConnect();
}
unsigned int CRC16_2(unsigned char *buf, int len)
{
  unsigned int crc = 0xFFFF;
  for (int pos = 0; pos < len; pos++)
  {
    crc ^= (unsigned int)buf[pos];
    for (int i = 8; i != 0; i--)
    {
      if ((crc & 0x0001) != 0)
      {
        crc >>= 1;
        crc ^= 0xA001;
      }
      else
      {
        crc >>= 1;
      }
    }
  }

  crc = ((crc & 0x00ff) << 8) | ((crc & 0xff00) >> 8);
  return crc;
}
uint8_t readN(uint8_t *buf, size_t len)
{
  size_t offset = 0, left = len;
  int16_t Tineout = 500;
  uint8_t *buffer = buf;
  long curr = millis();
  while (left)
  {
    if (mySerial.available())
    {
      buffer[offset] = mySerial.read();
      offset++;
      left--;
    }
    if (millis() - curr > Tineout)
    {
      break;
    }
  }
  return offset;
}

void readTSR(void)
{
  uint8_t Data[10] = {0};
  uint8_t ch = 0;
  bool flag = 1;
  while (flag)
  {
    delay(100);
    if ((mySerial.write(Com, 8)) > 1)
    {
      Serial.println("Com sent");
    }
    else
    {
      Serial.println("Com not sent");
      ESP.restart();
    }
    delay(1);
    if (readN(&ch, 1) == 1)
    {
      if (ch == 0x01)
      {
        Data[0] = ch;
        if (readN(&ch, 1) == 1)
        {
          if (ch == 0x03)
          {
            Data[1] = ch;
            if (readN(&ch, 1) == 1)
            {
              if (ch == 0x02)
              {
                Data[2] = ch;
                if (readN(&Data[3], 4) == 4)
                {
                  if (CRC16_2(Data, 5) == (Data[5] * 256 + Data[6]))
                  {
                    TSR = Data[3] * 256 + Data[4];
                    flag = 0;
                  }
                }
              }
            }
          }
        }
      }
    }
    Serial.flush();
  }
}

// Subscribe to ThingSpeak channel for updates.
void mqttSubscribe(long subChannelID)
{
  String myTopic = "channels/" + String(subChannelID) + "/subscribe";
  mqttclient.subscribe(myTopic.c_str());
}

// Publish messages to a ThingSpeak channel.
void mqttPublish(long pubChannelID, String message)
{
  String topicString = "channels/" + String(pubChannelID) + "/publish";
  if (mqttclient.publish(topicString.c_str(), message.c_str()))
  {
    Serial.print("Message published to channel ");
    Serial.print(pubChannelID);
    Serial.print(": ");
    Serial.println(message);
  }
  else
  {
    Serial.println("Failed to publish message.");
    ESP.restart(); // Restart if publish fails
  }
}

void loop()
{
  readTSR();
  Serial.print("TSR = ");
  Serial.print(TSR);
  Serial.println(" W/m² ");
  delay(1000);

  // Reconnect to WiFi if it gets disconnected.
  if (WiFi.status() != WL_CONNECTED)
  {
    connectWifi();
  }

  // Connect if MQTT client is not connected and resubscribe to channel updates.
  if (!mqttclient.connected())
  {
    mqttConnect();
    mqttSubscribe(channelID);
  }

  mqttclient.loop();

  // Update ThingSpeak channel periodically. The update results in the message to the subscriber.
  if (abs(long(millis()) - lastPublishMillis) > updateInterval * 60000 && TSR > 0)
  { // 15 min opdatering
    mqttPublish(channelID, (String("field1=") + String(TSR) + String("&status=MQTTPUBLISH")));
    lastPublishMillis = millis();
  }
}