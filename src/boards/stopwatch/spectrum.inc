// Spectrum has its own boot loop, without the normal frame and input polling.
// Use the watch's frame and M5GFX transport, never TFT_eSPI's panel bus.
static WatchMedia::SpectrumInput watchChart;
static int watchChartFocus=-1;

static void spectrumStrip(int y,int w,int n,uint16_t* px) {
    WatchMedia::spectrumStrip(frame,y,w,n,px);
}
static void watchChartBegin() {
    frame.setColorDepth(8);
    if(!frame.createSprite(466,466)) spectrumRestart(false);
    frame.fillRect(0,0,466,466,Theme::BG);
    StopWatch::brightness(Settings::brightness());
}
static void watchChartHands() {
    StopWatch::update();
    int16_t x=0,y=0;
    const bool touch=StopWatch::readTouch(x,y);
    if(touch) watchChartFocus=-1;
    if(watchChart.sample(touch,x,y,millis())) spectrumRestart(false);
    bool left,right,edge;
    uint32_t at;
    do {
        edge=StopWatch::buttonSample(left,right,at);
        const auto action=s_watchInput.tick(left,right,at,false,touch);
        if(action & (StopWatchInput::BACK|StopWatchInput::HOME)) spectrumRestart(false);
        if(action & StopWatchInput::NEXT) watchChartFocus=(watchChartFocus+1)%6;
        if(action & StopWatchInput::SELECT) {
            if(watchChartFocus<0) watchChartFocus=0;
            else if(WatchMedia::spectrumPress(watchChartFocus)) spectrumRestart(false);
        }
    } while(edge);
}
static void watchChartPresent() {
    WatchMedia::spectrumKeys(frame,watchChartFocus,watchChart.key);
    StopWatch::push(frame.buf(),466,466,0,0);
}
