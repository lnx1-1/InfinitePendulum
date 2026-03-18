#include "WebInterface.h"

#if defined(BOARD_PROFILE_WT32_ETH01)
#include <ETH.h>
#endif
#include <esp_wifi.h>

#include "AppTypes.h"
#include "WebUiPage.h"

namespace {

template <typename T>
T ClampAtLeast(T value, T minimum) {
  return value < minimum ? minimum : value;
}

bool IsIpAddress(const String &value) {
  if (value.isEmpty()) {
    return false;
  }
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value.charAt(i);
    if ((c != '.') && (c < '0' || c > '9')) {
      return false;
    }
  }
  return true;
}

}  // namespace

WebInterface *WebInterface::instance_ = nullptr;

WebInterface::WebInterface(PendulumController &controller, RingLogger &logger)
    : controller_(controller), logger_(logger), server_(80) {}

void WebInterface::begin() {
  instance_ = this;
  configureNetworking();
  configureRoutes();
  server_.begin();
}

void WebInterface::loop() {
  service();
}

void WebInterface::service() {
  dnsServer_.processNextRequest();
  server_.handleClient();
}

void WebInterface::configureNetworking() {
  WiFi.onEvent(HandleNetworkEvent);
  WiFi.mode(WIFI_MODE_APSTA);
  WiFi.setSleep(false);
  esp_wifi_set_ps(WIFI_PS_NONE);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(kAccessPointSsid, kAccessPointPassword);
  dnsServer_.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer_.start(53, "*", WiFi.softAPIP());
#if defined(BOARD_PROFILE_WT32_ETH01)
  ETH.begin();
#endif
}

