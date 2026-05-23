#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <esp_arduino_version.h>
// --- Wi-Fi Credentials ---
const char* ssid = "Hub_2.4GHz";
const char* password = "01524093"; 
// Create a web server on port 80
WebServer server(80);
// --- L298N Motor Driver Pins ---
const int enA = 13; // Speed Motor A (Left Thruster)
const int in1 = 12; // Dir 1 Motor A
const int in2 = 14; // Dir 2 Motor A
const int enB = 25; // Speed Motor B (Right Thruster)
const int in3 = 27; // Dir 1 Motor B
const int in4 = 26; // Dir 2 Motor B
// --- Relay for Debris Collector Intake Pump / Conveyor ---
const int pumpRelay = 33; 
// --- Telemetry Variables ---
int currentSpeedPercent = 50;
String currentDirection = "stop";
bool pumpState = false;
bool autoPumpEnabled = true; // Auto-intake ON during movement, OFF when stopped
// --- Autopilot Variables ---
bool autopilotEnabled = false;
unsigned long autopilotLastStateChange = 0;
unsigned long autopilotStateDuration = 3000; // Duration in ms for current autonomous behavior
int autopilotState = 0; // State machine pointer
// ==========================================
// FUNCTION PROTOTYPES
// ==========================================
void handleForward();
void handleBackward();
void handleLeft();
void handleRight();
void handleStop();
void handlePump();
void handleAutoPump();
void handleAutopilot();
void handleStatus();
void pumpOn();
void pumpOff();
int getSpeedFromWebsite();
void setupPWM();
void writePWM(int pin, int channel, int val);
// ==========================================
// PREPROCESSOR DUAL-COMPATIBILITY PWM
// ==========================================
void setupPWM() {
  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    ledcAttach(enA, 5000, 8); // 5kHz frequency, 8-bit resolution (0-255)
    ledcAttach(enB, 5000, 8);
  #else
    ledcSetup(0, 5000, 8); // Channel 0, 5kHz, 8-bit
    ledcAttachPin(enA, 0);
    ledcSetup(1, 5000, 8); // Channel 1, 5kHz, 8-bit
    ledcAttachPin(enB, 1);
  #endif
}
void writePWM(int pin, int channel, int val) {
  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    ledcWrite(pin, val);
  #else
    ledcWrite(channel, val);
  #endif
}
// ==========================================
// PREMIUM LANDSCAPE COCKPIT DASHBOARD (100% SELF-CONTAINED)
// ==========================================
const char index_html[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
 <head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Solaris Skimmer | Command Cockpit</title>
  <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@400;600;700&display=swap" rel="stylesheet">
  <style>
    :root {
      --bg-dark: #05080e;
      --bg-card: rgba(10, 18, 32, 0.85);
      --border-glow: rgba(6, 182, 212, 0.15);
      --cyan: #06b6d4;
      --cyan-glow: rgba(6, 182, 212, 0.4);
      --emerald: #10b981;
      --emerald-glow: rgba(16, 185, 129, 0.4);
      --amber: #f59e0b;
      --amber-glow: rgba(245, 158, 11, 0.4);
      --red: #ef4444;
      --red-glow: rgba(239, 68, 68, 0.4);
      --slate-200: #e2e8f0;
      --slate-300: #cbd5e1;
      --slate-400: #94a3b8;
      --slate-500: #64748b;
      --solar-yellow: #fbbf24;
    }
    
    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
      font-family: 'Outfit', sans-serif;
      user-select: none;
      -webkit-user-select: none;
      touch-action: manipulation;
    }
    body {
      background: radial-gradient(circle at center, #0f1c30 0%, var(--bg-dark) 100%);
      color: #f8fafc;
      min-height: 100vh;
      display: flex;
      flex-direction: column;
      align-items: center;
      padding: 0.75rem;
      overflow-x: hidden;
    }
    /* Outer layout container */
    .cockpit-container {
      width: 100%;
      max-width: 1024px;
      display: flex;
      flex-direction: column;
      gap: 0.75rem;
    }
    /* Glassmorphic Cards */
    .card {
      background: var(--bg-card);
      backdrop-filter: blur(12px);
      -webkit-backdrop-filter: blur(12px);
      border: 1px solid rgba(255, 255, 255, 0.06);
      border-radius: 1rem;
      padding: 1rem;
      box-shadow: 0 10px 30px 0 rgba(0, 0, 0, 0.45);
      transition: all 0.3s ease;
      position: relative;
    }
    .card:hover {
      border-color: rgba(6, 182, 212, 0.2);
    }
    /* HUD Header Row */
    .hud-header {
      display: flex;
      flex-wrap: wrap;
      justify-content: space-between;
      align-items: center;
      gap: 1rem;
      padding: 0.75rem 1.25rem;
    }
    .title-area {
      display: flex;
      align-items: center;
      gap: 0.6rem;
    }
    .title-logo {
      color: var(--solar-yellow);
      display: flex;
      align-items: center;
      filter: drop-shadow(0 0 8px rgba(251, 191, 36, 0.4));
    }
    .title-text {
      display: flex;
      flex-direction: column;
    }
    .title {
      font-size: 1.35rem;
      font-weight: 700;
      letter-spacing: 0.08rem;
      background: linear-gradient(135deg, var(--solar-yellow) 0%, #f59e0b 50%, var(--cyan) 100%);
      -webkit-background-clip: text;
      -webkit-text-fill-color: transparent;
      text-shadow: 0 0 20px rgba(251, 191, 36, 0.15);
    }
    .subtitle {
      font-size: 0.6rem;
      font-weight: 600;
      color: var(--slate-500);
      text-transform: uppercase;
      letter-spacing: 0.18rem;
    }
    /* Small HUD items in header */
    .hud-meta-row {
      display: flex;
      gap: 0.75rem;
      align-items: center;
    }
    .meta-badge {
      display: flex;
      align-items: center;
      gap: 0.4rem;
      background: rgba(2, 6, 23, 0.4);
      border: 1px solid rgba(255, 255, 255, 0.05);
      border-radius: 0.5rem;
      padding: 0.4rem 0.6rem;
      font-size: 0.75rem;
      color: var(--slate-300);
      font-weight: 600;
    }
    .meta-badge svg {
      color: var(--cyan);
    }
    /* Cockpit Multi-Column Layout */
    .cockpit-grid {
      display: grid;
      grid-template-columns: 1fr;
      gap: 0.75rem;
      width: 100%;
    }
    /* LANDSCAPE BREAKPOINT FOR 3-COLUMN COCKPIT */
    @media (min-width: 800px) {
      .cockpit-grid {
        grid-template-columns: 280px 1fr 280px;
        align-items: stretch;
      }
    }
    /* Left Column: Intake Controls & Slider */
    .left-column {
      display: flex;
      flex-direction: column;
      gap: 0.75rem;
    }
    /* Right Column: Direction Controller */
    .right-column {
      display: flex;
      flex-direction: column;
      gap: 0.75rem;
      justify-content: center;
    }
    /* Center Column: Major Telemetry Panel */
    .center-column {
      display: flex;
      flex-direction: column;
      gap: 0.75rem;
    }
    /* Side-by-Side Thrusters Grid */
    .thruster-pair-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 0.75rem;
      flex: 1;
    }
    .thruster-card {
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      text-align: center;
      background: rgba(2, 6, 23, 0.25);
      border: 1px solid rgba(255, 255, 255, 0.03);
      padding: 0.75rem;
      border-radius: 0.75rem;
    }
    .thruster-title {
      font-size: 0.7rem;
      font-weight: 600;
      text-transform: uppercase;
      color: var(--slate-400);
      letter-spacing: 0.05rem;
      margin-bottom: 0.5rem;
    }
    .propeller-ring {
      width: 66px;
      height: 66px;
      border-radius: 50%;
      border: 3px double rgba(255, 255, 255, 0.05);
      display: flex;
      align-items: center;
      justify-content: center;
      margin-bottom: 0.5rem;
      position: relative;
      background: rgba(2, 6, 23, 0.4);
      box-shadow: inset 0 0 10px rgba(0, 0, 0, 0.6);
    }
    .propeller {
      width: 38px;
      height: 38px;
      transition: color 0.3s ease;
    }
    @keyframes spin-prop {
      0% { transform: rotate(0deg); }
      100% { transform: rotate(360deg); }
    }
    .thruster-value {
      font-size: 1.15rem;
      font-weight: 700;
      color: #fff;
    }
    .thruster-dir-label {
      font-size: 0.55rem;
      font-weight: 700;
      padding: 0.1rem 0.4rem;
      border-radius: 0.25rem;
      margin-top: 0.15rem;
      letter-spacing: 0.05rem;
    }
    /* Solar Generation Cards */
    .solar-harvester-card {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 0.75rem;
    }
    .solar-subcard {
      background: rgba(2, 6, 23, 0.35);
      border: 1px solid rgba(255, 255, 255, 0.03);
      border-radius: 0.75rem;
      padding: 0.75rem;
      display: flex;
      align-items: center;
      gap: 0.6rem;
    }
    .solar-subcard-icon {
      color: var(--solar-yellow);
      display: flex;
      align-items: center;
    }
    .solar-data {
      display: flex;
      flex-direction: column;
    }
    .solar-label {
      font-size: 0.6rem;
      text-transform: uppercase;
      color: var(--slate-500);
      font-weight: 600;
    }
    .solar-value {
      font-size: 0.95rem;
      font-weight: 700;
      color: var(--slate-200);
    }
    /* Debris Hopper Card */
    .hopper-card {
      display: flex;
      flex-direction: column;
      gap: 0.5rem;
    }
    .hopper-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-size: 0.75rem;
      font-weight: 600;
      color: var(--slate-400);
      text-transform: uppercase;
      letter-spacing: 0.05rem;
    }
    .hopper-status-text {
      font-weight: 700;
      color: var(--cyan);
    }
    .hopper-progress-container {
      width: 100%;
      height: 14px;
      background: rgba(2, 6, 23, 0.6);
      border-radius: 7px;
      overflow: hidden;
      border: 1px solid rgba(255, 255, 255, 0.05);
      position: relative;
    }
    .hopper-progress-bar {
      width: 34%;
      height: 100%;
      background: linear-gradient(90deg, var(--cyan) 0%, var(--emerald) 100%);
      border-radius: 7px;
      transition: width 0.4s ease, background 0.4s ease;
    }
    .hopper-full-warning {
      animation: flash-red 1.2s infinite alternate;
      border: 1px solid var(--red);
      background: rgba(239, 68, 68, 0.1) !important;
    }
    @keyframes flash-red {
      0% { box-shadow: 0 0 5px rgba(239, 68, 68, 0.2); }
      100% { box-shadow: 0 0 15px rgba(239, 68, 68, 0.6); }
    }
    .btn-empty-hopper {
      background: rgba(255, 255, 255, 0.05);
      border: 1px solid rgba(255, 255, 255, 0.08);
      color: var(--slate-300);
      font-size: 0.7rem;
      font-weight: 600;
      padding: 0.3rem 0.6rem;
      border-radius: 0.4rem;
      cursor: pointer;
      align-self: flex-end;
      transition: all 0.15s ease;
    }
    .btn-empty-hopper:hover {
      background: rgba(255, 255, 255, 0.15);
      color: #fff;
    }
    /* Joystick D-pad Layout */
    .pad-container {
      display: flex;
      justify-content: center;
      align-items: center;
      padding: 0.5rem 0;
    }
    .grid-3x3 {
      display: grid;
      grid-template-cols: repeat(3, 1fr);
      grid-template-rows: repeat(3, 1fr);
      gap: 0.6rem;
      width: 220px;
      height: 220px;
    }
    .ctrl-btn {
      background: rgba(15, 23, 42, 0.5);
      border: 1px solid rgba(6, 182, 212, 0.18);
      border-radius: 0.75rem;
      color: var(--cyan);
      display: flex;
      align-items: center;
      justify-content: center;
      cursor: pointer;
      transition: all 0.12s cubic-bezier(0.4, 0, 0.2, 1);
      box-shadow: 0 4px 10px rgba(0, 0, 0, 0.2);
    }
    .ctrl-btn svg {
      width: 28px;
      height: 28px;
      stroke-width: 2.5;
    }
    .ctrl-btn:active, .ctrl-btn.active {
      transform: scale(0.92);
      background: rgba(6, 182, 212, 0.15);
      border-color: var(--cyan);
      box-shadow: 0 0 12px rgba(6, 182, 212, 0.35);
      color: #fff;
    }
    .ctrl-btn.btn-stop {
      background: rgba(239, 68, 68, 0.12);
      border-color: rgba(239, 68, 68, 0.25);
      color: var(--red);
    }
    .ctrl-btn.btn-stop:active, .ctrl-btn.btn-stop.active {
      background: rgba(239, 68, 68, 0.35);
      border-color: var(--red);
      box-shadow: 0 0 16px rgba(239, 68, 68, 0.45);
      color: #fff;
    }
    .ctrl-btn.btn-reverse {
      color: var(--amber);
      border-color: rgba(245, 158, 11, 0.15);
    }
    .ctrl-btn.btn-reverse:active, .ctrl-btn.btn-reverse.active {
      background: rgba(245, 158, 11, 0.15);
      border-color: var(--amber);
      box-shadow: 0 0 12px rgba(245, 158, 11, 0.35);
      color: #fff;
    }
    /* Speed Control Panel */
    .speed-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 0.5rem;
    }
    .speed-label {
      font-size: 0.7rem;
      font-weight: 600;
      color: var(--slate-400);
      text-transform: uppercase;
      letter-spacing: 0.05rem;
    }
    .speed-value {
      font-size: 1.15rem;
      font-weight: 700;
      color: var(--cyan);
    }
    .slider-container {
      position: relative;
      margin: 0.75rem 0 0.5rem 0;
    }
    .speed-track {
      -webkit-appearance: none;
      appearance: none;
      width: 100%;
      height: 8px;
      border-radius: 4px;
      background: rgba(2, 6, 23, 0.6);
      outline: none;
      border: 1px solid rgba(255, 255, 255, 0.05);
    }
    .speed-track::-webkit-slider-thumb {
      -webkit-appearance: none;
      appearance: none;
      width: 22px;
      height: 22px;
      border-radius: 50%;
      background: linear-gradient(135deg, #22d3ee 0%, #0891b2 100%);
      cursor: pointer;
      box-shadow: 0 0 10px rgba(6, 182, 212, 0.5);
      border: 2px solid #fff;
      transition: transform 0.1s ease;
    }
    .speed-track::-moz-range-thumb {
      width: 22px;
      height: 22px;
      border-radius: 50%;
      background: linear-gradient(135deg, #22d3ee 0%, #0891b2 100%);
      cursor: pointer;
      border: 2px solid #fff;
      box-shadow: 0 0 10px rgba(6, 182, 212, 0.5);
    }
    .slider-ticks {
      display: flex;
      justify-content: space-between;
      font-size: 0.6rem;
      color: var(--slate-500);
      margin-top: 0.3rem;
      font-weight: 600;
    }
    .presets-grid {
      display: grid;
      grid-template-cols: repeat(4, 1fr);
      gap: 0.4rem;
      margin-top: 0.5rem;
    }
    .preset-btn {
      background: rgba(30, 41, 59, 0.25);
      border: 1px solid rgba(255, 255, 255, 0.05);
      border-radius: 0.4rem;
      color: var(--slate-300);
      font-size: 0.7rem;
      font-weight: 600;
      padding: 0.35rem 0;
      cursor: pointer;
      transition: all 0.15s ease;
    }
    .preset-btn:hover {
      background: rgba(30, 41, 59, 0.5);
      color: var(--cyan);
      border-color: rgba(6, 182, 212, 0.3);
    }
    /* Intake System Card */
    .intake-row {
      display: flex;
      align-items: center;
      gap: 0.75rem;
    }
    .intake-icon {
      padding: 0.6rem;
      background: rgba(30, 41, 59, 0.4);
      border-radius: 50%;
      color: var(--slate-500);
      display: flex;
      align-items: center;
      justify-content: center;
      transition: all 0.3s ease;
    }
    .intake-icon.active {
      background: rgba(16, 185, 129, 0.12);
      color: var(--emerald);
      box-shadow: 0 0 12px rgba(16, 185, 129, 0.2);
    }
    .intake-icon.autopilot-active {
      background: rgba(245, 158, 11, 0.12);
      color: var(--amber);
      box-shadow: 0 0 12px rgba(245, 158, 11, 0.2);
    }
    .intake-text {
      flex: 1;
      display: flex;
      flex-direction: column;
    }
    .intake-label {
      font-size: 0.65rem;
      text-transform: uppercase;
      color: var(--slate-500);
      font-weight: 600;
      letter-spacing: 0.02rem;
    }
    .intake-status {
      font-size: 0.9rem;
      font-weight: 700;
      color: var(--slate-400);
    }
    .intake-status.active {
      color: var(--emerald);
    }
    .btn-intake {
      width: 100%;
      background: linear-gradient(135deg, #06b6d4 0%, #0891b2 100%);
      color: #fff;
      font-weight: 700;
      font-size: 0.8rem;
      padding: 0.6rem;
      border: none;
      border-radius: 0.6rem;
      cursor: pointer;
      transition: all 0.15s ease;
      box-shadow: 0 4px 10px rgba(6, 182, 212, 0.2);
      letter-spacing: 0.02rem;
      text-align: center;
      margin-top: 0.6rem;
    }
    .btn-intake.active {
      background: linear-gradient(135deg, #ef4444 0%, #dc2626 100%);
      box-shadow: 0 4px 10px rgba(239, 68, 68, 0.2);
    }
    .intake-toggle-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      border-top: 1px solid rgba(255, 255, 255, 0.05);
      margin-top: 0.6rem;
      padding-top: 0.6rem;
    }
    .intake-toggle-label {
      font-size: 0.7rem;
      color: var(--slate-400);
      font-weight: 600;
    }
    /* Custom Switch Checkbox */
    .switch {
      position: relative;
      display: inline-block;
      width: 38px;
      height: 20px;
    }
    .switch input {
      opacity: 0;
      width: 0;
      height: 0;
    }
    .switch-slider {
      position: absolute;
      cursor: pointer;
      top: 0;
      left: 0;
      right: 0;
      bottom: 0;
      background-color: rgba(30, 41, 59, 0.8);
      transition: .3s;
      border-radius: 10px;
      border: 1px solid rgba(255, 255, 255, 0.06);
    }
    .switch-slider:before {
      position: absolute;
      content: "";
      height: 12px;
      width: 12px;
      left: 3px;
      bottom: 3px;
      background-color: var(--slate-400);
      transition: .3s;
      border-radius: 50%;
    }
    input:checked + .switch-slider {
      background-color: rgba(6, 182, 212, 0.2);
      border-color: rgba(6, 182, 212, 0.4);
    }
    input:checked + .switch-slider:before {
      transform: translateX(18px);
      background-color: var(--cyan);
      box-shadow: 0 0 6px var(--cyan-glow);
    }
    /* Diagnostic Console */
    .diagnostic-footer {
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 0.6rem 1rem;
      background: rgba(2, 6, 23, 0.4);
      font-size: 0.75rem;
    }
    .diag-label {
      text-transform: uppercase;
      color: var(--slate-500);
      letter-spacing: 0.05rem;
      font-weight: 600;
    }
    .diag-val {
      font-weight: 700;
      color: #fff;
    }
    /* Particle animation for collector spray */
    .spray-anim {
      display: inline-flex;
      gap: 2.5px;
      align-items: flex-end;
      height: 12px;
      margin-left: 0.4rem;
    }
    .spray-drop {
      width: 2.5px;
      background-color: var(--emerald);
      border-radius: 50%;
      animation: pulse-spray 0.8s infinite alternate;
    }
    .spray-drop:nth-child(1) { height: 5px; animation-delay: 0.1s; }
    .spray-drop:nth-child(2) { height: 10px; animation-delay: 0.3s; }
    .spray-drop:nth-child(3) { height: 7px; animation-delay: 0.2s; }
    @keyframes pulse-spray {
      0% { transform: scaleY(0.4); opacity: 0.4; }
      100% { transform: scaleY(1.2); opacity: 1; }
    }
    .hidden {
      display: none !important;
    }
    /* Autopilot Lockout Layer */
    .autopilot-active-banner {
      width: 100%;
      background: linear-gradient(90deg, #d97706 0%, #fbbf24 50%, #d97706 100%);
      color: #000;
      text-align: center;
      font-weight: 700;
      font-size: 0.8rem;
      padding: 0.35rem;
      border-radius: 0.5rem;
      margin-bottom: 0.5rem;
      box-shadow: 0 0 15px rgba(245,158,11,0.25);
      letter-spacing: 0.05rem;
      animation: pulse-glow-banner 2s infinite alternate;
    }
    @keyframes pulse-glow-banner {
      0% { filter: brightness(0.9); }
      100% { filter: brightness(1.15); }
    }
    /* Overlay styles when disabled */
    .locked-card {
      position: relative;
    }
    .locked-card::after {
      content: "";
      position: absolute;
      top: 0;
      left: 0;
      width: 100%;
      height: 100%;
      background: rgba(5, 8, 14, 0.4);
      border-radius: 1rem;
      pointer-events: none;
      z-index: 10;
      transition: all 0.3s ease;
      opacity: 0;
    }
    .locked-card.is-locked::after {
      pointer-events: auto;
      opacity: 1;
    }
    .locked-card.is-locked {
      opacity: 0.45;
      transform: scale(0.98);
      border-color: rgba(245, 158, 11, 0.1);
    }
  </style>
 </head>
 <body>
  <div class="cockpit-container">
   
   <!-- AUTOPILOT EMERGENCY WARNING BANNER -->
   <div id="autopilot-banner" class="autopilot-active-banner hidden">
     ⚠️ AUTOPILOT ACTIVE • HIGH POWER SWEEP (75-100%) • PRESS SPACE / STOP TO ABORT ⚠️
   </div>
   <!-- COCKPIT HUD HEADER -->
   <div class="card hud-header">
    <div class="title-area">
      <div class="title-logo">
        <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
          <circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M6.34 17.66l-1.41 1.41M19.07 4.93l-1.41 1.41"/>
        </svg>
      </div>
      <div class="title-text">
        <h1 class="title">SOLARIS SKIMMER</h1>
        <span class="subtitle">EcoClean Cockpit v1.3</span>
      </div>
    </div>
    
    <div class="hud-meta-row">
      <div class="meta-badge">
        <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M5 12.55a11 11 0 0 1 14.08 0M1.42 9a16 16 0 0 1 21.16 0M8.53 16.11a6 6 0 0 1 6.95 0M12 20h.01"/></svg>
        <span id="wifi-mode">STA</span>
      </div>
      <div class="meta-badge">
        <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><circle cx="12" cy="12" r="10"/><path d="M12 6v6l4 2"/></svg>
        <span id="uptime-text">00:00:00</span>
      </div>
      <div class="meta-badge">
        <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M22 12h-4l-3 9L9 3l-3 9H2"/></svg>
        <span id="ping-val">--ms</span>
      </div>
      <div class="meta-badge">
        <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M12 2v20M17 5H9.5a3.5 3.5 0 0 0 0 7h5a3.5 3.5 0 0 1 0 7H6"/></svg>
        <span id="rssi-val">--</span>
      </div>
    </div>
   </div>
   <!-- COCKPIT GRID (Landscape 3-Column Cockpit) -->
   <div class="cockpit-grid">
     
     <!-- COLUMN 1: THROTTLE & INTAKE (Left Thumb Panel) -->
     <div class="left-column">
       
       <!-- AUTOPILOT OVERRIDE PANEL -->
       <div class="card" id="autopilot-card" style="border-color: rgba(245, 158, 11, 0.4)">
         <div class="intake-row">
           <div class="intake-icon" id="autopilot-icon">
             <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
               <polygon points="5 3 19 12 5 21 5 3"/>
             </svg>
           </div>
           <div class="intake-text">
             <span class="intake-label">Autonomous Autopilot</span>
             <span class="intake-status" id="autopilot-status" style="color:var(--slate-400)">AUTOPILOT INACTIVE</span>
           </div>
         </div>
         
         <button class="btn-intake" id="btn-autopilot" onclick="toggleAutopilot()" style="background: linear-gradient(135deg, var(--amber) 0%, #d97706 100%); box-shadow: 0 4px 10px rgba(245, 158, 11, 0.2); margin-top: 0.6rem; cursor:pointer">ENGAGE AUTOPILOT</button>
       </div>
       <!-- SPEED THROTTLE CARD -->
       <div class="card locked-card" id="throttle-card">
         <div class="speed-header">
           <span class="speed-label">Thruster Power</span>
           <span class="speed-value" id="speed-val">50%</span>
         </div>
         <div class="slider-container">
           <input type="range" min="0" max="100" value="50" class="speed-track" id="speed-slider" aria-label="Throttle Slider">
           <div class="slider-ticks">
             <span>IDLE</span>
             <span>25%</span>
             <span>50%</span>
             <span>75%</span>
             <span>MAX</span>
           </div>
         </div>
         <div class="presets-grid">
           <button class="preset-btn" onclick="setSpeedPreset(25)">25%</button>
           <button class="preset-btn" onclick="setSpeedPreset(50)">50%</button>
           <button class="preset-btn" onclick="setSpeedPreset(75)">75%</button>
           <button class="preset-btn" onclick="setSpeedPreset(100)">MAX</button>
         </div>
       </div>
       <!-- ECO INTAKE CONVEYOR CONTROL CARD -->
       <div class="card locked-card" id="intake-card">
         <div class="intake-row">
           <div class="intake-icon" id="intake-icon">
             <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
               <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
             </svg>
           </div>
           <div class="intake-text">
             <span class="intake-label">Debris Collection Intake</span>
             <div style="display:flex; align-items:center;">
               <span class="intake-status" id="intake-status">SYSTEM IDLE</span>
               <div class="spray-anim hidden" id="spray-animation">
                 <div class="spray-drop"></div>
                 <div class="spray-drop"></div>
                 <div class="spray-drop"></div>
               </div>
             </div>
           </div>
         </div>
         
         <button class="btn-intake" id="btn-intake" onclick="toggleIntake()">ACTIVATE INTAKE</button>
         
         <div class="intake-toggle-row">
           <span class="intake-toggle-label">Auto-Intake On Navigation</span>
           <label class="switch">
             <input type="checkbox" id="autopump-toggle" onchange="toggleAutoIntake(this)">
             <span class="switch-slider"></span>
           </label>
         </div>
       </div>
     </div>
     <!-- COLUMN 2: CENTER HUD (Solar Telemetry & Side-by-Side Propellers) -->
     <div class="center-column">
       
       <!-- SOLAR TELEMETRY STATUS BAR -->
       <div class="card solar-harvester-card">
         <div class="solar-subcard">
           <div class="solar-subcard-icon">
             <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M6.34 17.66l-1.41 1.41M19.07 4.93l-1.41 1.41"/><circle cx="12" cy="12" r="4"/></svg>
           </div>
           <div class="solar-data">
             <span class="solar-label">Solar Output</span>
             <span class="solar-value" id="solar-out-val">84.8 W</span>
           </div>
         </div>
         
         <div class="solar-subcard">
           <div class="solar-subcard-icon" style="color: var(--emerald)">
             <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><rect x="2" y="7" width="16" height="10" rx="2" ry="2"/><line x1="22" y1="11" x2="22" y2="13"/></svg>
           </div>
           <div class="solar-data">
             <span class="solar-label">Battery Level</span>
             <span class="solar-value" id="battery-val">82%</span>
           </div>
         </div>
       </div>
       <!-- SIDE-BY-SIDE PROPELLERS TELEMETRY -->
       <div class="card thruster-pair-grid">
         <!-- LEFT THRUSTER -->
         <div class="thruster-card">
           <span class="thruster-title">Left Thruster</span>
           <div class="propeller-ring">
             <svg id="left-propeller" class="propeller text-slate-500" viewBox="0 0 24 24" fill="currentColor">
               <path d="M12,2 A2,2 0 0,0 10,4 C10,6.5 12,8 12,8 C12,8 14,6.5 14,4 A2,2 0 0,0 12,2 M12,22 A2,2 0 0,0 14,20 C14,17.5 12,16 12,16 C12,16 10,17.5 10,20 A2,2 0 0,0 12,22 M2,12 A2,2 0 0,0 4,14 C6.5,14 8,12 8,12 C8,12 6.5,10 4,10 A2,2 0 0,0 2,12 M22,12 A2,2 0 0,0 20,10 C17.5,10 16,12 16,12 C16,12 17.5,14 20,14 A2,2 0 0,0 22,12 M12,10 A2,2 0 0,0 10,12 A2,2 0 0,0 12,14 A2,2 0 0,0 14,12 A2,2 0 0,0 12,10 Z"/>
             </svg>
           </div>
           <span class="thruster-value" id="left-thrust-val">0%</span>
           <span class="thruster-dir-label" id="left-thrust-dir" style="color:var(--slate-500); background:rgba(255,255,255,0.03)">OFF</span>
         </div>
         
         <!-- RIGHT THRUSTER -->
         <div class="thruster-card">
           <span class="thruster-title">Right Thruster</span>
           <div class="propeller-ring">
             <svg id="right-propeller" class="propeller text-slate-500" viewBox="0 0 24 24" fill="currentColor">
               <path d="M12,2 A2,2 0 0,0 10,4 C10,6.5 12,8 12,8 C12,8 14,6.5 14,4 A2,2 0 0,0 12,2 M12,22 A2,2 0 0,0 14,20 C14,17.5 12,16 12,16 C12,16 10,17.5 10,20 A2,2 0 0,0 12,22 M2,12 A2,2 0 0,0 4,14 C6.5,14 8,12 8,12 C8,12 6.5,10 4,10 A2,2 0 0,0 2,12 M22,12 A2,2 0 0,0 20,10 C17.5,10 16,12 16,12 C16,12 17.5,14 20,14 A2,2 0 0,0 22,12 M12,10 A2,2 0 0,0 10,12 A2,2 0 0,0 12,14 A2,2 0 0,0 14,12 A2,2 0 0,0 12,10 Z"/>
             </svg>
           </div>
           <span class="thruster-value" id="right-thrust-val">0%</span>
           <span class="thruster-dir-label" id="right-thrust-dir" style="color:var(--slate-500); background:rgba(255,255,255,0.03)">OFF</span>
         </div>
       </div>
       <!-- DEBRIS HOPPER LOAD BAR -->
       <div class="card hopper-card" id="hopper-card">
         <div class="hopper-header">
           <span>Garbage Hopper Capacity</span>
           <span class="hopper-status-text" id="hopper-status-text">34% Loaded</span>
         </div>
         <div class="hopper-progress-container">
           <div class="hopper-progress-bar" id="hopper-progress-bar"></div>
         </div>
         <button class="btn-empty-hopper" id="btn-empty" onclick="emptyHopper()">Empty Collection Basket</button>
       </div>
     </div>
     <!-- COLUMN 3: JOYSTICK NAVIGATION PAD (Right Thumb Panel) -->
     <div class="right-column card locked-card" id="steering-card">
       <span class="speed-label" style="text-align: center; display: block; margin-bottom: 0.25rem;">Thrust Steering</span>
       <div class="pad-container">
         <div class="grid-3x3">
           <div></div>
           <button class="ctrl-btn" data-dir="forward" aria-label="Forward">
             <svg viewBox="0 0 24 24" fill="none" stroke="currentColor"><path d="M12 19V5M12 5L5 12M12 5L19 12" stroke-linecap="round" stroke-linejoin="round"/></svg>
           </button>
           <div></div>
           
           <button class="ctrl-btn" data-dir="left" aria-label="Left">
             <svg viewBox="0 0 24 24" fill="none" stroke="currentColor"><path d="M19 12H5M5 12l7-7M5 12l7 7" stroke-linecap="round" stroke-linejoin="round"/></svg>
           </button>
           <button class="ctrl-btn btn-stop" data-dir="stop" aria-label="Emergency Stop" id="btn-stop-nav">
             <svg viewBox="0 0 24 24" fill="currentColor"><rect x="5" y="5" width="14" height="14" rx="2" /></svg>
           </button>
           <button class="ctrl-btn" data-dir="right" aria-label="Right">
             <svg viewBox="0 0 24 24" fill="none" stroke="currentColor"><path d="M5 12h14M14 5l7 7-7 7" stroke-linecap="round" stroke-linejoin="round"/></svg>
           </button>
           
           <div></div>
           <button class="ctrl-btn btn-reverse" data-dir="reverse" aria-label="Reverse">
             <svg viewBox="0 0 24 24" fill="none" stroke="currentColor"><path d="M12 5v14M12 19l-7-7M12 19l7-7" stroke-linecap="round" stroke-linejoin="round"/></svg>
           </button>
           <div></div>
         </div>
       </div>
     </div>
   </div>
   <!-- DIAGNOSTIC FOOTER STATUS -->
   <div class="card diagnostic-footer">
     <span class="diag-label">System Feed IP: <span id="ip-text" style="color:var(--cyan); font-weight:700">Connecting...</span></span>
     <span class="diag-label">Intended Vector: <span id="command-display" class="diag-val">STOP · 50%</span></span>
   </div>
   
  </div>
  <script>
  let currentDir = 'stop';
  let speed = 50;
  let pumpState = false;
  let autoPumpEnabled = true;
  let autopilot = false;
  let isSending = false;
  // Solar and Debris Simulation Variables (for premium HUD interactivity!)
  let batteryPct = 82;
  let solarOutput = 84.8;
  let hopperLoad = 34.0;
  // Safety E-Stop / Autopilot Abort
  function triggerEmergencyStop() {
    if (autopilot) {
      // 1. Turn off autopilot on hardware
      fetch('/autopilot?state=off')
        .then(res => res.text())
        .then(data => {
          autopilot = false;
          // 2. Halt motors
          sendCommand('stop');
        })
        .catch(err => {
          console.warn(err);
          autopilot = false;
          sendCommand('stop');
        });
    } else {
      sendCommand('stop');
    }
  }
  // Bind E-Stop to Central Stop button
  document.getElementById('btn-stop-nav').addEventListener('click', (e) => {
    e.stopPropagation(); // Avoid triggering standard clicks
    triggerEmergencyStop();
    
    // Add rapid scale visual click effect
    const stopBtn = document.getElementById('btn-stop-nav');
    stopBtn.classList.add('active');
    setTimeout(() => stopBtn.classList.remove('active'), 120);
  });
  // Function to send commands to the ESP32
  function sendCommand(endpoint, speedParam = null) {
    isSending = true;
    let url = `/${endpoint}`;
    if (speedParam !== null) {
      url += `?speed=${speedParam}`;
    }
    
    const startTime = performance.now();
    fetch(url)
      .then(res => res.text())
      .then(data => {
        const ping = Math.round(performance.now() - startTime);
        document.getElementById('ping-val').textContent = ping + 'ms';
        
        // Immediately update direction variables for ultra-responsive feel
        if (['forward', 'backward', 'left', 'right', 'stop'].includes(endpoint)) {
          currentDir = endpoint === 'backward' ? 'reverse' : endpoint;
        }
        updateUI();
        setTimeout(() => { isSending = false; }, 600); // Allow poll to resume
      })
      .catch(err => {
        console.warn('Network error or ESP32 busy:', err);
        setTimeout(() => { isSending = false; }, 600);
      });
  }
  // Set speed presets
  function setSpeedPreset(val) {
    if (autopilot) return; // Prevent manual input
    speed = val;
    document.getElementById('speed-slider').value = val;
    updateCommandDisplay();
    sendCommand(currentDir === 'reverse' ? 'backward' : currentDir, speed);
  }
  // Toggle Collection Intake Conveyor
  function toggleIntake() {
    if (autopilot) return; // Locked in Autopilot
    let targetState = pumpState ? 'off' : 'on';
    fetch(`/pump?state=${targetState}`)
      .then(res => res.text())
      .then(data => {
        pumpState = (data === 'on');
        updateUI();
      })
      .catch(err => console.warn(err));
  }
  // Toggle Auto Intake mode
  function toggleAutoIntake(checkbox) {
    if (autopilot) return;
    let target = checkbox.checked ? 'true' : 'false';
    fetch(`/autopump?state=${target}`)
      .then(res => res.text())
      .then(data => {
        autoPumpEnabled = (data === 'true');
        updateUI();
      })
      .catch(err => console.warn(err));
  }
  // Toggle Autonomous Autopilot Override
  function toggleAutopilot() {
    let targetState = autopilot ? 'off' : 'on';
    fetch(`/autopilot?state=${targetState}`)
      .then(res => res.text())
      .then(data => {
        autopilot = (data === 'on');
        updateUI();
      })
      .catch(err => console.warn(err));
  }
  function updateCommandDisplay() {
    document.getElementById('command-display').textContent = `${currentDir.toUpperCase()} · ${speed}%`;
  }
  // Joystick Direction button actions
  document.querySelectorAll('[data-dir]').forEach(btn => {
    btn.addEventListener('click', (e) => {
      if (autopilot) return; // Block manual clicks
      if (btn.id === 'btn-stop-nav') return; // Handled by e-stop hook
      
      let dir = btn.dataset.dir;
      currentDir = dir;
      updateCommandDisplay();
      
      let endpoint = dir === 'reverse' ? 'backward' : dir;
      sendCommand(endpoint, speed);
      btn.classList.add('active');
      setTimeout(() => btn.classList.remove('active'), 120);
    });
  });
  // Speed slider logic
  const slider = document.getElementById('speed-slider');
  slider.addEventListener('input', () => {
    if (autopilot) return;
    speed = parseInt(slider.value);
    document.getElementById('speed-val').textContent = speed + '%';
    updateCommandDisplay();
  });
  
  slider.addEventListener('change', () => {
    if (autopilot) return;
    sendCommand(currentDir === 'reverse' ? 'backward' : currentDir, speed);
  });
  // Keyboard controls
  document.addEventListener('keydown', (e) => {
    if (e.repeat) return; // Prevent keyholding spam
    
    // Spacebar triggers Emergency Abort / Stop under all circumstances!
    if (e.key === ' ') {
      e.preventDefault();
      triggerEmergencyStop();
      return;
    }
    
    if (autopilot) return; // Ignore other keys during Autopilot
    const map = { 
      ArrowUp: 'forward', w: 'forward', W: 'forward',
      ArrowDown: 'reverse', s: 'reverse', S: 'reverse',
      ArrowLeft: 'left', a: 'left', A: 'left',
      ArrowRight: 'right', d: 'right', D: 'right'
    };
    const dir = map[e.key];
    if (dir) {
      e.preventDefault();
      const element = document.querySelector(`[data-dir="${dir}"]`);
      if (element) {
        element.click();
      }
    }
  });
  // Simulated Telemetry logic (increases garbage hopper over time when moving & collecting)
  setInterval(() => {
    // 1. Garbage collection simulation
    if (currentDir !== 'stop' && pumpState && hopperLoad < 100) {
      hopperLoad = Math.min(100.0, hopperLoad + (0.05 * (speed / 50)));
      updateHopperUI();
    }
    
    // 2. Solar panel generation fluctuation
    let drift = (Math.random() - 0.5) * 3; 
    solarOutput = Math.max(35.0, Math.min(150.0, solarOutput + drift));
    document.getElementById('solar-out-val').textContent = solarOutput.toFixed(1) + ' W';
    // 3. Battery drain/charge simulation
    if (currentDir !== 'stop') {
      let drainRate = (speed / 100) * 0.05 - (solarOutput / 1000) * 0.03;
      batteryPct = Math.max(0, batteryPct - drainRate);
    } else {
      let chargeRate = (solarOutput / 100) * 0.04;
      batteryPct = Math.min(100, batteryPct + chargeRate);
    }
    document.getElementById('battery-val').textContent = Math.round(batteryPct) + '%';
  }, 500);
  function updateHopperUI() {
    const bar = document.getElementById('hopper-progress-bar');
    const label = document.getElementById('hopper-status-text');
    const card = document.getElementById('hopper-card');
    
    bar.style.width = hopperLoad + '%';
    label.textContent = Math.round(hopperLoad) + '% Loaded';
    
    if (hopperLoad >= 100) {
      label.textContent = 'HOPPER MAX CAPACITY!';
      label.style.color = 'var(--red)';
      card.classList.add('hopper-full-warning');
    } else if (hopperLoad > 85) {
      label.style.color = 'var(--amber)';
      card.classList.remove('hopper-full-warning');
    } else {
      label.style.color = 'var(--cyan)';
      card.classList.remove('hopper-full-warning');
    }
  }
  function emptyHopper() {
    hopperLoad = 0.0;
    updateHopperUI();
  }
  // Dashboard UI Updates
  function updateUI() {
    // Lockout overlays based on Autopilot state
    const banner = document.getElementById('autopilot-banner');
    const cardsToLock = [
      document.getElementById('throttle-card'),
      document.getElementById('intake-card'),
      document.getElementById('steering-card')
    ];
    
    const autoBtn = document.getElementById('btn-autopilot');
    const autoStatus = document.getElementById('autopilot-status');
    const autoIcon = document.getElementById('autopilot-icon');
    const autoCard = document.getElementById('autopilot-card');
    
    if (autopilot) {
      banner.classList.remove('hidden');
      cardsToLock.forEach(card => card.classList.add('is-locked'));
      
      autoBtn.textContent = 'ABORT AUTOPILOT';
      autoBtn.style.background = 'linear-gradient(135deg, var(--red) 0%, #b91c1c 100%)';
      autoBtn.style.boxShadow = '0 4px 10px rgba(239, 68, 68, 0.3)';
      
      // Determine simulated sub-state based on telemetry direction
      let behavior = "SWEEPING GRID";
      if (currentDir === 'left' || currentDir === 'right') behavior = "CORNER PIVOT";
      else if (currentDir === 'reverse') behavior = "OBSTACLE BACKUP";
      else if (currentDir === 'stop' && pumpState) behavior = "STATIONARY SKIM";
      else if (currentDir === 'stop') behavior = "POWER SAVE PAUSE";
      
      autoStatus.textContent = `AUTO: ${behavior}`;
      autoStatus.style.color = 'var(--amber)';
      autoIcon.classList.add('active', 'autopilot-active');
      autoCard.style.borderColor = 'rgba(245, 158, 11, 0.4)';
      autoCard.style.boxShadow = '0 8px 32px 0 rgba(245, 158, 11, 0.1)';
    } else {
      banner.classList.add('hidden');
      cardsToLock.forEach(card => card.classList.remove('is-locked'));
      
      autoBtn.textContent = 'ENGAGE AUTOPILOT';
      autoBtn.style.background = 'linear-gradient(135deg, var(--amber) 0%, #d97706 100%)';
      autoBtn.style.boxShadow = '0 4px 10px rgba(245, 158, 11, 0.2)';
      
      autoStatus.textContent = 'AUTOPILOT INACTIVE';
      autoStatus.style.color = 'var(--slate-400)';
      autoIcon.classList.remove('active', 'autopilot-active');
      autoCard.style.borderColor = '';
      autoCard.style.boxShadow = '';
    }
    // 1. Slider & speed display (Only update slider handle visually during Autopilot)
    slider.value = speed;
    document.getElementById('speed-val').textContent = speed + '%';
    updateCommandDisplay();
    
    // 2. D-pad button highlighted states
    document.querySelectorAll('[data-dir]').forEach(btn => {
      let isCurrent = (btn.dataset.dir === currentDir);
      if (isCurrent) {
        btn.classList.add('active');
      } else {
        btn.classList.remove('active');
      }
    });
    
    // 3. Update Intake Control UI
    const intakeBtn = document.getElementById('btn-intake');
    const intakeStatus = document.getElementById('intake-status');
    const intakeIcon = document.getElementById('intake-icon');
    const sprayAnimation = document.getElementById('spray-animation');
    
    if (pumpState) {
      intakeBtn.textContent = 'DEACTIVATE INTAKE';
      intakeBtn.classList.add('active');
      intakeStatus.textContent = 'INTAKE ACTIVE';
      intakeStatus.classList.add('active');
      intakeIcon.classList.add('active');
      sprayAnimation.classList.remove('hidden');
    } else {
      intakeBtn.textContent = 'ACTIVATE INTAKE';
      intakeBtn.classList.remove('active');
      intakeStatus.textContent = 'SYSTEM IDLE';
      intakeStatus.classList.remove('active');
      intakeIcon.classList.remove('active');
      sprayAnimation.classList.add('hidden');
    }
    
    document.getElementById('autopump-toggle').checked = autoPumpEnabled;
    
    // 4. Update Thrusters side-by-side Telemetry
    let leftMotorSpeed = 0;
    let rightMotorSpeed = 0;
    let leftDir = 'OFF';
    let rightDir = 'OFF';
    
    if (currentDir === 'forward') {
      leftMotorSpeed = speed; rightMotorSpeed = speed;
      leftDir = 'FWD'; rightDir = 'FWD';
    } else if (currentDir === 'reverse') {
      leftMotorSpeed = speed; rightMotorSpeed = speed;
      leftDir = 'REV'; rightDir = 'REV';
    } else if (currentDir === 'left') {
      leftMotorSpeed = speed; rightMotorSpeed = speed;
      leftDir = 'REV'; rightDir = 'FWD';
    } else if (currentDir === 'right') {
      leftMotorSpeed = speed; rightMotorSpeed = speed;
      leftDir = 'FWD'; rightDir = 'REV';
    }
    
    document.getElementById('left-thrust-val').textContent = leftMotorSpeed + '%';
    document.getElementById('right-thrust-val').textContent = rightMotorSpeed + '%';
    
    const leftThrustDir = document.getElementById('left-thrust-dir');
    const rightThrustDir = document.getElementById('right-thrust-dir');
    leftThrustDir.textContent = leftDir;
    rightThrustDir.textContent = rightDir;
    
    const styleThrustLabel = (el, direction) => {
      if (direction === 'FWD') {
        el.style.color = 'var(--cyan)';
        el.style.background = 'rgba(6, 182, 212, 0.1)';
        el.style.border = '1px solid rgba(6, 182, 212, 0.2)';
      } else if (direction === 'REV') {
        el.style.color = 'var(--amber)';
        el.style.background = 'rgba(245, 158, 11, 0.1)';
        el.style.border = '1px solid rgba(245, 158, 11, 0.2)';
      } else {
        el.style.color = 'var(--slate-500)';
        el.style.background = 'rgba(255, 255, 255, 0.03)';
        el.style.border = '1px solid rgba(255, 255, 255, 0.05)';
      }
    };
    styleThrustLabel(leftThrustDir, leftDir);
    styleThrustLabel(rightThrustDir, rightDir);
    
    // Propeller spin rates matching skid steering
    const leftProp = document.getElementById('left-propeller');
    const rightProp = document.getElementById('right-propeller');
    
    const applyPropellerAnim = (propEl, mSpeed, mDir) => {
      if (mSpeed === 0) {
        propEl.style.animation = 'none';
        propEl.style.color = 'var(--slate-500)';
      } else {
        let spinDuration = (105 - mSpeed) * 0.007; // speed-scaled duration
        spinDuration = Math.max(0.04, Math.min(0.8, spinDuration));
        
        propEl.style.animation = `spin-prop ${spinDuration}s linear infinite ${mDir === 'REV' ? 'reverse' : ''}`;
        if (mDir === 'FWD') {
          propEl.style.color = 'var(--cyan)';
        } else {
          propEl.style.color = 'var(--amber)';
        }
      }
    };
    
    applyPropellerAnim(leftProp, leftMotorSpeed, leftDir);
    applyPropellerAnim(rightProp, rightMotorSpeed, rightDir);
    
    updateHopperUI();
  }
  // Telemetry Background Polling (polls every 1.5 seconds)
  function startPolling() {
    setInterval(() => {
      if (isSending) return; // Prevent state overrides
      
      const startTime = performance.now();
      fetch('/status')
        .then(res => res.json())
        .then(data => {
          const ping = Math.round(performance.now() - startTime);
          const pingBadge = document.getElementById('ping-val');
          pingBadge.textContent = ping + 'ms';
          pingBadge.style.color = ping < 100 ? 'var(--emerald)' : 'var(--amber)';
          
          // Sync variables with actual hardware registers
          speed = data.speed;
          currentDir = data.direction === 'backward' ? 'reverse' : data.direction;
          pumpState = data.pump;
          autoPumpEnabled = data.autoPump;
          autopilot = data.autopilot;
          
          // Update Connection HUD badges
          const wifiMode = document.getElementById('wifi-mode');
          wifiMode.textContent = data.mode === 'AP' ? 'AP MODE' : 'STA MODE';
          wifiMode.style.color = data.mode === 'AP' ? 'var(--amber)' : 'var(--emerald)';
          
          document.getElementById('ip-text').textContent = data.ip;
          
          // Uptime Formatter
          let sec = data.uptime;
          let hrs = Math.floor(sec / 3600);
          let mins = Math.floor((sec % 3600) / 60);
          let secs = sec % 60;
          document.getElementById('uptime-text').textContent = 
            `${hrs.toString().padStart(2, '0')}:${mins.toString().padStart(2, '0')}:${secs.toString().padStart(2, '0')}`;
          
          // Wi-Fi signal badges
          let rssi = data.rssi;
          let rssiLabel = 'Excellent';
          let rssiColor = 'var(--emerald)';
          if (data.mode === 'AP') {
            rssiLabel = 'Direct AP';
            rssiColor = 'var(--cyan)';
          } else {
            if (rssi === 0) { rssiLabel = 'No Link'; rssiColor = 'var(--red)'; }
            else if (rssi > -55) { rssiLabel = 'Excellent'; rssiColor = 'var(--emerald)'; }
            else if (rssi > -70) { rssiLabel = 'Good'; rssiColor = 'var(--emerald)'; }
            else if (rssi > -85) { rssiLabel = 'Fair'; rssiColor = 'var(--amber)'; }
            else { rssiLabel = 'Poor'; rssiColor = 'var(--red)'; }
          }
          const rssiVal = document.getElementById('rssi-val');
          rssiVal.textContent = rssiLabel + (data.mode === 'STA' && rssi !== 0 ? ` (${rssi} dBm)` : '');
          rssiVal.style.color = rssiColor;
          
          updateUI();
        })
        .catch(err => {
          console.warn("Lost connection to Solaris firmware:", err);
          const rssiVal = document.getElementById('rssi-val');
          rssiVal.textContent = 'Disconnected';
          rssiVal.style.color = 'var(--red)';
        });
    }, 1500);
  }
  // Initialize systems
  startPolling();
  updateUI();
  </script>
 </body>
</html>
)rawliteral";
// ==========================================
// ARDUINO SETUP
// ==========================================
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n--- SOLARIS SKIMMER Boat Startup ---");
  // --- 1. Pin Configuration ---
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  pinMode(in3, OUTPUT);
  pinMode(in4, OUTPUT);
  pinMode(pumpRelay, OUTPUT);
  // --- 2. FORCE MOTORS OFF AT STARTUP ---
  digitalWrite(in1, LOW);
  digitalWrite(in2, LOW);
  digitalWrite(in3, LOW);
  digitalWrite(in4, LOW);
  
  // Initialize Dual-Compatible PWM Engine
  setupPWM();
  writePWM(enA, 0, 0); // 0 Speed Left Motor
  writePWM(enB, 1, 0); // 0 Speed Right Motor
  
  // --- 3. FORCE INTAKE PUMP OFF AT STARTUP (Active Low Relay) ---
  digitalWrite(pumpRelay, HIGH); 
  // --- Wi-Fi Setup with Fallback AP Mode ---
  WiFi.mode(WIFI_STA); 
  Serial.print("Connecting to Wi-Fi SSID: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  // Try connecting to router for 10 seconds
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nSolaris Skimmer Wi-Fi Station Mode Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP()); 
    
    // Start mDNS Responder (boat.local)
    if (MDNS.begin("boat")) {
      Serial.println("mDNS responder active: visit http://boat.local");
    }
  } else {
    Serial.println("\nWi-Fi Connection Failed. Starting Direct Access Point Fallback...");
    WiFi.mode(WIFI_AP);
    // Create open AP network for field operations.
    bool success = WiFi.softAP("Solaris_Skimmer_AP");
    
    if (success) {
      Serial.print("Access Point Hosted Successfully! SSID: Solaris_Skimmer_AP\nIP Address: ");
      Serial.println(WiFi.softAPIP());
      
      if (MDNS.begin("boat")) {
        Serial.println("mDNS responder active: visit http://boat.local");
      }
    } else {
      Serial.println("CRITICAL ERROR: Failed to start Access Point!");
    }
  }
  // --- Web Server Endpoints ---
  server.on("/", []() {
    server.send(200, "text/html", index_html);
  });
  
  server.on("/forward", handleForward);
  server.on("/backward", handleBackward);
  server.on("/left", handleLeft);
  server.on("/right", handleRight);
  server.on("/stop", handleStop);
  server.on("/pump", handlePump);
  server.on("/autopump", handleAutoPump);
  server.on("/autopilot", handleAutopilot);
  server.on("/status", handleStatus);
  server.begin();
  Serial.println("Solaris Skimmer Web Server active.");
}
// ==========================================
// MAIN LOOP & AUTOPILOT MACHINE
// ==========================================
void loop() {
  server.handleClient();
  
  // --- AUTOPILOT STATE MACHINE ---
  if (autopilotEnabled) {
    unsigned long now = millis();
    if (now - autopilotLastStateChange >= autopilotStateDuration) {
      autopilotLastStateChange = now;
      
      // Cycle through 6 autonomous behaviors (0: Fwd, 1: Turn Port, 2: Turn Stbd, 3: Stationary Skim, 4: Back up, 5: Pause)
      autopilotState = random(0, 6);
      autopilotStateDuration = random(3000, 7500); // randomize behavior durations between 3 to 7.5 seconds
      
      // Speed restriction to 75% to 100% duty cycle when operating active movements under Autopilot
      // PWM duty cycle: 75% is 191, 100% is 255.
      int autoSpeed = random(191, 256); 
      
      // Update telemetry variables so dashboard slider and status HUD reflect the active auto-speed!
      currentSpeedPercent = map(autoSpeed, 0, 255, 0, 100);
      
      switch (autopilotState) {
        case 0: // AUTO_FORWARD (High-Power Sweeping Grid)
          currentDirection = "forward";
          digitalWrite(in1, HIGH); digitalWrite(in2, LOW);
          digitalWrite(in3, HIGH); digitalWrite(in4, LOW);
          writePWM(enA, 0, autoSpeed);
          writePWM(enB, 1, autoSpeed);
          // 80% chance pump is active while heading forward
          if (random(0, 10) > 1) {
            pumpOn();
          } else {
            pumpOff();
          }
          Serial.print("[AUTOPILOT] High-Power Forward Sweep @ PWM: ");
          Serial.println(autoSpeed);
          break;
          
        case 1: // AUTO_TURN_LEFT (Port Avoidance Turn)
          currentDirection = "left";
          digitalWrite(in1, LOW);  digitalWrite(in2, HIGH);
          digitalWrite(in3, HIGH); digitalWrite(in4, LOW);
          writePWM(enA, 0, autoSpeed);
          writePWM(enB, 1, autoSpeed);
          // 50% chance pump runs during port swings
          if (random(0, 2) == 0) pumpOn(); else pumpOff();
          Serial.print("[AUTOPILOT] High-Power Port Spin @ PWM: ");
          Serial.println(autoSpeed);
          break;
          
        case 2: // AUTO_TURN_RIGHT (Starboard Avoidance Turn)
          currentDirection = "right";
          digitalWrite(in1, HIGH); digitalWrite(in2, LOW);
          digitalWrite(in3, LOW);  digitalWrite(in4, HIGH);
          writePWM(enA, 0, autoSpeed);
          writePWM(enB, 1, autoSpeed);
          if (random(0, 2) == 0) pumpOn(); else pumpOff();
          Serial.print("[AUTOPILOT] High-Power Starboard Spin @ PWM: ");
          Serial.println(autoSpeed);
          break;
          
        case 3: // AUTO_SKIM_STATIONARY (Suck in local debris)
          currentDirection = "stop";
          currentSpeedPercent = 0; // Stationary skim speed displays as 0
          digitalWrite(in1, LOW); digitalWrite(in2, LOW);
          digitalWrite(in3, LOW); digitalWrite(in4, LOW);
          writePWM(enA, 0, 0);
          writePWM(enB, 1, 0);
          pumpOn(); // Run conveyor stationary to pull in debris
          Serial.println("[AUTOPILOT] Stationary Skim Active (Intake ON)");
          break;
          
        case 4: // AUTO_REVERSE (Backup maneuver)
          currentDirection = "backward";
          digitalWrite(in1, LOW); digitalWrite(in2, HIGH);
          digitalWrite(in3, LOW); digitalWrite(in4, HIGH);
          writePWM(enA, 0, autoSpeed);
          writePWM(enB, 1, autoSpeed);
          pumpOff(); // conveyor off during backup
          Serial.print("[AUTOPILOT] High-Power Reverse Escape @ PWM: ");
          Serial.println(autoSpeed);
          break;
          
        case 5: // AUTO_PAUSE (Solar Battery Charge cycle)
          currentDirection = "stop";
          currentSpeedPercent = 0; // Pause speed displays as 0
          digitalWrite(in1, LOW); digitalWrite(in2, LOW);
          digitalWrite(in3, LOW); digitalWrite(in4, LOW);
          writePWM(enA, 0, 0);
          writePWM(enB, 1, 0);
          pumpOff(); // Turn off load to maximize solar capture
          Serial.println("[AUTOPILOT] Passive Recharge Mode (Stopped)");
          break;
      }
    }
  }
  delay(2); // Yield to ESP32 Wi-Fi core tasks
}
// ==========================================
// CORE WEB SERVER CONTROLLER HANDLERS
// ==========================================
int getSpeedFromWebsite() {
  int percentage = currentSpeedPercent;
  if (server.hasArg("speed")) {
    percentage = server.arg("speed").toInt();
    if (percentage < 0) percentage = 0;
    if (percentage > 100) percentage = 100;
    currentSpeedPercent = percentage;
  }
  return map(percentage, 0, 100, 0, 255);
}
void handleForward() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  int pwmSpeed = getSpeedFromWebsite();
  
  // Left Thruster Motor A - FWD
  digitalWrite(in1, HIGH); 
  digitalWrite(in2, LOW);
  writePWM(enA, 0, pwmSpeed);
  
  // Right Thruster Motor B - FWD
  digitalWrite(in3, HIGH); 
  digitalWrite(in4, LOW);
  writePWM(enB, 1, pwmSpeed);
  
  if (autoPumpEnabled) {
    pumpOn();
  }
  
  currentDirection = "forward";
  Serial.print("[THRUST] Full Ahead @ Speed: ");
  Serial.println(pwmSpeed);
  server.send(200, "text/plain", "forward");
}
void handleBackward() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  int pwmSpeed = getSpeedFromWebsite();
  
  // Left Thruster Motor A - REV
  digitalWrite(in1, LOW); 
  digitalWrite(in2, HIGH);
  writePWM(enA, 0, pwmSpeed);
  
  // Right Thruster Motor B - REV
  digitalWrite(in3, LOW); 
  digitalWrite(in4, HIGH);
  writePWM(enB, 1, pwmSpeed);
  
  if (autoPumpEnabled) {
    pumpOn();
  }
  
  currentDirection = "backward";
  Serial.print("[THRUST] Full Astern @ Speed: ");
  Serial.println(pwmSpeed);
  server.send(200, "text/plain", "backward");
}
void handleLeft() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  int pwmSpeed = getSpeedFromWebsite();
  
  // Left Thruster Motor A - REV (skid turn helper)
  digitalWrite(in1, LOW);  
  digitalWrite(in2, HIGH);
  writePWM(enA, 0, pwmSpeed);
  
  // Right Thruster Motor B - FWD
  digitalWrite(in3, HIGH); 
  digitalWrite(in4, LOW);
  writePWM(enB, 1, pwmSpeed);
  
  if (autoPumpEnabled) {
    pumpOn();
  }
  
  currentDirection = "left";
  Serial.print("[STEERING] Port Turn @ Speed: ");
  Serial.println(pwmSpeed);
  server.send(200, "text/plain", "left");
}
void handleRight() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  int pwmSpeed = getSpeedFromWebsite();
  
  // Left Thruster Motor A - FWD
  digitalWrite(in1, HIGH); 
  digitalWrite(in2, LOW);
  writePWM(enA, 0, pwmSpeed);
  
  // Right Thruster Motor B - REV (skid turn helper)
  digitalWrite(in3, LOW);  
  digitalWrite(in4, HIGH);
  writePWM(enB, 1, pwmSpeed);
  
  if (autoPumpEnabled) {
    pumpOn();
  }
  
  currentDirection = "right";
  Serial.print("[STEERING] Starboard Turn @ Speed: ");
  Serial.println(pwmSpeed);
  server.send(200, "text/plain", "right");
}
void handleStop() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  
  // Turn off H-Bridge gates
  digitalWrite(in1, LOW); 
  digitalWrite(in2, LOW);
  digitalWrite(in3, LOW); 
  digitalWrite(in4, LOW);
  
  // Write 0 PWM speed
  writePWM(enA, 0, 0);    
  writePWM(enB, 1, 0);
  
  if (autoPumpEnabled) {
    pumpOff();
  }
  
  currentDirection = "stop";
  Serial.println("[THRUST] All Stop.");
  server.send(200, "text/plain", "stop");
}
void handlePump() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  if (server.hasArg("state")) {
    String state = server.arg("state");
    if (state == "on") {
      pumpOn();
    } else if (state == "off") {
      pumpOff();
    }
  }
  Serial.print("[INTAKE] Conveyor Manual Command: ");
  Serial.println(pumpState ? "ON" : "OFF");
  server.send(200, "text/plain", pumpState ? "on" : "off");
}
void handleAutoPump() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  if (server.hasArg("state")) {
    String state = server.arg("state");
    if (state == "true" || state == "1") {
      autoPumpEnabled = true;
    } else if (state == "false" || state == "0") {
      autoPumpEnabled = false;
    }
  }
  Serial.print("[INTAKE] Auto Collection changed: ");
  Serial.println(autoPumpEnabled ? "ENABLED" : "DISABLED");
  server.send(200, "text/plain", autoPumpEnabled ? "true" : "false");
}
void handleAutopilot() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  if (server.hasArg("state")) {
    String state = server.arg("state");
    if (state == "on" || state == "true" || state == "1") {
      autopilotEnabled = true;
      autopilotLastStateChange = 0; // Force immediate behavior selection
      Serial.println("[SYSTEM] AUTOPILOT ACTIVATED");
    } else if (state == "off" || state == "false" || state == "0") {
      autopilotEnabled = false;
      handleStop(); // Disengage motors immediately on abort
      Serial.println("[SYSTEM] AUTOPILOT DEACTIVATED - MANUAL OVERRIDE READY");
    }
  }
  server.send(200, "text/plain", autopilotEnabled ? "on" : "off");
}
void handleStatus() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  
  // Fast raw JSON builder
  String json = "{";
  json += "\"uptime\":" + String(millis() / 1000) + ",";
  json += "\"rssi\":" + String(WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0) + ",";
  json += "\"mode\":\"" + String(WiFi.getMode() == WIFI_AP ? "AP" : "STA") + "\",";
  json += "\"ip\":\"" + String(WiFi.getMode() == WIFI_AP ? WiFi.softAPIP().toString() : WiFi.localIP().toString()) + "\",";
  json += "\"pump\":" + String(pumpState ? "true" : "false") + ",";
  json += "\"autoPump\":" + String(autoPumpEnabled ? "true" : "false") + ",";
  json += "\"autopilot\":" + String(autopilotEnabled ? "true" : "false") + ",";
  json += "\"direction\":\"" + currentDirection + "\",";
  json += "\"speed\":" + String(currentSpeedPercent);
  json += "}";
  
  server.send(200, "application/json", json);
}
void pumpOn() {
  digitalWrite(pumpRelay, LOW); // Active Low Relay ON
  pumpState = true;
}
void pumpOff() {
  digitalWrite(pumpRelay, HIGH); // Active Low Relay OFF
  pumpState = false;
}
