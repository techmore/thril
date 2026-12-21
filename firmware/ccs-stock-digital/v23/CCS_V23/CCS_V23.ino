// CCS digital stock fixture, Nano R4. Reconstructed from v23 2026-12-17.
// For isolated bench validation only. No certification of machine safety.
// The two inputs are software controls, not a safety-rated two-hand relay.
// See Recovery-notes.md for provenance, behavioral limits and test scope.
#ifndef HOST_TEST
#include <Arduino.h>
#include <Wire.h>
#include <Servo.h>
#include <Adafruit_SH110X.h>
#endif

constexpr char firmware[] = "v23 2026-12-17";
constexpr int LEFT_BTN=7, RIGHT_BTN=8, SERVO_OUT=9;
constexpr int PIN_OUT=10, LEVER_OUT=11, STOCK_OUT=12;
constexpr int STOCK_IN=A0, AUX_HIGH=A2, BEAM=A3;
constexpr int HOME=34, DRIVE=135, MIN_SIGNAL=24, CLEAR_LIMIT=100;
constexpr uint32_t SAMPLE_MS=20, STEP_MS=15, DEBOUNCE_MS=30;
constexpr uint32_t LEVER_MS=1000, SETTLE_MS=500, PLACE_MS=1500, RETURN_MS=600;

enum Stage : uint8_t { WAIT_RELEASE, READY, STARTING, PIN_CHECK, START_DROP,
  LEVER_SUPPORT, SERVO_DRIVE, SERVO_SETTLE, PIN_PLACEMENT, RETURN_DELAY,
  SERVO_RETURN, SERVO_SETUP };
enum Result : uint8_t { NONE, COMPLETE, RELEASED, NO_STOCK, NO_PIN,
  EXTENSION, UNVERIFIED, TOO_LOW, SERVO_FAULT };
enum Signal : uint8_t { UNKNOWN_SIGNAL, LOW_SIGNAL, BLOCKED, CLEAR_BEAM };
enum Screen : uint8_t { BLANK, WAITING, NOT_READY, READY_SCREEN, CHECKING,
  PLACING, RETURNING, DONE, STOPPED, LOAD, INSERT_PIN, EXT_ERROR,
  CHECK_BEAM, CHECK_SENSOR, FAULT_SCREEN, DIAG };
const char* const names[]={"Wait for release","Ready","Starting","Pin check",
  "Start drop","Lever support","Servo drive","Servo settle","Pin placement",
  "Return delay","Servo return","Servo setup"};
Servo servo;
Adafruit_SH1106G oled(128,64,&Wire,-1);
Stage stage=WAIT_RELEASE, failedAt=WAIT_RELEASE, lowStage=READY;
Result result=NONE;
Signal candidate=UNKNOWN_SIGNAL, shown=UNKNOWN_SIGNAL;
Screen previous=BLANK;
bool oledOK=false, diagnostics=false, report=false, recovery=false;
bool clearVerified=false, secondWindow=false;
uint32_t since=0, lastStep=0, lastSample=0, stoppedAt=0, lowEvents=0;
uint16_t sum=0;
uint8_t countSamples=0, clearCount=0, blockedCount=0, releasedMask=0;
int angle=HOME, pinCheck=-1, lastLow=-1;

void allOff(){
  digitalWrite(PIN_OUT,LOW);
  digitalWrite(LEVER_OUT,LOW);
  digitalWrite(STOCK_OUT,LOW);
}
void enter(Stage next,uint32_t now){ stage=next; since=now; }
void reject(Result why,uint32_t now){
  failedAt=stage; result=why; report=true;
  enter(WAIT_RELEASE,now);
}
bool stepTo(int target,uint32_t now){
  if(now-lastStep<STEP_MS) return false;
  if(angle==target) return true;
  angle += target>angle ? 1 : -1;
  servo.write(angle);
  lastStep=now;
  return false;
}
Signal classify(int raw){
  return raw<MIN_SIGNAL ? LOW_SIGNAL : raw<CLEAR_LIMIT ? BLOCKED : CLEAR_BEAM;
}
void resetWindow(){ sum=0; countSamples=0; }
void recordLow(int raw){
  lastLow=raw; lowStage=stage; ++lowEvents;
  clearCount=blockedCount=0; resetWindow();
  recovery=true; clearVerified=false;
  candidate=shown=LOW_SIGNAL;
}
// A bad sample during PIN_CHECK must not be hidden by averaging.
int sampleWindow(uint32_t now){
  if(now-lastSample<SAMPLE_MS) return -1;
  lastSample=now;
  int raw=analogRead(BEAM);
  if(raw<0 || (stage==PIN_CHECK && classify(raw)!=BLOCKED)){
    resetWindow(); return raw;
  }
  sum+=raw;
  if(++countSamples<5) return -1;
  int mean=sum/5;
  resetWindow(); return mean;
}
bool pinFailed(int raw,uint32_t now){
  Signal v=classify(raw);
  if(v==LOW_SIGNAL){ recordLow(raw); reject(TOO_LOW,now); }
  else if(v==CLEAR_BEAM) reject(NO_PIN,now);
  else if(recovery) reject(UNVERIFIED,now);
  else return false;
  return true;
}
void monitorBeam(bool handsOff,uint32_t now){
  if(recovery){
    if(!handsOff){ clearCount=blockedCount=0; return; }
    if(now-lastSample<SAMPLE_MS) return;
    lastSample=now;
    Signal v=classify(analogRead(BEAM));
    blockedCount=v==BLOCKED ? blockedCount+1 : 0;
    clearCount=v==CLEAR_BEAM ? clearCount+1 : 0;
    if(v==LOW_SIGNAL) shown=v;
    if(blockedCount>=25 || clearCount>=10){
      clearVerified=clearCount>=10; recovery=false;
      candidate=shown=v; resetWindow(); previous=BLANK;
    }
    return;
  }
  int raw=sampleWindow(now);
  if(raw<0) return;
  Signal v=classify(raw);
  if(v==LOW_SIGNAL) recordLow(raw);
  else if(candidate==v){
    shown=v;
    if(v==CLEAR_BEAM) clearVerified=true;
  }
  candidate=v;
}