void WebInterface::configureRoutes() {
  server_.on("/", HTTP_ANY, [this]() { handleRoot(); });
  server_.on("/generate_204", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/gen_204", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/hotspot-detect.html", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/connecttest.txt", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/redirect", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/ncsi.txt", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/fwlink", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/favicon.ico", HTTP_ANY, [this]() { handleFavicon(); });
  server_.on("/apple-touch-icon.png", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/apple-touch-icon-precomposed.png", HTTP_ANY, [this]() { handleCaptivePortalProbe(); });
  server_.on("/api/state", HTTP_GET, [this]() { handleApiState(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleApiConfigGet(); });
  server_.on("/api/config", HTTP_POST, [this]() { handleApiConfigPost(); });
  server_.on("/api/logs", HTTP_GET, [this]() { handleApiLogs(); });
  server_.on("/api/command", HTTP_POST, [this]() { handleApiCommand(); });
  server_.onNotFound([this]() { handleNotFound(); });
}

void WebInterface::handleRoot() {
  if (redirectToCaptivePortal()) {
    return;
  }
  server_.send_P(200, "text/html", kMainPage);
}

void WebInterface::handleApiState() {
  server_.send(200, "application/json",
               controller_.buildStateJson(currentEthernetIp(), currentAccessPointIp()));
}

void WebInterface::handleApiConfigGet() {
  server_.send(200, "application/json", controller_.buildConfigJson());
}

void WebInterface::handleApiConfigPost() {
  controller_.updateConfig(configFromRequest());
  server_.send(200, "application/json", controller_.buildConfigJson());
}

void WebInterface::handleApiLogs() {
  const uint32_t since = static_cast<uint32_t>(argAsInt("since", 0));
  server_.send(200, "application/json", logger_.buildJsonSince(since));
}

void WebInterface::handleApiCommand() {
  const String command = server_.arg("command");
  if (command == "home") {
    controller_.requestHome();
  } else if (command == "assist") {
    controller_.requestForceAssist();
  } else if (command == "stop") {
    controller_.requestStop();
  } else {
    server_.send(400, "application/json", "{\"error\":\"unknown command\"}");
    return;
  }

  logger_.append("Command requested: %s", command.c_str());
  server_.send(200, "application/json", "{\"ok\":true}");
}

void WebInterface::handleCaptivePortalProbe() {
  if (redirectToCaptivePortal()) {
    return;
  }
  server_.send_P(200, "text/html", kMainPage);
}

void WebInterface::handleFavicon() {
  server_.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server_.send(200, "text/plain", "favicon");
}

RuntimeConfig WebInterface::configFromRequest() {
  RuntimeConfig next = controller_.config();

  next.assistDirection = argAsInt("assistDirection", next.assistDirection) >= 0 ? 1 : -1;
  next.homeSearchDirection = argAsInt("homeSearchDirection", next.homeSearchDirection) >= 0 ? 1 : -1;
  next.assistPhaseInverted = argAsBool("assistPhaseInverted", next.assistPhaseInverted);
  next.pendulumCaptureEdges = argAsBool("pendulumCaptureEdges", next.pendulumCaptureEdges);
  next.pendulumSensorActiveLow = argAsBool("pendulumSensorActiveLow", next.pendulumSensorActiveLow);
  next.homeSensorActiveLow = argAsBool("homeSensorActiveLow", next.homeSensorActiveLow);
  next.autoAssistEnabled = argAsBool("autoAssistEnabled", next.autoAssistEnabled);
  next.pendulumDebounceUs = ClampAtLeast(argAsInt("pendulumDebounceUs", next.pendulumDebounceUs), 500);
  next.swingLockCycles = ClampAtLeast(argAsInt("swingLockCycles", next.swingLockCycles), 2);
  next.swingPeriodMinMs = ClampAtLeast(argAsInt("swingPeriodMinMs", next.swingPeriodMinMs), 300);
  next.swingPeriodMaxMs = ClampAtLeast(argAsInt("swingPeriodMaxMs", next.swingPeriodMaxMs),
                                       static_cast<int>(next.swingPeriodMinMs) + 100);
  next.weakWindowMs = ClampAtLeast(argAsInt("weakWindowMs", next.weakWindowMs), 10);
  next.missedPulseSlackMs = ClampAtLeast(argAsInt("missedPulseSlackMs", next.missedPulseSlackMs), 20);
  next.trackingLossResetMs = ClampAtLeast(argAsInt("trackingLossResetMs", next.trackingLossResetMs), 1000);
  next.scheduleGuardMs = ClampAtLeast(argAsInt("scheduleGuardMs", next.scheduleGuardMs), 10);
  next.assistAcceleration = ClampAtLeast(argAsInt("assistAcceleration", next.assistAcceleration), 100);
  next.assistMaxSpeed = ClampAtLeast(argAsInt("assistMaxSpeed", next.assistMaxSpeed), 100);
  next.homingSpeed = ClampAtLeast(argAsInt("homingSpeed", next.homingSpeed), 20);
  next.homingCreepSpeed = ClampAtLeast(argAsInt("homingCreepSpeed", next.homingCreepSpeed), 10);
  next.homingAcceleration = ClampAtLeast(argAsInt("homingAcceleration", next.homingAcceleration), 50);
  next.homingBackoffSteps = ClampAtLeast(argAsInt("homingBackoffSteps", next.homingBackoffSteps), 2);
  next.homingChunkSteps = ClampAtLeast(argAsInt("homingChunkSteps", next.homingChunkSteps), 1);
  next.homingSearchLimitSteps =
      ClampAtLeast(argAsInt("homingSearchLimitSteps", next.homingSearchLimitSteps), 100);

  return next;
}

int WebInterface::argAsInt(const char *name, int fallback) {
  return server_.hasArg(name) ? server_.arg(name).toInt() : fallback;
}

bool WebInterface::argAsBool(const char *name, bool fallback) {
  if (!server_.hasArg(name)) {
    return fallback;
  }
  const String value = server_.arg(name);
  return value == "1" || value == "true" || value == "on";
}

bool WebInterface::redirectToCaptivePortal() {
  String host = server_.hostHeader();
  const int portSeparator = host.indexOf(':');
  if (portSeparator >= 0) {
    host = host.substring(0, portSeparator);
  }
  const String apIp = currentAccessPointIp();
  if (host.isEmpty() || host == apIp || host == String(kHostname) || host == (String(kHostname) + ".local") ||
      IsIpAddress(host)) {
    return false;
  }

  server_.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server_.sendHeader("Pragma", "no-cache");
  server_.sendHeader("Expires", "-1");
  server_.sendHeader("Location", String("http://") + apIp + "/", true);
  server_.send(302, "text/plain", "Redirecting to captive portal");
  return true;
}

void WebInterface::handleNotFound() {
  if (server_.uri().startsWith("/api/")) {
    server_.send(404, "application/json", "{\"error\":\"not found\"}");
    return;
  }

  if (redirectToCaptivePortal()) {
    return;
  }

  server_.send_P(200, "text/html", kMainPage);
}

String WebInterface::currentEthernetIp() const {
#if defined(BOARD_PROFILE_WT32_ETH01)
  return controller_.telemetry().ethConnected ? ETH.localIP().toString() : "";
#else
  return "";
#endif
}

String WebInterface::currentAccessPointIp() const {
  return WiFi.softAPIP().toString();
}

const char *WebInterface::networkSummary() const {
  return kHasEthernet ? "Ethernet and AP" : "Wi-Fi AP only";
}

void WebInterface::HandleNetworkEvent(WiFiEvent_t event) {
  if (instance_ != nullptr) {
    instance_->handleNetworkEvent(event);
  }
}

void WebInterface::handleNetworkEvent(WiFiEvent_t event) {
  switch (event) {
#if defined(BOARD_PROFILE_WT32_ETH01)
    case ARDUINO_EVENT_ETH_START:
      ETH.setHostname(kHostname);
      logger_.append("Ethernet started");
      break;
    case ARDUINO_EVENT_ETH_CONNECTED:
      logger_.append("Ethernet link up");
      break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      controller_.setEthernetConnected(true);
      logger_.append("Ethernet IP: %s", ETH.localIP().toString().c_str());
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      controller_.setEthernetConnected(false);
      logger_.append("Ethernet disconnected");
      break;
    case ARDUINO_EVENT_ETH_STOP:
      controller_.setEthernetConnected(false);
      logger_.append("Ethernet stopped");
      break;
#endif
    case ARDUINO_EVENT_WIFI_AP_START:
      controller_.setWifiApReady(true);
      logger_.append("Wi-Fi AP ready: %s", WiFi.softAPIP().toString().c_str());
      logger_.append("Captive portal DNS active");
      break;
    case ARDUINO_EVENT_WIFI_AP_STOP:
      controller_.setWifiApReady(false);
      logger_.append("Wi-Fi AP stopped");
      break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
      logger_.append("AP client connected");
      break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
      logger_.append("AP client disconnected");
      break;
    default:
      break;
  }
}
