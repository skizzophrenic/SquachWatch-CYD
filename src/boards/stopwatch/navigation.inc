// Included by main.cpp for access to its private navigation state.
static StopWatchInput::FocusMemory s_watchFocus;
static AppState s_watchParent=AppState::CLEAR;
static uint16_t s_watchTrail[16];
static uint8_t s_watchDepth=0;
static int stopwatchFocusId(const StickPt& p) {
    const int id=stickRegionId(p.x,p.y);
    return id>=0 ? id : 100000 + p.y*512+p.x;
}
static SmallKeys smallKeysRead() {
    // Leave a blue click queued until the shared list scroll settles.
    if (s_listPend && s_watchActions == StopWatchInput::NEXT) return SmallKeys{};
    const uint8_t a = s_watchActions;
    s_watchActions = 0;
    SmallKeys k = {};
    k.next = a & StopWatchInput::NEXT;
    k.select = a & StopWatchInput::SELECT;
    k.back = a & StopWatchInput::BACK;
    k.home = a & StopWatchInput::HOME;
    if (k.back && stopwatchBackOverride()) k.back = false;
    return k;
}

static TouchPoint stopwatchPoll() {
    const uint16_t ctx=stopwatchContext();
    if(StopWatchUI::context()!=ctx) return {false,0,0};
    if(ctx!=s_watchContext) {
        if(s_watchDepth && s_watchTrail[s_watchDepth-1]==ctx) --s_watchDepth;
        else if(s_watchContext!=0xffff) {
            if(s_watchDepth==16) {for(int i=1;i<16;++i)s_watchTrail[i-1]=s_watchTrail[i];--s_watchDepth;}
            s_watchTrail[s_watchDepth++]=s_watchContext;
        }
        s_watchParent=s_watchDepth ? (AppState)(s_watchTrail[s_watchDepth-1]/64) : AppState::CLEAR;
        s_watchContext=ctx; s_stickHoldUntil=0; s_stickDrag=0; s_listPend=0; s_stickPtsAt=0;
        StickPt points[STICK_STOPS_MAX]; const uint8_t n=stickStops(points,true);
        int ids[STICK_STOPS_MAX];for(uint8_t i=0;i<n;++i)ids[i]=stopwatchFocusId(points[i]);
        s_stickStop=s_watchFocus.restore(ctx,ids,n);
    }
    // Keep a stable item selected when asynchronous scan results change.
    // A pending list scroll chooses its new edge row in stickListSettle.
    if(!s_listPend && !s_stickHoldUntil) {
        StickPt current[STICK_STOPS_MAX];const uint8_t k=stickStops(current);
        int ids[STICK_STOPS_MAX];for(uint8_t i=0;i<k;++i)ids[i]=stopwatchFocusId(current[i]);
        s_stickStop=s_watchFocus.restore(ctx,ids,k);
    }
    const TouchPoint result=stickPoll();
    StickPt points[STICK_STOPS_MAX];const uint8_t n=stickStops(points);
    if(s_stickStop<n) s_watchFocus.save(ctx,stopwatchFocusId(points[s_stickStop]),s_stickStop);
    return result;
}