void setup(){
  allOff();
  pinMode(PIN_OUT,OUTPUT); pinMode(LEVER_OUT,OUTPUT); pinMode(STOCK_OUT,OUTPUT);
  pinMode(LEFT_BTN,INPUT_PULLUP); pinMode(RIGHT_BTN,INPUT_PULLUP);
  pinMode(STOCK_IN,INPUT); pinMode(BEAM,INPUT); analogReadResolution(10);
  pinMode(AUX_HIGH,OUTPUT); digitalWrite(AUX_HIGH,HIGH);
  Serial.begin(9600);
  Wire.begin(); Wire.setWireTimeout(5000,false);
  oledOK=oled.begin(0x3c,true);
  if(oledOK){ oled.setTextColor(1); oled.setTextWrap(false); }
  else Serial.println("OLED unavailable");
  // The Renesas Servo library returns 1 on success, 0 on failure.
  if(servo.attach(SERVO_OUT,500,2500)) servo.write(HOME);
  else {
    if(servo.attached()) servo.detach();
    digitalWrite(SERVO_OUT,LOW); pinMode(SERVO_OUT,OUTPUT);
    result=SERVO_FAULT; report=true; stage=SERVO_SETUP;
  }
  since=millis();
}

void drawScreen(Screen screen,bool left,bool right,uint32_t now);
void idleService(bool left,bool right,uint32_t now);

// Recovered dispatch table at 0x4F28. Avoid serial and OLED traffic while
// actively stepping the servo or holding an output on.
void loop(){
  bool left=digitalRead(LEFT_BTN)==LOW, right=digitalRead(RIGHT_BTN)==LOW;
  bool both=left && right;
  uint32_t now=millis();
  if(!both && ((stage>=STARTING && stage<=RETURN_DELAY) ||
               (stage==SERVO_RETURN && result==NONE))){
    allOff(); failedAt=stage;
    releasedMask=(!left?1:0)|(!right?2:0);
    result=RELEASED; lastStep=now-STEP_MS;
    enter(SERVO_RETURN,now);
    return;
  }
  if((stage==PIN_CHECK || stage==START_DROP) && digitalRead(STOCK_IN)!=HIGH){
    reject(NO_STOCK,now); return;
  }
  switch(stage){
    case WAIT_RELEASE:
      if(left || right) since=now;
      else {
        if(now-since<DEBOUNCE_MS) return;
        enter(READY,now); previous=BLANK;
      }
      break;
    case READY:
      if(!both) since=now;
      else if(now-since>=DEBOUNCE_MS){
        drawScreen(CHECKING,left,right,now);
        enter(STARTING,now); return;
      }
      break;
    case STARTING:
      clearCount=blockedCount=0; result=NONE; pinCheck=-1;
      secondWindow=false; candidate=shown=UNKNOWN_SIGNAL;
      resetWindow(); lastSample=now-SAMPLE_MS;
      enter(PIN_CHECK,now); return;
    case PIN_CHECK: {
      int raw=sampleWindow(now);
      if(raw<0) return;
      pinCheck=raw;
      if(pinFailed(raw,now)) return;
      if(!clearVerified && !secondWindow){ secondWindow=true; return; }
      drawScreen(PLACING,left,right,now);
      enter(START_DROP,now); return;
    }
    case START_DROP:
      pinCheck=analogRead(BEAM);
      if(pinFailed(pinCheck,now)) return;
      digitalWrite(LEVER_OUT,HIGH);
      enter(LEVER_SUPPORT,millis()); return;
    case LEVER_SUPPORT:
      if(now-since>=LEVER_MS){
        digitalWrite(STOCK_OUT,HIGH); lastStep=now-STEP_MS;
        enter(SERVO_DRIVE,now);
      }
      return;
    case SERVO_DRIVE:
      if(stepTo(DRIVE,now)) enter(SERVO_SETTLE,now);
      return;
    case SERVO_SETTLE:
      if(now-since>=SETTLE_MS){
        digitalWrite(PIN_OUT,HIGH); enter(PIN_PLACEMENT,now);
      }
      return;
    case PIN_PLACEMENT:
      if(now-since>=PLACE_MS){
        allOff(); enter(RETURN_DELAY,now); drawScreen(RETURNING,left,right,now);
      }
      return;
    case RETURN_DELAY:
      if(now-since>=RETURN_MS) enter(SERVO_RETURN,now);
      return;
    case SERVO_RETURN:
      if(stepTo(HOME,now)){
        if(result==RELEASED) stoppedAt=now;
        else result=COMPLETE;
        report=true; enter(WAIT_RELEASE,now);
      }
      return;
    case SERVO_SETUP: break;
  }
  idleService(left,right,now);
}

