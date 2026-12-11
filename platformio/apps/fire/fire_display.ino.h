// FIRE owns its settings graphics and indicators.
static FLASHMEM void drawFireApp() {
  static elapsedMillis frame;
  if(frame<33)return;
  frame=0;syncFireControls();appClearLeds();
  char num[8];
  if(appMatrixWidth()>=24) {
    appDrawText("FIRE",2,10,UI_ORANGE);
    snprintf(num,sizeof(num),"%u",fireSize);appDrawText(num,1,3,UI_ORANGE);
    snprintf(num,sizeof(num),"%u",fireLevel);appDrawText(num,6,3,UI_ORANGE);
    snprintf(num,sizeof(num),"%u",fireGravity);appDrawText(num,14,3,fireFocus==1?UI_WHITE:UI_DIM_WHITE);
    snprintf(num,sizeof(num),"%u",fireColor);appDrawText(num,18,3,fireFocus==2?UI_YELLOW:UI_DIM_YELLOW);
    if(!fireVoice)snprintf(num,sizeof(num),"OFF");
    else if(fireVoice==15)snprintf(num,sizeof(num),"ALL");
    else snprintf(num,sizeof(num),"%u",fireVoice);
    appDrawText(num,22,3,!fireVoice?UI_RED:fireVoice==15?UI_YELLOW:appVoiceColor(fireVoice));
  } else {
    const char *label=fireView==0?"SIZE":fireView==1?"NUM":fireFocus==1?"GRAV":fireFocus==2?"COLR":"VOIC";
    if(fireView==0)snprintf(num,sizeof(num),"%u",fireSize);
    else if(fireView==1)snprintf(num,sizeof(num),"%u",fireLevel);
    else if(fireFocus)snprintf(num,sizeof(num),"%u",fireFocus==1?fireGravity:fireColor);
    else if(!fireVoice)snprintf(num,sizeof(num),"OFF");
    else if(fireVoice==15)snprintf(num,sizeof(num),"ALL");
    else snprintf(num,sizeof(num),"%u",fireVoice);
    appDrawText(label,2,10,UI_ORANGE);appDrawText(num,2,3,UI_WHITE);
  }
  int half = (int)appMatrixWidth() / 2;
  if (half < 1) half = 1;
  int gDots = (fireGravity * half) / 8;
  int cDots = (fireColor * ((int)appMatrixWidth() - half)) / 8;
  for (int x = 1; x <= (int)appMatrixWidth(); x++) {
    CRGB bar = CRGB(0, 0, 0);
    if (x <= half && x <= gDots) {
      bar = CRGB(180, 180, 180);
      if (fireFocus == 1) bar = CRGB(255, 255, 255);
    } else if (x > half && (x - half) <= cDots) {
      bar = CRGB(140, 90, 20);
      if (fireFocus == 2) bar = CRGB(255, 200, 60);
    }
    appSetPixel(x, 8, bar);
  }
  appDrawIndicator('L', 'O', 1);
  appDrawIndicator('L', 'O', 2);
  char focusCode = fireVoice ? 'G' : 'R';
  if (fireFocus == 1) focusCode = 'W';
  else if (fireFocus == 2) focusCode = 'Y';
  appDrawIndicator('L', focusCode, 3);
  appDrawIndicator('L','X',4);appShowLeds();
}
