#pragma once

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "ILoopService.h"
#include "Logger.h"
#include "PendulumController.h"

class WebInterface : public ILoopService {
 public:
  WebInterface(PendulumController &controller, RingLogger &logger);

  void begin();
  void loop();
  void service() override;
  const char *networkSummary() const;

 private:
  static WebInterface *instance_;

  static void HandleNetworkEvent(WiFiEvent_t event);
  void handleNetworkEvent(WiFiEvent_t event);

  void configureNetworking();
  void configureRoutes();

  void handleRoot();
  void handleApiState();
  void handleApiConfigGet();
  void handleApiConfigPost();
  void handleApiLogs();
  void handleApiCommand();
  void handleCaptivePortalProbe();
  void handleFavicon();
  void handleNotFound();

  RuntimeConfig configFromRequest();
  int argAsInt(const char *name, int fallback);
  bool argAsBool(const char *name, bool fallback);
  bool redirectToCaptivePortal();

  String currentEthernetIp() const;
  String currentAccessPointIp() const;

  PendulumController &controller_;
  RingLogger &logger_;
  DNSServer dnsServer_;
  WebServer server_;
};