void statusLine(bool left,bool right,bool stock){
  const char* const reason[]={"","","Start button released: ","No stock: ",
    "Pin missing: ","Extension [X]: ","Beam unverified: ","A3 signal too low: ","Servo fault: "};
  Serial.print("Stage="); Serial.print(names[stage]);
  Serial.print(" L="); Serial.print(left);
  Serial.print(" R="); Serial.print(right);
  Serial.print(" stock="); Serial.print(stock);
  Serial.print(" extension=disabled dwellMs="); Serial.print(LEVER_MS);
  Serial.print(" A3="); Serial.print(analogRead(BEAM));
  Serial.print(" pinCheck="); Serial.print(pinCheck);
  Serial.print(" min="); Serial.print(MIN_SIGNAL);
  Serial.print(" limit="); Serial.print(CLEAR_LIMIT);
  Serial.print(" servoCmd="); Serial.print(angle);
  Serial.print(" OLED="); Serial.print(oledOK);
  Serial.print(" recovery="); Serial.print(recovery);
  Serial.print(" clearBeam="); Serial.print(clearVerified);
  Serial.print(" lowEvents="); Serial.print(lowEvents);
  Serial.print(" lastLow="); Serial.print(lastLow);
  Serial.print(" lowStage="); Serial.print(lastLow<0?"none":names[lowStage]);
  Serial.print(" FW="); Serial.println(firmware);
  if(result>COMPLETE){
    Serial.print("Last attempt: "); Serial.print(reason[result]); Serial.println(names[failedAt]);
    if(result==RELEASED){
      Serial.print("Released="); Serial.println(releasedMask==1?"L":releasedMask==2?"R":"L+R");
    }
  }
}
void idleService(bool left,bool right,uint32_t now){
  bool stock=digitalRead(STOCK_IN)==HIGH;
  if(stage==READY) monitorBeam(!left && !right,now);
  if(report){ report=false; statusLine(left,right,stock); }
  if(Serial.available()){
    int c=Serial.read();
    if(c=='?') report=true;
    if(c=='d' || c=='D') diagnostics=!diagnostics;
  }
  Screen view=stage!=READY ? WAITING :
    stock && !recovery && shown==BLOCKED ? READY_SCREEN : NOT_READY;
  switch(result){
    case COMPLETE: view=DONE; break;
    case RELEASED: view=STOPPED; break;
    case NO_STOCK: if(stage!=READY || !stock) view=LOAD; break;
    case NO_PIN: if(shown!=BLOCKED) view=INSERT_PIN; break;
    case EXTENSION: view=EXT_ERROR; break;
    case UNVERIFIED: if(recovery) view=CHECK_BEAM; break;
    case TOO_LOW: if(recovery) view=shown==BLOCKED?CHECK_BEAM:CHECK_SENSOR; break;
    default: break;
  }
  if(diagnostics && view!=LOAD && view!=EXT_ERROR) view=DIAG;
  if(stage==SERVO_SETUP) view=FAULT_SCREEN;
  drawScreen(view,left,right,now);
}

