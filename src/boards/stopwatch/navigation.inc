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

// Only skip the cooldown for a new Back edge. The main loop still consumes
// wake taps. Use the previous timestamp because the frame clock predates poll.
static void stopwatchAllowBack() {
    if(millis()-lastTouch <= TOUCH_DEBOUNCE_MS) lastTouch-=TOUCH_DEBOUNCE_MS+1;
}

template<typename F>
static bool stopwatchBackHit(F hit, StickPt& at) {
    // Validate the drawn target with this screen's own hit test. Modals
    // and screens without a matching footer use the normal fallback.
    int x,y;
    if(StopWatchUI::backPoint(x,y) && hit(x,y)) {
        at={(int16_t)x,(int16_t)y,0};
        return true;
    }
    return stickSweep(hit,at);
}

static TouchPoint stopwatchPoll() {
    const uint16_t ctx=stopwatchContext();
    if(StopWatchUI::context()!=ctx) return {false,0,0};
    const bool changed=ctx!=s_watchContext;
    if(changed) {
        if(s_watchDepth && s_watchTrail[s_watchDepth-1]==ctx) --s_watchDepth;
        else if(s_watchContext!=0xffff) {
            if(s_watchDepth==16) {for(int i=1;i<16;++i)s_watchTrail[i-1]=s_watchTrail[i];--s_watchDepth;}
            s_watchTrail[s_watchDepth++]=s_watchContext;
        }
        s_watchParent=s_watchDepth ? (AppState)(s_watchTrail[s_watchDepth-1]/64) : AppState::CLEAR;
        s_watchContext=ctx; s_stickHoldUntil=0; s_stickDrag=0; s_listPend=0; s_stickPtsAt=0;
    }
    const bool back=s_watchActions==StopWatchInput::BACK;
    if(back) {
        // Finish the preceding synthetic tap before consuming the queued
        // yellow click. Otherwise stickPoll drops it during a SELECT hold.
        s_listPend=0; s_stickHoldUntil=0; s_stickDrag=0;
        if(prevTouchValid) return {false,0,0};
        stopwatchAllowBack();
    } else if(prevTouchValid && !s_watchActions && !s_stickHoldUntil && !s_stickDrag && !s_listPend) {
        // Release the tap before rebuilding the cursor's list of targets.
        return {false,0,0};
    }
    // Keep a stable item selected when asynchronous scan results change.
    // A pending list scroll chooses its new edge row in stickListSettle.
    if(!s_listPend && !s_stickHoldUntil) {
        StickPt current[STICK_STOPS_MAX];const uint8_t k=stickStops(current,changed);
        int ids[STICK_STOPS_MAX];for(uint8_t i=0;i<k;++i)ids[i]=stopwatchFocusId(current[i]);
        s_stickStop=s_watchFocus.restore(ctx,ids,k);
    }
    const TouchPoint result=stickPoll();
    if(back) {
        // BACK is already debounced. Send the up edge next frame, even
        // on screens that normally wait 120 ms for a simulated key tap.
        s_stickHoldUntil=0;
        return result;
    }
    StickPt points[STICK_STOPS_MAX];const uint8_t n=stickStops(points);
    if(s_stickStop<n) s_watchFocus.save(ctx,stopwatchFocusId(points[s_stickStop]),s_stickStop);
    return result;
}
