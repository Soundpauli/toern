bool autogenStatusVisible(){return autogenActive()&&appInPatternEditor();}
FLASHMEM static void drawAutogenPageState(unsigned playing,unsigned other,bool ready){
  for(unsigned x=1;x<=appPatternWidth();++x)appSetPixel(x,APP_PATTERN_ROWS,CRGB::Black);
  for(unsigned page=1;page<=8;++page)appSetPixel(page,APP_PATTERN_ROWS,CRGB(0,0,12));
  appSetPixel(autogenMotifSlot(),APP_PATTERN_ROWS,CRGB(210,30,130));
  appSetPixel(playing,APP_PATTERN_ROWS,CRGB(220,220,220));
  appSetPixel(other,APP_PATTERN_ROWS,ready?CRGB(220,180,0):CRGB(200,0,0));
}
FLASHMEM void drawAutogenPages(){
  unsigned playing,other,progress;bool ready;
  autogenUiSnapshot(playing,other,ready,progress);
  drawAutogenPageState(playing,other,ready);
}
FLASHMEM static void drawAutogenActivity(unsigned progress,bool ready,uint32_t now){
  (void)ready;(void)now;
  const bool performance=autogenViewingPerformance();
  const CRGB dim=performance?CRGB(4,12,30):CRGB(30,4,18);
  const CRGB filled=performance?CRGB(40,100,230):CRGB(230,30,150);
  if(appPatternWidth()>=32){
    unsigned cue=0;bool towardFill=false;
    autogenFormCue(cue,towardFill);
    const CRGB cueDim=towardFill?CRGB(48,18,0):CRGB(40,0,0);
    const CRGB cueLit=towardFill?CRGB(255,120,0):CRGB(255,0,0);
    for(unsigned x=16;x<=23;++x)appSetPixel(x,16,x-16<cue?cueLit:cueDim);
    for(unsigned x=24;x<=appPatternWidth();++x)appSetPixel(x,16,x-24<progress?filled:dim);
    return;
  }
  const unsigned first=appPatternWidth()>4?appPatternWidth()-4:1;
  for(unsigned x=first;x<=appPatternWidth();++x)
    appSetPixel(x,16,x-first<progress?filled:dim);
}
FLASHMEM void drawAutogenStatus(){
  if(!autogenStatusVisible())return;
  unsigned playing,other,progress;bool ready;
  autogenUiSnapshot(playing,other,ready,progress);
  drawAutogenPageState(playing,other,ready);
  drawAutogenActivity(progress,ready,millis());
  // Keep the two virtual performance slots visible on both layouts.
  appSetPixel(playing,APP_PATTERN_ROWS,CRGB(220,220,220));
  appSetPixel(other,APP_PATTERN_ROWS,ready?CRGB(220,180,0):CRGB(200,0,0));
}