void buttonBox(int x,char label,bool down){
  if(down) oled.fillRect(x,0,17,9,1);
  else oled.drawRect(x,0,17,9,1);
  oled.setTextColor(down?0:1); oled.setCursor(x+6,1); oled.print(label);
  oled.setTextColor(1);
}
void drawScreen(Screen view,bool left,bool right,uint32_t now){
  if(!oledOK) return;
  static uint32_t drawn=0;
  static uint8_t oldKeys=0,oldBlink=0;
  static Signal oldSignal=UNKNOWN_SIGNAL;
  static bool oldStock=false;
  bool sensors=stage==READY && (view==NOT_READY || view==READY_SCREEN ||
    view==DONE || view==STOPPED || view==INSERT_PIN || view==CHECK_BEAM || view==CHECK_SENSOR);
  bool stock=sensors && digitalRead(STOCK_IN)==HIGH;
  Signal pin=sensors?shown:UNKNOWN_SIGNAL;
  uint8_t keys=view==DIAG?0:left+2*right;
  uint8_t blink=view==STOPPED && now-stoppedAt<2000 && ((now-stoppedAt)/250)%2 ? releasedMask:0;
  if(previous==view && keys==oldKeys && oldSignal==pin && oldStock==stock &&
     oldBlink==blink && (view!=DIAG || now-drawn<250)) return;
  previous=view; oldKeys=keys; oldSignal=pin; oldStock=stock; oldBlink=blink; drawn=now;

  const char* const title[]={"","Waiting","Waiting","Ready","Running","Running",
    "Running","Complete","Stopped","No stock","No pin","Extension [X]",
    "Check A3","Check sensor","Fault","Diag"};
  const char* const detail[]={"","","","","Checking pin","Placing pin","Returning home","",
    releasedMask==1?"Left button released":releasedMask==2?"Right button released":"Both buttons released",
    "Load stock","Insert roll pin","Switch not pressed","Waiting for signal",
    "A3 signal too low","Servo setup failed",""};
  oled.clearDisplay(); oled.setTextSize(1); oled.setCursor(44,0); oled.print(firmware);
  if(view==DIAG){
    oled.setCursor(0,10); oled.print("L "); oled.print(left); oled.print("  R "); oled.println(right);
    oled.print("A3 "); oled.print(analogRead(BEAM)); oled.print(" / limit "); oled.println(CLEAR_LIMIT);
    oled.print("Pin check "); oled.println(pinCheck);
    oled.print("Servo cmd "); oled.println(angle);
    const char* const reason[]={"","","Start button released","No stock","Pin missing",
      "Extension [X]","Beam unverified","A3 signal too low","Servo fault"};
    if(result>COMPLETE){ oled.println(reason[result]); oled.println(names[failedAt]); }
    else oled.println(names[stage]);
  } else {
    if(!(blink&1)) buttonBox(0,'L',left);
    if(!(blink&2)) buttonBox(20,'R',right);
    int offset=(view==NOT_READY || view==READY_SCREEN)?8:0;
    oled.setCursor(0,10+offset); oled.setTextSize(view==EXT_ERROR?1:2);
    oled.print(title[view]); oled.setTextSize(1);
    oled.setCursor(0,35); oled.print(detail[view]);
    if(sensors){
      oled.setCursor(0,44); oled.print(pin==CLEAR_BEAM?"PIN [X]":pin==BLOCKED?"PIN [I]":"PIN [?]");
      oled.setCursor(72,44); oled.print(stock?"STOCK [I]":"STOCK [X]");
    } else if(view==PLACING){ oled.setCursor(0,44); oled.print("PIN [I]"); }
    if(view==STOPPED && failedAt==PIN_PLACEMENT){
      oled.setCursor(0,44); oled.print("Inspect part first");
    }
    oled.setCursor(0,53);
    if(view==FAULT_SCREEN) oled.print("Call maintenance");
    else if(view<=READY_SCREEN || (view>=DONE && view<=CHECK_SENSOR)){
      if(stage==WAIT_RELEASE || (recovery && (left || right))) oled.print("Release both buttons");
      else if(view==EXT_ERROR) oled.print("Press both to retry");
      else if(view!=LOAD && view!=INSERT_PIN){
        if(sensors && !stock) oled.print(pin==CLEAR_BEAM?"Load stock and pin":"Load stock");
        else if(pin==LOW_SIGNAL) oled.print("Check A3 sensor");
        else if(pin==CLEAR_BEAM) oled.print("Insert roll pin");
        else if(sensors && recovery) oled.print("Check beam");
        else if(sensors && pin==UNKNOWN_SIGNAL) oled.print("Checking pin");
        else oled.print("Press both to start");
      }
    }
    int progress=view==READY_SCREEN?0:view==CHECKING?1:view==PLACING?2:
      view==RETURNING?3:view==DONE?4:view==STOPPED?(failedAt<=PIN_CHECK?0:1):-1;
    if(progress>=0){
      oled.drawRect(0,27+offset,128,5,1);
      for(int k=0;k<progress;k++) oled.fillRect(1+32*k,28+offset,30,3,1);
    }
  }
  oled.display();
}
