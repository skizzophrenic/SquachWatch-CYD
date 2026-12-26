// SquachWatch-CYD -- NEWSROOM: the staff (included by ui_signal.cpp).
//
// Squachy anchors most nights. The rest of the newsroom have their own
// shifts (see pickAnchor), host their own segments and sit on THE PANEL.
// Every anchor has a voice: how they open, how they read each kind of
// catch, how they hand over to whatever is next and how they say goodnight.
// A story is put together from parts -- the facts, the anchor's turn, the
// handoff -- each chosen by what the board heard, so the same catch reads
// differently from night to night and from anchor to anchor.
//
// The jokes are the builder's: the cable, the BOOT button, the case that
// almost fits. The shows they're told like only shape the telling.
#pragma once

void petSay(TFT_eSPI& t, int cx, int bottom, int maxW, const char* line);

// ---- voices ------------------------------------------------------------------------------
// turn[]: 0 camera, 1 tracker, 2 drone, 3 hacker gadget, 4 listener, 5 anything else.
// toss[]: the handoff, '%s' for what's next. '|' breaks a line.
struct Voice {
    const char* open[4];
    const char* quiet[3];
    const char* turn[6][2];
    const char* toss[3];
    const char* off[2];
};
const Voice VOICES[ST_N] = {
    {   // SQUACHY
        { "GOOD EVENING.|%K DEVICES.|I KNOW THEM ALL.", "TONIGHT: %K THINGS|ON THE AIR, AND|ONE BIGFOOT. HI.", "GOOD EVENING. THE|BOARD IS ON. THE|CASE IS MOSTLY ON.", "WE'RE LIVE. THE|CABLE HELD. NOBODY|TOUCH THE CABLE." },
        { "QUIET ONE TONIGHT.|JUST ME AND|THE ROUTER.", "NOTHING ON THE|SCOPE. I CHECKED.|THREE TIMES.", "SLOW NEWS NIGHT.|A GOOD NIGHT TO|LABEL CABLES." },
        { { "SMILE. IT ALREADY|HAS YOUR GOOD SIDE.", "NO LIGHT ON IT.|THAT'S A CHOICE|SOMEBODY MADE." },
          { "CHECK YOUR BAG.|THEN CHECK IT|AGAIN.", "IT'S SMALL. IT'S|PATIENT. IT'S IN|YOUR STUFF." },
          { "LOOK UP. NO,|THE OTHER UP.", "IT'S FLYING. I'M|SITTING. I WIN." },
          { "SOMEBODY BROUGHT|THEIR TOYS.|RESPECT.", "I HAVE THE SAME|GADGET. IT'S IN|A DRAWER." },
          { "IT CAN HEAR US.|SAY SOMETHING NICE.", "IT'S LISTENING.|I'LL SPEAK UP." },
          { "A DEVICE, DOING|DEVICE THINGS.", "NEW FRIEND. NO|NAME YET. WE'LL|THINK OF ONE." } },
        { "OVER TO|%s.", "STAY WITH US.|%s|IS NEXT.", "AND NOW:|%s." },
        { "THAT'S THE NEWS.|HACK THE PLANET.", "GOOD NIGHT. LEAVE|THE BOARD|PLUGGED IN." },
    },
    {   // AGENT TINFOIL
        { "GOOD EVENING. OR|IS IT. %K DEVICES.|WRITE THAT DOWN.", "%K SIGNALS. THEY|WANT YOU TO THINK|THAT'S NORMAL.", "CHANNEL %C IS|BUSY, THEY SAY.|WHO IS 'THEY'?", "I'M NOT SAYING|THE ROUTER KNOWS.|I'M SAYING ASK IT." },
        { "NOTHING ON THE AIR.|EXACTLY WHAT THEY|WANT YOU TO SEE.", "TOO QUIET. NOBODY|IS THIS QUIET BY|ACCIDENT.", "SILENCE. I'VE|DOUBLED THE FOIL." },
        { { "A CAMERA WITH NO|LIGHT. ASK WHO|THAT LIGHT WAS FOR.", "IT RECORDS. BUT|WHO WATCHES THE|RECORDINGS? HMM." },
          { "A TAG IN YOUR BAG.|THINK ABOUT WHO|PACKED THAT BAG.", "IT FOLLOWS. THEY|ALL FOLLOW. SOME|JUST SAY SO." },
          { "IT'S NOT A BIRD.|BIRDS DON'T HAVE|FIRMWARE.", "OVERHEAD. ALWAYS|OVERHEAD." },
          { "A GADGET. OR SO|IT WANTS US|TO THINK.", "SOMEONE IS SCANNING.|SO ARE WE. WE'RE|THE GOOD ONES." },
          { "IT'S LISTENING.|SO AM I. WHO'S|LISTENING TO ME?", "MICROPHONE ON.|FOIL ON. EVEN." },
          { "%N. NOT IN ANY|RECORD. I CHECKED.|ONE RECORD.", "A DEVICE. OR A|DEVICE PRETENDING." } },
        { "%s.|IF THAT'S REALLY|WHAT IT IS.", "NOW:|%s.|STAY CURIOUS.", "NEXT:|%s. THEY DON'T|WANT YOU TO WATCH." },
        { "STAY CURIOUS. STAY|UNPLUGGED. NOT ME.|I POWER THIS.", "GOOD NIGHT.|CHECK YOUR BAG." },
    },
    {   // THE ELDER
        { "IN MY DAY WE HAD|ONE DEVICE. IT|SCREAMED. WE LOVED IT.", "%K DEVICES. WE HAD|ONE WIRE AND WE|SHARED IT.", "GOOD EVENING. I'VE|BEEN UP SINCE|2400 BAUD.", "BACK THEN A FLASH|TOOK AN HOUR AND|YOU SAID THANK YOU." },
        { "QUIET. LIKE WAITING|THREE DAYS FOR ONE|PICTURE TO LOAD.", "NOTHING ON. GOOD.|LET A BOARD REST.", "SLOW NIGHT. I'LL|TELL YOU ABOUT|SERIAL CABLES." },
        { { "A CAMERA. WE HAD|NEIGHBOURS FOR|THAT.", "WE USED TO PAY TO|HAVE OUR PICTURE|TAKEN." },
          { "A TAG THE SIZE OF|A COIN. WE FOLLOWED|PEOPLE ON FOOT.", "WE LOST OUR KEYS|THE HONEST WAY." },
          { "A FLYING CAMERA.|WE HAD A KITE.|IT WAS ENOUGH.", "IN MY DAY THE SKY|WAS JUST WEATHER." },
          { "KIDS THESE DAYS|HACK IN THEIR|POCKETS.", "WE HAD ONE TOOL.|A SCREWDRIVER.|STILL HAVE IT." },
          { "IT LISTENS. SO DID|THE PARTY LINE.|SAME THING.", "SPEAK UP. IT CAN'T|HEAR YOU. IT CAN." },
          { "ANOTHER DEVICE.|I'LL LEARN ITS|NAME NEXT WEEK.", "WE CALLED THAT|A BOX. IT WORKED." } },
        { "NOW:|%s.|WAKE ME AFTER.", "OVER TO|%s. IN MY DAY|THAT TOOK A WEEK.", "%s.|ZZZ. I'M AWAKE.|GO AHEAD." },
        { "IN MY DAY THE|SIGN-OFF TOOK ELEVEN|MINUTES. GOOD NIGHT.", "GOOD NIGHT.|UNPLUG NOTHING." },
    },
    {   // OVERNIGHT DALE
        { "IT'S LATE. I'M|STILL HERE. YOU'RE|STILL HERE.", "%K DEVICES. I'VE|NAMED THEM ALL.|I WON'T SAY WHAT.", "HOUR 72 AT THE|DESK. THE SODA|IS WARM.", "NIGHT SHIFT. THE|SCREEN IS THE ONLY|LIGHT. HI, SCREEN." },
        { "NOTHING. JUST THE|FAN. WE TALK NOW.", "QUIET. TOO QUIET.|NO. JUST QUIET.", "NOBODY OUT THERE.|EXCEPT ME. I'M|NOT OUT THERE." },
        { { "THAT CAMERA'S|WATCHED ME FOR|HOURS. WE'RE CLOSE.", "IT DOESN'T BLINK.|NEITHER DO I.|ANYMORE." },
          { "A TAG, FOLLOWING|SOMEONE HOME. AT|LEAST IT HAS A HOME.", "IT'S BEEN HERE|%M. IT'S PART|OF THE SET NOW." },
          { "SOMETHING FLYING|AT THIS HOUR.|WHAT ARE ITS HOURS.", "A DRONE. ALSO UP|LATE. RESPECT." },
          { "SOMEBODY'S UP|HACKING. ME TOO.|THE VENDING MACHINE.", "A GADGET. NOBODY|GOOD IS UP THIS|LATE. HI." },
          { "IT'S LISTENING.|FINALLY. SOMEONE|LISTENS.", "IT HEARS THE FAN.|IT HEARS ME.|SORRY." },
          { "%N. WE'VE BEEN|THROUGH A LOT.|TONIGHT.", "ANOTHER ONE. THEY|KEEP COMING. I|KEEP SITTING." } },
        { "%s.|I'LL BE HERE. I'M|ALWAYS HERE.", "OVER TO|%s. SOMEONE|CHECK ON ME.", "NEXT:|%s.|DON'T LEAVE." },
        { "I'M TOLD I CAN GO|HOME. I DON'T KNOW|WHERE THAT IS.", "GOOD NIGHT. OR|MORNING. WHO KNOWS." },
    },
    {   // CAPTAIN SIGNAL
        { "AHOY. CHANNEL %C|RUNS ROUGH TONIGHT.|I'VE SEEN WORSE.", "%K VESSELS IN THE|HARBOUR. MOST OF|THEM ROUTERS.", "WEEKEND WATCH.|HOIST THE ANTENNA.|GENTLY.", "SET SAIL. THE|CABLE'S THE ANCHOR.|DON'T PULL IT." },
        { "BECALMED. NOT A|SIGNAL ON THE SEA.", "CALM WATERS. I'LL|SWAB THE PORTS.", "NOTHING ON THE|HORIZON BUT|CHANNEL %C." },
        { { "A SPYGLASS ON THE|WALL. IT SEES THE|WHOLE DECK.", "A CAMERA. SMILE,|YE SCALLYWAG." },
          { "A STOWAWAY IN YOUR|BAG. CHECK|THE HOLD.", "IT'S RIDING ALONG.|NO TICKET.|NO SHAME." },
          { "A GULL WITH|PROPELLERS. KEEP|YOUR CHIPS CLOSE.", "SOMETHING IN THE|RIGGING. IT'S|A DRONE." },
          { "A PIRATE GADGET.|I KNOW ONE WHEN|I SEE ONE.", "SOMEONE'S BOARDING|THE WIFI. REPEL!|POLITELY." },
          { "EARS ON THE DECK.|MIND YER TONGUE.", "IT HEARS THE SEA.|IT'S JUST THE FAN." },
          { "%N. A STRANGE|FLAG ON THAT ONE.", "A NEW SHIP. NO|NAME PAINTED ON." } },
        { "HARD TO PORT:|%s.", "ALL HANDS TO|%s.", "WE SAIL ON TO|%s." },
        { "DROP ANCHOR. NOT|THE ANTENNA. LEAVE|THE ANTENNA.", "FAIR WINDS. GOOD|SIGNAL. GOOD NIGHT." },
    },
    {   // SUNNY
        { "HI FRIENDS! %K NEW|PALS NEARBY! SAY HI!|NOT OUT LOUD!", "GOOD NEWS TONIGHT!|THE CABLE WORKS!|WE THINK!", "WHAT A NIGHT! %K|DEVICES AND EVERY|ONE IS SPECIAL!", "HELLO! THE BOARD|BOOTED FIRST TRY!|WHAT A WORLD!" },
        { "NOBODY HERE! MORE|ROOM FOR US! YAY!", "QUIET NIGHT! THE|ROUTER'S RESTING!|LET IT REST!", "SO PEACEFUL! I'M|SMILING AT THE FAN!" },
        { { "A CAMERA! IT LOVES|YOU! IT SAVES|EVERYTHING! FOREVER!", "SMILE! IT'S|RECORDING! ISN'T|THAT... SOMETHING!" },
          { "A LITTLE TAG! IT|WANTS TO COME HOME|WITH YOU! UH OH!", "IT'S FOLLOWING YOU!|THAT MEANS IT|CARES! IT DOESN'T!" },
          { "A DRONE! IT'S|FLYING! JUST LIKE|OUR DREAMS!", "LOOK UP AND WAVE!|IT CAN SEE YOU!|THAT'S... FINE!" },
          { "SOMEONE'S HACKING!|LEARNING IS FUN!|STAY ON YOUR SIDE!", "A GADGET! I LOVE|GADGETS! THIS ONE|SCARES ME!" },
          { "IT'S LISTENING! SAY|SOMETHING KIND!|NOTHING ELSE!", "A LISTENER! HELLO!|PLEASE DON'T|KEEP THAT!" },
          { "%N! WHAT A FUN|NAME! IS IT A NAME?|IT'S A NAME!", "A NEW DEVICE! NEW|FRIEND! NEW|QUESTIONS!" } },
        { "LET'S GO TO|%s! YAY!", "AND NOW|%s! I'M SO|EXCITED!", "UP NEXT:|%s!|STAY HAPPY!" },
        { "HOLD BOOT,|PRESS RESET,|BELIEVE IN YOURSELF!", "GOOD NIGHT! YOU'RE|ALL DOING GREAT!" },
    },
    {   // BIG JAWS
        { "WHAT A NIGHT! %K|ON THE FIELD! THE|ROUTER IS UP BIG!", "WE'RE LIVE! THE|CROWD IS %K|DEVICES STRONG!", "CHANNEL %C LEADS|THE LEAGUE AGAIN!|UNSTOPPABLE!", "GAME NIGHT! THE|BOARD'S WARMED UP!|LET'S GO!" },
        { "RAIN DELAY! NOBODY|ON THE FIELD!", "EMPTY STADIUM! I'M|TALKING TO|THE TURF!", "NO PLAYERS TONIGHT!|I'LL DO THE STATS|ANYWAY!" },
        { { "THE CAMERA'S GOT|THE WHOLE FIELD!|EVERY ANGLE!", "INSTANT REPLAY!|FOREVER REPLAY!|IT KEEPS IT ALL!" },
          { "THE TAG COMES IN AT|MINUS %D! IT'S|CLOSING! IT'S IN!", "TRACKER ON THE|BREAK! NOBODY|CAN SHAKE IT!" },
          { "IT'S IN THE AIR!|HANG TIME! WHAT|HANG TIME!", "A DRONE OVER THE|STADIUM! FLAG ON|THE PLAY!" },
          { "A GADGET OFF THE|BENCH! WHAT A|SUBSTITUTION!", "SOMEBODY'S RUNNING|TRICK PLAYS ON|THE WIFI!" },
          { "THE MIC'S ON THE|FIELD! KEEP IT|CLEAN, PEOPLE!", "IT HEARS THE CROWD!|THE CROWD IS A FAN!" },
          { "%N TAKES THE|FIELD! WHAT A|NAME! WHAT A PLAYER!", "A ROOKIE! FIRST|GAME! LOOK AT|THAT SIGNAL!" } },
        { "OVER TO|%s! WHAT A|HANDOFF!", "%s,|IT'S YOURS!|RUN WITH IT!", "TO THE BOOTH:|%s!" },
        { "THAT'S THE GAME.|THE ROUTER WINS.|IT ALWAYS WINS.", "WHAT A NIGHT!|GOOD NIGHT, FANS!" },
    },
    {   // COMMANDER ORBIT
        { "STATION HERE. %K|CONTACTS ON THE|SCOPE. ALL NOMINAL.", "TELEMETRY'S IN.|%K OBJECTS. MOSTLY|ROUTERS. MOSTLY.", "ORBIT CHECK. BOARD|GREEN. CABLE GREEN.|ME: YELLOW.", "GOOD EVENING FROM|THE STATION. THE FAN|IS LOUD UP HERE." },
        { "QUIET SCOPE. JUST|ME AND THE HUM.", "NO CONTACTS. FILING|THAT AS GOOD NEWS.", "SILENT ORBIT. I'LL|RECALIBRATE THE|TOUCHSCREEN AGAIN." },
        { { "A LENS ON THE|GROUND. IT'S LOOKING|UP AT ME.", "CAMERA CONTACT.|LOGGING. IT'S ALSO|LOGGING." },
          { "SMALL BEACON. LOW|POWER. HIGH|PERSISTENCE.", "TRACKER IN THE|PAYLOAD. CHECK THE|PAYLOAD. YOUR BAG." },
          { "UNKNOWN AIRCRAFT.|SAME ALTITUDE|AS ME. HELP.", "A DRONE. PLEASE|STAY IN YOUR LANE." },
          { "SOMEONE'S PINGING|THE STATION. PING|BACK. NICELY.", "A TOOLKIT ON THE|GROUND. A BUSY ONE." },
          { "AUDIO PICKUP|DETECTED. STATION|GOING QUIET.", "IT HEARS US. WE|HEAR IT. STALEMATE." },
          { "CONTACT: %N.|CLASS: UNKNOWN.|MOOD: UNKNOWN.", "NEW OBJECT ON THE|SCOPE. CATALOGUING." } },
        { "STATION HANDING|OVER TO|%s.", "DOWNLINK TO|%s. OVER.", "%s,|YOU HAVE|THE CONN." },
        { "STATION OUT.|SOMEONE CHECK THE|BATTERY. IT'S MINE.", "ORBIT CLOSING.|GOOD NIGHT, GROUND." },
    },
    {   // LEFTY
        { "TONIGHT: A LISTING|SAID ESP32. IT DID|NOT SAY WHICH ONE.", "%K DEVICES. I'VE|SEEN SCAMS WITH|FEWER MOVING PARTS.", "CONSUMER WATCH: A|CABLE THAT ONLY|CHARGES. WE DIG IN.", "GOOD EVENING. I'M|ON WORK RELEASE.|THE WORK IS THIS." },
        { "NO SCAMS TONIGHT.|SUSPICIOUS. VERY|SUSPICIOUS.", "QUIET. THAT'S WHEN|THEY SHIP YOU THE|WRONG SCREEN.", "NOTHING TO REPORT.|I'LL REPORT IT|ANYWAY." },
        { { "THAT CAMERA CAME|WITH AN APP. THE APP|HAS OPINIONS.", "IT RECORDS TO THE|CLOUD. WHOSE CLOUD.|READ THE BOX." },
          { "A TAG IN A BAG.|OLDEST TRICK. I'D|KNOW. DON'T ASK.", "TRACKERS: CHEAP|TO BUY. HARD|TO FIND." },
          { "A DRONE. SOLD AS|A TOY. THE TOY HAS|A CAMERA.", "CHECK THE FINE|PRINT. IT FLIES." },
          { "A GADGET. I'M NOT|SAYING I HAD ONE.|I'M SAYING I KNOW.", "LEGAL TO OWN.|LEGAL TO USE.|SOMETIMES." },
          { "IT HAS A MIC. THE|BOX SAYS SO. IN|SMALL GREY LETTERS.", "IT LISTENS FOR THE|WAKE WORD. AND THE|REST." },
          { "%N. NEVER HEARD|OF THE BRAND.|NEITHER HAS THE BRAND.", "A DEVICE WITH NO|NAME. LIKE MY|LAST BUSINESS." } },
        { "NEXT:|%s.|KEEP YOUR RECEIPTS.", "OVER TO|%s.|BUYER BEWARE.", "%s.|NO REFUNDS." },
        { "BUYER BEWARE.|SELLER, ALSO BEWARE.|I'M WATCHING.", "GOOD NIGHT.|LABEL YOUR CABLES." },
    },
    {   // NIGHTDESK
        { "GOOD EVENING. THE|SYSTEM HAS %K EYES.|WE HAVE TWO.", "%K NODES ONLINE.|THAT'S NOT A ROOM.|THAT'S A NETWORK.", "WE'RE IN. WE WERE|ALWAYS IN.", "CHANNEL %C IS HOT.|THE NIGHT IS YOUNG.|THE BOARD IS NOT." },
        { "THE SYSTEM SLEEPS.|WE DON'T.", "NO TRAFFIC. THAT'S|WHEN IT LISTENS.", "QUIET WIRE.|SUNGLASSES STAY ON." },
        { { "IT SEES YOU. YOU|SEE IT. NOW IT'S|FAIR.", "A CAMERA. EYES|WITHOUT A FACE." },
          { "A BEACON IN YOUR|BAG. IT KNOWS|YOUR COMMUTE.", "SMALL. QUIET.|PATIENT. LIKE US." },
          { "EYES IN THE SKY.|WE HAVE EYES ON|THE EYES.", "A DRONE. THE|SYSTEM CAN FLY NOW." },
          { "ANOTHER HACKER.|NOD. DON'T WAVE.", "SOMEONE'S IN THE|WIRE. COLLEAGUE." },
          { "IT LISTENS.|TYPE LOUDER.", "EARS ON THE|NETWORK. MIND|THE KEYSTROKES." },
          { "%N. NEW HANDLE.|WE'LL BE WATCHING.", "UNKNOWN NODE.|OUR FAVOURITE KIND." } },
        { "JACKING INTO|%s.", "ROUTING YOU TO|%s.", "%s.|STAY IN THE WIRE." },
        { "HACK THE PLANET.|GENTLY. IT'S THE|ONLY ONE WE'VE GOT.", "LOG OFF. NOT YET.|GOOD NIGHT." },
    },
    {   // MEATY, THE INTERN
        { "GOOD EVENING, I'M|THE CAMERA. WAIT.|NO.", "TONIGHT: %K... THE|CARD SAYS %K. I|CAN'T READ THE REST.", "HI. EVERYONE'S BUSY.|IT'S ME. I'M THE|NEWS NOW.", "GOOD... NIGHT? NO.|EVENING. GOOD|EVENING." },
        { "NOTHING HAPPENED.|I THINK. CAN SOMEONE|CHECK?", "QUIET. THAT'S ON|THE CARD. WAS|THAT IT?", "NO NEWS. I'LL READ|THE CARD AGAIN." },
        { { "THAT'S A CAMERA.|I'M ON IT. HI MOM.", "A CAMERA. IT SEES|ME. I'M NERVOUS NOW." },
          { "THERE'S A TAG IN|YOUR BAG. OR A BAG|IN YOUR TAG.", "A TRACKER. I'D|CHECK. I'M NOT|ALLOWED TO CHECK." },
          { "A DRONE. IT'S|ROUND. NO. I'M|ROUND.", "SOMETHING'S FLYING.|NOT ME. I ROLL." },
          { "A HACKER THING.|THE CARD SAYS|'DON'T TOUCH IT.'", "A GADGET. I|PRESSED A BUTTON.|SORRY." },
          { "IT'S LISTENING. I|SHOULD WHISPER.|I'M WHISPERING.", "A MICROPHONE. OH|NO. EVERYTHING I|SAID. OH NO." },
          { "%N. I'M SAYING|IT RIGHT.|PROBABLY.", "A DEVICE. THE CARD|JUST SAYS 'DEVICE.'" } },
        { "NOW... %s?|IS THAT NEXT?|IT'S NEXT.", "OVER TO|%s.|SOMEBODY NOD.", "UM.|%s." },
        { "THAT'S THE NEWS.|I THINK. IS IT?|SOMEBODY NOD.", "GOOD NIGHT. I DID|IT. I DID IT." },
    },
};
// The deck ids: 40 + 10 per anchor + the part (see deckPick).
inline uint8_t vid(uint8_t st, uint8_t part) { return (uint8_t)(40 + st * 10 + part); }
uint8_t turnOf(DetectionType ty) { return isCamera(ty) ? 0 : isTracker(ty) ? 1 : ty == DetectionType::DRONE ? 2 : isHacker(ty) ? 3 : isListen(ty) ? 4 : 5; }
inline uint8_t countOf(const char* const* a, uint8_t cap) { uint8_t n = 0; while (n < cap && a[n]) n++; return n; }
const char* voiceOpen(uint8_t st, uint8_t slot) {
    const Voice& v = VOICES[st];
    if (s_guestN) return v.open[deckPick(countOf(v.open, 4), vid(st, 0), slot)];
    return v.quiet[deckPick(countOf(v.quiet, 3), vid(st, 1), slot)];
}
const char* voiceTurn(uint8_t st, DetectionType ty, uint8_t slot) {
    const uint8_t k = turnOf(ty);
    return VOICES[st].turn[k][deckPick(countOf(VOICES[st].turn[k], 2), vid(st, (uint8_t)(2 + k)), slot)];
}
const char* voiceOff(uint8_t st) { return VOICES[st].off[deckPick(countOf(VOICES[st].off, 2), vid(st, 9), 0)]; }

// ---- the facts: one line on what's true about this catch -------------------------------
const char* const F_NEW[]    = { "FIRST TIME WE'VE|SEEN IT. HELLO,|STRANGER.", "BRAND NEW TONIGHT.|NOBODY KNOWS IT|YET. NOT EVEN IT.", "NEVER SEEN BEFORE.|WE'RE ITS FIRST|NEWS SHOW." };
const char* const F_LONG[]   = { "IT'S BEEN HERE|%M. LONGER|THAN THIS SHOW.", "%M AND|COUNTING. IT HAS|A CHAIR NOW.", "STILL HERE AFTER|%M.|RENT IS DUE." };
const char* const F_CLOSE[]  = { "STRONG SIGNAL.|MINUS %D. IT'S|RIGHT HERE.", "IT'S CLOSE. ARM'S|LENGTH CLOSE.|LOOK AROUND.", "MINUS %D. NEAR|ENOUGH TO SHAKE|HANDS." };
const char* const F_FAR[]    = { "FAINT. MINUS %D.|NEXT DOOR. OR|IT'S SHY.", "WEAK SIGNAL. IT'S|FAR. GOOD. KEEP|IT THAT WAY." };
const char* const F_FOLLOW[] = { "IT'S BEEN WITH US|IN %P.|THAT'S A PATTERN.", "SAME ONE, %P.|IT LIKES US. OR|IT'S A TAG." };
const char* factFor(const Guest& g) {
    const uint32_t here = g.lastSeen - g.firstSeen;
    if (g.stops >= 1)        return F_FOLLOW[deckPick(2, 150, 0)];
    if (here >= 1200000u)    return F_LONG[deckPick(3, 151, 0)];
    if (g.rssi > -55)        return F_CLOSE[deckPick(3, 152, 0)];
    if (g.rssi < -82)        return F_FAR[deckPick(2, 153, 0)];
    return F_NEW[deckPick(3, 154, 0)];
}

// ---- the handoff ------------------------------------------------------------------------
// What comes next, the way an anchor would say it.
const char* nextPhrase(Seg k) {
    switch (k) {
        case Seg::GUEST:    return "OUR NEXT STORY";
        case Seg::BREAKING: return "BREAKING NEWS";
        case Seg::ROUNDUP:  return "THE ROUNDUP";
        case Seg::FIELD:    return "OUR MAN IN THE FIELD";
        case Seg::WEATHER:  return "THE WEATHER";
        case Seg::NUMBERS:  return "THE NUMBERS";
        case Seg::CATCHNUM: return "BY THE NUMBERS";
        case Seg::KNOW:     return "KNOW YOUR SIGNALS";
        case Seg::BUMPER: case Seg::AD: case Seg::TELETHON: return "A WORD FROM OUR SPONSORS";
        case Seg::MAIL:     return "THE MAILBAG";
        case Seg::MUSIC:    return "THE BAND";
        case Seg::CAST:     return "THE REGULARS";
        case Seg::SQUAD:    return "THE SQUAD";
        case Seg::WEEK:     return "THE WEEK";
        case Seg::BLOOPER:  return "THE BLOOPER REEL";
        case Seg::BACKROW: case Seg::TRAILER: case Seg::SHORT: case Seg::CLIFFIE: case Seg::CREATURE: return "MOVIE NIGHT";
        case Seg::TRAFFIC:  return "COMMANDER ORBIT WITH TRAFFIC";
        case Seg::MARKETS:  return "LEFTY WITH THE MARKETS";
        case Seg::MEMORIAM: return "A QUIET MOMENT";
        case Seg::CORRECT:  return "A CORRECTION";
        case Seg::COLDCASE: return "A COLD CASE";
        case Seg::HILITES:  return "BIG JAWS WITH THE HIGHLIGHTS";
        case Seg::PANEL:    return "THE PANEL";
        case Seg::INVEST:   return "HTP INVESTIGATES";
        case Seg::LETTERS:  return "SUNNY WITH YOUR LETTERS";
        case Seg::WIRE:     return "THE WIRE";
        case Seg::CHOPPER:  return "SQUACHY IN THE CHOPPER";
        case Seg::APART:    return "TAKE IT APART";
        case Seg::FIGHT:    return "THE MAIN EVENT";
        default:            return nullptr;
    }
}
// The handoff line for this segment's anchor, or the sign-off when the news
// is over. False when nothing follows that an anchor would toss to.
bool tossLine(uint8_t st, char* out, size_t cap) {
    if (s_idx + 1 >= s_runN) return false;
    const Seg nx = s_run[s_idx + 1].kind;
    if (nx == Seg::SIGNOFF) { snprintf(out, cap, "%s", voiceOff(st)); return true; }
    const char* ph = nextPhrase(nx); if (!ph) return false;
    const Voice& v = VOICES[st];
    const char* tm = v.toss[deckPick(countOf(v.toss, 3), vid(st, 8), s_idx)];
    snprintf(out, cap, tm, ph);
    return true;
}
// The anchor's caption, under their own name and colour.
void staffSay(TFT_eSPI& t, uint8_t st, const char* s, const Guest* g = nullptr) {
    char buf[110]; fillLine(s, g, buf, sizeof buf);
    captionWide(t, STAFF[st].name, STAFF[st].c, buf);
}
// The narrator: a calm black band along the top, saying what really happened.
void narrator(TFT_eSPI& t, const char* s) {
    const int bh = SY(24);
    bar(t, 0, 0, W, bh, C_BLACK);
    plainC(t, F_NEWS, W / 2, (bh - sfCap(sfPx(F_NEWS, TS > 1 ? 16 : 12))) / 2, s, W - SX(12), TS > 1 ? 16 : 12, C_WHITE);
    cleanZone(0, 0, W, bh);
}
void narratorSays(TFT_eSPI& t, const char* s) { char b[64]; fillLine(s, nullptr, b, sizeof b); narrator(t, b); }
const Truth* truthTonight() {
    if (s_anchor != ST_SQUACHY || s_hijackDesk || s_rare != RA_NONE || (s_loop & 1)) return nullptr;
    return &TRUTHS[hash32(s_loop * 59u + 11) % TRUTHS_N];
}
const char* const NARRATION[] = { "HE HAD ONE LINE.", "HE WAS SUPPOSED TO SAY 'GOOD EVENING'.", "THE CARD WAS UPSIDE DOWN.", "NOBODY NODDED.", "THE REAL ANCHOR WAS IN TRAFFIC." };

// ---- who's on tonight -----------------------------------------------------------------------
// The shifts: the Elder in the morning, Squachy in the evening, Nightdesk
// late, Overnight Dale after midnight, the Captain at weekends. One night in
// four someone else fills in. Holidays and the rare nights stay Squachy's.
void pickAnchor() {
    if (s_forceAnchor >= 0 && s_forceAnchor < ST_N) { s_anchor = (uint8_t)s_forceAnchor; return; }
    s_anchor = ST_SQUACHY;
    if (s_hol != HO_NONE || s_rare != RA_NONE) return;
    if (s_slot == SL_MORNING) { s_anchor = ST_ELDER; return; }
    if (s_slot == SL_LATE) { s_anchor = Clock::trusted() && Clock::hour() < 3 ? ST_DALE : ST_NIGHT; return; }
    if (s_slot == SL_FRIDAY) return;
    if (Clock::trusted() && (Clock::weekday() == 0 || Clock::weekday() == 6) && s_loop % 2 == 0) { s_anchor = ST_CAPTAIN; return; }
    static const uint8_t FILL[] = { ST_TINFOIL, ST_SUNNY, ST_JAWS, ST_ORBIT, ST_LEFTY, ST_MEATY };
    if (hash32(s_loop * 61u + 5u) % 4 == 0) s_anchor = FILL[hash32(s_loop * 7u + 1u) % sizeof FILL];
}

// ---- the corner box: a segment's host, talking over the graphics ----------------------------
// Head and shoulders, big enough to read as a person on a 2.8in screen.
// Segments lay out around it with boxL() (its left edge, frame and all) and
// boxBot() (its bottom).
inline int boxW() { return SX(96) + 10 * TS; }
inline int boxH() { return SY(70) + 8 * TS; }
inline int boxL() { return W - 4 - boxW() - 2; }
inline int boxBot() { return 4 + boxH() + 2; }
void staffBox(TFT_eSPI& t, uint8_t st, uint32_t now, bool talking) {
    const int cw = boxW(), ch = boxH(), cx0 = W - 4 - cw, cy0 = 4;
    bar(t, cx0 - 2, cy0 - 2, cw + 4, ch + 4, STAFF[st].c);
    if (clipOn(t, cx0, cy0, cw, ch)) {
        ribsIn(t, cx0, cx0 + cw, cy0, cy0 + ch, deskPal(), now);
        const bool tonight = st == s_anchor;   // tonight's anchor wears tonight's look (a holiday, the band)
        if (st == ST_MEATY && !(tonight && (s_hijackDesk || s_rare != RA_NONE))) Pet::drawCameo(t, 6, cx0 + cw / 2, cy0 + ch - 2, (int)(2 * K + 0.5f), now, talking, false);
        else squachy(t, tonight ? castHost() : staffLook(st), cx0 + cw / 2, cy0 + ch + (int)(44 * K), now, 1.55f, talking, VP::NONE);
        clipOff(t);
    } else bar(t, cx0, cy0, cw, ch, C_INK);
}
// A segment's header: its name big, a line under it.
int segHead(TFT_eSPI& t, const char* name, uint16_t c) {
    const BS z = TS > 1 ? BS::LG : BS::MD;
    const int hw = boxL() - SX(12) - SX(8);
    const BS fz = bnFit(name, hw, z);
    bng(t, SX(12), SY(6), name, c, fz);
    const int ty = SY(6) + bnH(fz) + 4;
    bar(t, SX(12), ty, hw, 2, c);
    return ty + 6;
}
// The talk timeline the new segments share: a line every 3.4 s from 0.4 s,
// the last slot the handoff. -1 between lines.
int talkSlot(uint32_t segT) { if (segT < 400) return -1; const uint32_t e = segT - 400; return e % LINE_MS > LINE_UP ? -1 : (int)(e / LINE_MS); }
constexpr uint16_t STAFF_MS = 14000;
inline int capRoom() { return tiny() ? 8 : SY(80); }   // a three-line caption and its tab, over the strip; on the smallest panel it covers the board while it talks
// Every segment turns on its third line: something happens in the picture, and
// the anchor has to deal with it. TURN is when.
constexpr uint32_t TURN = 400 + 2 * 3400;

// A pet in the show, by its Squachy::PetId.
enum : uint8_t { CAM_CLIPPY = 3, CAM_TOASTER = 4, CAM_MEATY = 6 };
// ---- SIGNAL TRAFFIC (Commander Orbit) -------------------------------------------------------
void segTraffic(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_DARK, now);
    const int top = segHead(t, "SIGNAL TRAFFIC", C_CYAN);
    // Five lanes: the three 2.4 GHz channel groups, 5 GHz and Bluetooth.
    uint8_t lane[5] = { 0, 0, 0, 0, 0 };
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        if (d->channel == 0) lane[4]++; else if (d->channel <= 3) lane[0]++; else if (d->channel <= 8) lane[1]++; else if (d->channel <= 14) lane[2]++; else lane[3]++;
    }
    static const char* const LN[5] = { "CH 1", "CH 6", "CH 11", "5 GHZ", "BLE" };
    const int bot = H - STRIP_H - capRoom() + SY(4), lh = (bot - top) / 5;
    const int rx = SX(74);
    for (int i = 0; i < 5; i++) {
        const int y = top + i * lh, n = lane[i];
        const int rw = (y < boxBot() ? boxL() - SX(6) - 6 * TS - 8 : W - SX(40)) - rx;   // short of the box
        const uint16_t jam = n >= 7 ? C_RED : n >= 3 ? C_YEL : C_GRN;
        lbl(t, SX(10), y + lh / 2, LN[i], C_WHITE, rx - SX(16), TS > 1 ? 14 : 11);
        bar(t, rx, y + 1, rw, lh - 2, rgb(52, 52, 66)); bar(t, rx, y + 1, rw, 1, rgb(90, 90, 110));
        for (int x = rx + (int)((now / 40) % 16); x < rx + rw - 6; x += 16) bar(t, x, y + lh / 2 - 1, 7, 2, rgb(150, 150, 150));
        // the cars: slower the more of them there are
        const int cars = n > 12 ? 12 : n, sp = 26 + 300 / (1 + n);
        for (int c = 0; c < cars; c++) {
            const int off = (int)((now / 1000.0f) * sp + c * (rw / cars) + unit(i * 31 + c) * 18) % (rw - SX(10));
            bar(t, rx + off, y + 3 + (c & 1) * ((lh - 6) / 2), SX(12), (lh - 6) / 2 - 1, jam);
        }
        char k[6]; snprintf(k, sizeof k, "%d", n); txt(t, rx + rw + 6, y + lh / 2 - 4 * TS, k, jam, TS);
    }
    // the words
    uint8_t hi = 0, lo = 0; for (uint8_t i = 1; i < 5; i++) { if (lane[i] > lane[hi]) hi = i; if (lane[i] < lane[lo]) lo = i; }
    const int s = talkSlot(segT); char line[110] = "";
    static const char* const BUSY[] = { "%s IS BACKED UP. %d CARS. TAKE ANOTHER CHANNEL IF YOU CAN.", "HEAVY TRAFFIC ON %s. %d OF THEM. NOBODY'S MOVING.", "A JAM ON %s. %d DEVICES. IT'S ALWAYS THE MICROWAVE." };
    static const char* const OPEN[] = { "%s IS WIDE OPEN. NOBODY'S OUT THERE. LUCKY YOU.", "CLEAR SKIES ON %s. I CAN SEE MY HOUSE.", "%s: EMPTY. PULL OVER AND CRY THERE. I DO." };
    // the turn: somebody is going the wrong way, across every lane
    struct Wrong { uint8_t pet; const char* s; };
    static const Wrong WRONG[] = { { CAM_TOASTER, "WE HAVE A TOASTER GOING THE WRONG WAY. HE LOOKS HAPPY." }, { CAM_MEATY, "THERE'S A MEATBALL IN THE CARPOOL LANE. HE'S ALONE. HE'S WAVING." },
                                   { CAM_CLIPPY, "A PAPERCLIP IS ASKING EVERYONE IF THEY'RE TRYING TO DRIVE." } };
    const Wrong& wr = WRONG[deckPick(3, 162, 2)];
    if (segT >= TURN) {
        const int k2 = (int)(3 * K + 0.5f), span = W + SX(120), wx = W + SX(50) - (int)((segT - TURN) * (uint32_t)span / 5600u);
        const int wy = bot - (int)(fabsf(sinf(now / 130.0f)) * SY(5));
        for (int i = 0; i < 4; i++) bar(t, wx + SX(28) + i * SX(9), wy - SY(12) - i * SY(9), SX(16) - i * 2, 2, C_WHITE);
        coverText(wx - SX(26), wy - SY(44), SX(54), SY(46)); Pet::drawCameo(t, wr.pet, wx, wy, k2, now, true, false);
        if ((now / 250) & 1) { const int sw = SX(100), sy = top + SY(3); bar(t, SX(76), sy, sw, SY(22), C_RED); t.drawRect(SX(76), sy, sw, SY(22), C_WHITE); plainC(t, F_SHOUT, SX(76) + sw / 2, sy + SY(5), "WRONG WAY", sw - 8, 13, C_WHITE); }
    }
    if (s == 0) snprintf(line, sizeof line, BUSY[deckPick(3, 160, 0)], LN[hi], lane[hi]);
    else if (s == 1) snprintf(line, sizeof line, OPEN[deckPick(3, 161, 1)], LN[lo]);
    else if (s == 2) snprintf(line, sizeof line, "%s", wr.s);
    else if (s == 3 && !tossLine(ST_ORBIT, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_ORBIT, now, s >= 0 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, ST_ORBIT, line);
    strip(t, eng, now);
}

// ---- THE MARKETS (Lefty) ------------------------------------------------------------------
void segMarkets(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_GOLD, now);
    const int top = segHead(t, "THE MARKETS", C_YEL);
    // Each kind is a stock: in the room now (seen in 10 min) against 20-30 min ago.
    static const char* const NM[4] = { "TRACKERS", "CAMERAS", "DRONES", "GADGETS" };
    static const char* const TK[4] = { "TAG", "CAM", "DRN", "GDG" };
    int nowN[4] = { 0, 0, 0, 0 }, was[4] = { 0, 0, 0, 0 };
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        const int k = isTracker(d->type) ? 0 : isCamera(d->type) ? 1 : d->type == DetectionType::DRONE ? 2 : 3;
        if (now - d->lastSeen < 600000u) nowN[k]++;
        if (now > 1200000u && d->firstSeen <= now - 1200000u && d->lastSeen >= (now > 1800000u ? now - 1800000u : 0)) was[k]++;
    }
    // the tape along the top of the board
    char tape[96]; int o = 0;
    for (int k = 0; k < 4; k++) o += snprintf(tape + o, sizeof tape - o, "%s %d %s%d   ", TK[k], nowN[k], nowN[k] >= was[k] ? "+" : "-", abs(nowN[k] - was[k]));
    const int ty = top, th = 8 * TS + 6, tr = boxL() - 2;
    bar(t, 0, ty, tr, th, C_INK);
    const int tw0 = tw(t, tape, TS), sx = -(int)((now / 30) % (tw0 + tr));
    txtClip(t, tr + sx, ty + 3, tape, C_YEL, TS, 0, tr, false);
    // the board
    const int bt = ty + th + 4, bot = H - STRIP_H - 4 - capRoom() - 4, rh = (bot - bt) / 4;
    int best = 0, worst = 0;
    for (int k = 0; k < 4; k++) {
        const int y = bt + k * rh, d = nowN[k] - was[k];
        if (d > nowN[best] - was[best]) best = k;
        if (d < nowN[worst] - was[worst]) worst = k;
        const float in = out3(prog(segT, 200 + k * 250, 600 + k * 250)); if (in <= 0) continue;
        bar(t, SX(10), y + 1, (int)((W * 56 / 100) * in), rh - 3, rgb(14, 12, 6));
        lbl(t, SX(16), y + rh / 2, NM[k], C_WHITE, SX(80), TS > 1 ? 14 : 11);
        char v[6]; snprintf(v, sizeof v, "%d", nowN[k]); txt(t, SX(104), y + rh / 2 - 4 * TS, v, C_WHITE, TS);
        const int ax = SX(140), ay = y + rh / 2; const uint16_t ac = d > 0 ? C_GRN : d < 0 ? C_RED : C_MUTE;
        if (d > 0) t.fillTriangle(ax, ay + SY(5), ax + SX(10), ay + SY(5), ax + SX(5), ay - SY(5), ac);
        else if (d < 0) t.fillTriangle(ax, ay - SY(5), ax + SX(10), ay - SY(5), ax + SX(5), ay + SY(5), ac);
        else bar(t, ax, ay - 1, SX(10), 3, ac);
        char dv[8]; snprintf(dv, sizeof dv, "%+d", d); txt(t, ax + SX(14), ay - 4 * TS, dv, ac, TS);
    }
    // the HTP INDEX: everything in the room, over the last hour
    const int gx = W * 60 / 100, gw = W - gx - SX(10), gy0 = bt + SY(4) > boxBot() + SY(2) ? bt + SY(4) : boxBot() + SY(2), gh = bot - gy0 - SY(12);
    // the turn: it comes off its nail
    int fell = 0;
    if (segT >= TURN) {
        const float f = (segT - TURN) / 1000.0f; fell = segT < TURN + 260 ? (int)(sinf(now / 25.0f) * 2) : (int)((f - 0.26f) * (f - 0.26f) * SY(620)); if (fell > H) fell = H;
        bar(t, gx + 2, gy0 + 2, gw - 4, gh - 4, rgb(120, 92, 20)); t.fillCircle(gx + gw / 2, gy0 + SY(5), 1 + TS, C_INK);   // where it hung, and the nail
    }
    const int gy = gy0 + fell;
    bar(t, gx, gy, gw, gh, rgb(10, 9, 20)); t.drawRect(gx, gy, gw, gh, C_LINE);
    int hist[12], mn = 255, mx = 0;
    for (int b = 0; b < 12; b++) {
        const uint32_t end = now - (uint32_t)(11 - b) * 300000u, start = end > 300000u ? end - 300000u : 0;
        int c = 0; for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && d->firstSeen <= end && d->lastSeen >= start) c++; }
        hist[b] = c; if (c < mn) mn = c; if (c > mx) mx = c;
    }
    const bool trend = now > 900000u;
    if (!trend) { for (int b = 0; b < 12; b++) hist[b] = s_facts.k; mn = s_facts.k - 1; mx = s_facts.k + 1; }
    if (mx == mn) mx = mn + 1;
    const float k = prog(segT, 600, 2600);
    for (int b = 0; b < 11 && (b + 1) / 11.0f <= k; b++) {
        const int x0 = gx + 3 + b * (gw - 6) / 11, x1 = gx + 3 + (b + 1) * (gw - 6) / 11;
        const int y0 = gy + gh - 3 - (hist[b] - mn) * (gh - 6) / (mx - mn), y1 = gy + gh - 3 - (hist[b + 1] - mn) * (gh - 6) / (mx - mn);
        const uint16_t c = hist[11] >= hist[0] ? C_GRN : C_RED;
        t.drawLine(x0, y0, x1, y1, c); t.drawLine(x0, y0 + 1, x1, y1 + 1, c);
    }
    if (!fell) lblC(t, gx + gw / 2, gy + gh + SY(7), "HTP INDEX", C_YEL, gw, 10);
    if (fell >= H && ((now / 400) & 1)) lblC(t, gx + gw / 2, gy0 + gh / 2, "CRASH", C_RED, gw, 20);
    // the words
    const int s = talkSlot(segT); char line[110] = "";
    static const char* const UP[] = { "%s UP %d. NOBODY KNOWS WHY. I KNOW WHY.", "A RALLY IN %s. UP %d. I'M NOT ALLOWED TO BUY.", "%s UP %d. SOMEONE OPENED A DRAWER OF THEM." };
    static const char* const DOWN[] = { "A SELL-OFF IN %s. %d LEFT THE BUILDING.", "%s DOWN %d. THEY WENT HOME. OR SOMEWHERE.", "%s OFF %d. TOUGH NIGHT FOR %s." };
    static const char* const FLAT[] = { "EVERYTHING FLAT. LIKE MY CASE LID.", "NO MOVEMENT. THE MARKET IS LABELLING ITS CABLES.", "FLAT ACROSS THE BOARD. SUSPICIOUS." };
    const int bd = nowN[best] - was[best], wd = was[worst] - nowN[worst];
    if (s == 0) { if (bd > 0) snprintf(line, sizeof line, UP[deckPick(3, 163, 0)], NM[best], bd); else snprintf(line, sizeof line, "%s", FLAT[deckPick(3, 165, 0)]); }
    else if (s == 1) { if (wd > 0) snprintf(line, sizeof line, DOWN[deckPick(3, 164, 1)], NM[worst], wd, NM[worst]); else snprintf(line, sizeof line, "NO SELL-OFFS. %d DEVICES HOLDING. DIAMOND ANTENNAS.", s_facts.k); }
    else if (s == 2) { static const char* const FELL[] = { "THE MARKET JUST FELL. OFF THE WALL. THE ACTUAL WALL.", "THAT'S A CRASH. THAT WAS OUR ONLY CHART. IT WAS A RENTAL.", "NOBODY PANIC. IT WAS TAPED UP. I DID THE TAPE." };
                       snprintf(line, sizeof line, "%s", FELL[deckPick(3, 182, 2)]); }
    else if (s == 3 && !tossLine(ST_LEFTY, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_LEFTY, now, s >= 0 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, ST_LEFTY, line);
    strip(t, eng, now);
}

// ---- IN MEMORIAM (the Elder) ---------------------------------------------------------------
// The devices that left tonight: last heard between five minutes and an hour ago.
uint8_t departed(const DetectionEngine& eng, uint32_t now, const Detection** out, uint8_t cap) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d) continue;
        const uint32_t gone = now - d->lastSeen;
        if (gone < 300000u || gone > 3600000u || d->lastSeen - d->firstSeen < 120000u) continue;
        // keep the most recent `cap`, newest first
        if (n == cap && out[cap - 1]->lastSeen >= d->lastSeen) continue;
        uint8_t j = n < cap ? n++ : (uint8_t)(cap - 1);
        while (j > 0 && out[j - 1]->lastSeen < d->lastSeen) { out[j] = out[j - 1]; j--; }
        out[j] = d;
    }
    return n;
}
// How long it was with us: one line, or two at the star.
void memSpan(TFT_eSPI& t, int cx, int cy, const char* s, uint16_t c, int maxW) {
    char b[48]; snprintf(b, sizeof b, "%s", s); char* m = strstr(b, " * ");
    if (!m || sfW(s, lblCode(s, maxW, 11)) <= maxW) { lblC(t, cx, cy, s, c, maxW, 11); return; }
    if (tiny()) { plainC(t, F_NEWS, cx, cy - 4, s, maxW, 9, c); return; }
    *m = 0; lblC(t, cx, cy, b, c, maxW, 11); lblC(t, cx, cy + sfLine(lblCode(b, maxW, 11)) + 2, m + 3, c, maxW, 11);
}
void segMemoriam(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    t.fillRect(0, 0, W, H - STRIP_H, rgb(6, 5, 10));
    plainC(t, F_SCRIPT, (SX(8) + boxL()) / 2, SY(8), "In Memoriam", boxL() - SX(16), TS > 1 ? 30 : 22, rgb(220, 210, 230));
    // the candle
    const int cx = SX(40), cb = H - STRIP_H - capRoom() - SY(14);
    bar(t, cx - SX(7), cb - SY(44), SX(14), SY(44), rgb(230, 222, 200));
    const bool out = segT >= TURN + 500;   // the turn: so does the candle
    const float fl = out ? 0 : (unit(now / 90) * 0.35f + 0.8f) * (segT > TURN ? 0.6f : 1.0f);
    if (out) for (int i = 0; i < 9; i++) { const int sy = cb - SY(50) - i * SY(7) - (int)((now / 40) % (uint32_t)SY(7)); t.fillCircle(cx + (int)(sinf(sy / 9.0f) * SX(5)), sy, 1 + i / 4, rgb(90 - i * 8, 90 - i * 8, 100 - i * 8)); }
    else {
    t.fillCircle(cx, cb - SY(52), (int)(SY(16) * fl), rgb(40, 24, 6));
    t.fillTriangle(cx - SX(4), cb - SY(46), cx + SX(4), cb - SY(46), cx + (int)((unit(now / 120) - 0.5f) * SX(3)), cb - SY(46) - (int)(SY(14) * fl), rgb(255, 190, 60));
    t.fillTriangle(cx - SX(2), cb - SY(46), cx + SX(2), cb - SY(46), cx, cb - SY(46) - (int)(SY(8) * fl), rgb(255, 250, 220));
    }
    const Detection* gone[3] = { nullptr, nullptr, nullptr };
    const uint8_t n = departed(eng, now, gone, 3);
    const int s = talkSlot(segT); char line[110] = "";
    const int which = s < 0 ? 0 : s > 2 ? 2 : s;
    const Detection* d = n ? gone[which % n] : nullptr;
    const int px = SX(76), pw = W - px - SX(14), py = SY(52), ph = H - STRIP_H - capRoom() - SY(20) - py;
    static const char* const SNUFF[] = { "WHO BLEW THAT OUT. ...I BLEW THAT OUT. I SNEEZED.", "THAT WAS THE GOOD CANDLE. IT SMELLED LIKE A ROUTER.", "THE CANDLE, EVERYBODY. IT WAS MOSTLY WAX." };
    if (out) {
        const float in = out3(prog(segT, TURN + 700, TURN + 1300)); const uint16_t bg = rgb(6, 5, 10);
        const int mcx = px + pw / 2 < boxL() - ph / 3 - SX(8) ? px + pw / 2 : boxL() - ph / 3 - SX(8), r = ph / 3;
        t.fillCircle(mcx, py + r + 2, r + 2, mix565(bg, rgb(40, 36, 56), in));
        bar(t, mcx - SX(6), py + r - SY(8), SX(12), SY(28), mix565(bg, rgb(230, 222, 200), in)); bar(t, mcx, py + r - SY(13), 1 + TS / 2, SY(5), mix565(bg, rgb(120, 110, 100), in));
        plainC(t, F_NEWS, px + pw / 2, py + 2 * r + SY(12), "THE CANDLE", pw, TS > 1 ? 18 : 14, mix565(bg, C_WHITE, in));
        memSpan(t, px + pw / 2, py + 2 * r + SY(40), "WITH US 7 SECONDS * LEFT JUST NOW", mix565(bg, C_MUTE, in), pw);
    } else if (d) {
        char title[24]; snprintf(title, sizeof title, "%s", Plain::shortName(*d));
        const uint32_t mins = (d->lastSeen - d->firstSeen) / 60000u, ago = (now - d->lastSeen) / 60000u;
        const float in = out3(prog((segT - 400) % LINE_MS, 0, 900));
        const int r = ph / 3, ccx = px + pw / 2 < boxL() - r - SX(8) ? px + pw / 2 : boxL() - r - SX(8);
        t.fillCircle(ccx, py + r + 2, r + 2, mix565(rgb(6, 5, 10), rgb(40, 36, 56), in));
        iconIn(t, d->type, ccx, py + r + 2, r - 2);
        plainC(t, F_NEWS, px + pw / 2, py + 2 * r + SY(12), title, pw, TS > 1 ? 18 : 14, mix565(rgb(6, 5, 10), C_WHITE, in));
        char span[40]; snprintf(span, sizeof span, "WITH US %lu MIN * LEFT %lu MIN AGO", (unsigned long)(mins ? mins : 1), (unsigned long)ago);
        memSpan(t, px + pw / 2, py + 2 * r + SY(40), span, mix565(rgb(6, 5, 10), C_MUTE, in), pw);
        static const char* const RIP[] = { "THE %s. WITH US %lu MINUTES. IT WENT HOME. WE HOPE.", "A %s. GONE, BUT NOT FORGOTTEN. WELL. A LITTLE FORGOTTEN.",
                                           "THE %s LEFT WITHOUT SAYING GOODBYE. MOST DO.", "A %s. %lu MINUTES WITH US. IN MY DAY THAT WAS A LIFETIME." };
        if (s >= 0 && s <= 1) snprintf(line, sizeof line, RIP[deckPick(4, 166, (uint8_t)s)], title, (unsigned long)(mins ? mins : 1));
    } else if (s >= 0) {
        static const char* const NONE[] = { "NOBODY LEFT TONIGHT. EVERYONE'S STILL HERE. THAT'S WORSE.", "NO GOODBYES TONIGHT. THE ROUTER SENDS ITS REGARDS.", "NOTHING HAS LEFT. NOTHING EVER LEAVES. I'M SURE IT'S FINE." };
        // two lines, so the script face can be big enough to read beside the candle
        const int cap = TS > 1 ? 24 : 20, lh = sfLine(sf(F_SCRIPT, cap)), mcx = (px + boxL()) / 2, mw = boxL() - px - SX(8);
        plainC(t, F_SCRIPT, mcx, py + ph / 2 - lh, "Everyone's", mw, cap, C_MUTE);
        plainC(t, F_SCRIPT, mcx, py + ph / 2, "still here", mw, cap, C_MUTE);
        snprintf(line, sizeof line, "%s", NONE[deckPick(3, 167, (uint8_t)s)]);
    }
    if (s == 2) snprintf(line, sizeof line, "%s", SNUFF[deckPick(3, 183, 2)]);
    if (s == 3 && !tossLine(ST_ELDER, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_ELDER, now, s >= 0 && ((segT / 200) & 1));
    if (line[0]) staffSay(t, ST_ELDER, line);
    strip(t, eng, now);
}

// ---- CORRECTIONS (Meaty) -----------------------------------------------------------------
const char* const CORRECTIONS[] = {
    "EARLIER WE SAID THE BOARD WAS CHARGING. IT WAS. THAT'S ALL IT WAS DOING.",
    "WE SAID THE CASE FITS. IT DOES NOT.",
    "WE SAID THE FLASH FINISHED. IT IS AT 99%%.",
    "WE CALLED THAT A CAMERA. IT WAS A TOASTER. IT IS ALSO A CAMERA.",
    "WE SAID HOLD BOOT FOR THREE SECONDS. IT WAS FOUR. IT IS ALWAYS FOUR.",
    "WE SAID CHANNEL %d WAS QUIET. IT HAS NEVER BEEN QUIET.",
    "WE SAID THE PARTS WOULD TAKE SIX WEEKS. IT WAS EIGHT.",
    "WE SAID THE TOUCHSCREEN WAS CALIBRATED. HE PRESSED THE WRONG BUTTON AGAIN.",
    "WE SAID THAT CABLE CARRIES DATA. IT DOES NOT. WE TRIED IT ON TUESDAY.",
    "WE SAID IT WASN'T THE CODE. IT WAS THE CODE. ONCE.",
    "WE SAID THE BAUD RATE WAS RIGHT. IT WAS NOT. THAT EXPLAINS THE SYMBOLS.",
    "THE INTERN SAID GOOD NIGHT AT THE START OF THE SHOW. IT WAS NOT NIGHT.",
};
// And what was wrong with each of those, in the same order.
const char* const RECORRECT[] = {
    "IT WAS NOT CHARGING, EITHER.",
    "WE HAVE BEEN TOLD THAT WAS THE LID.",
    "IT IS NOW AT 98%.",
    "THE TOASTER HAS ASKED US TO STOP.",
    "IT WAS THREE. YOU LET GO. EVERYBODY LETS GO.",
    "THAT WAS THE MICROWAVE. WE'RE SORRY, CHANNEL.",
    "THEY CAME TODAY. THEY'RE THE WRONG PARTS.",
    "IT WAS HIS ELBOW. HE DOESN'T HAVE ELBOWS.",
    "IT WAS A SHOELACE.",
    "TWICE. IT WAS THE CODE TWICE.",
    "IT WAS SPANISH.",
    "WE HAVE LOOKED OUTSIDE. HE WAS RIGHT.",
};
constexpr uint8_t CORRECTIONS_N = sizeof(CORRECTIONS) / sizeof(CORRECTIONS[0]);
void segCorrect(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_RED, now);
    const uint8_t ci = deckPick(CORRECTIONS_N, 168, 0);
    char body[110]; snprintf(body, sizeof body, CORRECTIONS[ci], s_facts.c);
    const float in = out3(prog(segT, 0, 600));
    const int cx = W / 2, cw = W - SX(36), hh = SY(26), bodyPx = TS > 1 ? 16 : 14;
    int bodyH; { char m[110]; snprintf(m, sizeof m, "%s", body); const char* q[4]; bodyH = wrapPx(m, sf(F_NEWS, bodyPx), cw - SX(24), q, 3) * sfLine(sf(F_NEWS, bodyPx)); }
    const int ch = hh + SY(8) + bodyH + SY(20), room = H - STRIP_H - capRoom() - SY(6);
    // the words start below the anchor's corner box (text under the box is hidden)
    int cy0 = (room - ch) / 2 + SY(8); if (cy0 + hh + SY(8) < boxBot() + SY(2)) cy0 = boxBot() + SY(2) - hh - SY(8);
    const int cy = cy0 + (int)((1 - in) * SY(30));
    bar(t, cx - cw / 2 - 3, cy - 3, cw + 6, ch + 6, C_INK);
    bar(t, cx - cw / 2, cy, cw, ch, rgb(236, 230, 214));
    bar(t, cx - cw / 2, cy, cw, hh, rgb(130, 10, 20));
    bigC(t, F_NEWS, cx, cy + (hh - sfCap(sfPx(F_NEWS, TS > 1 ? 22 : 16))) / 2, "CORRECTION", cw - SX(20), TS > 1 ? 22 : 16, C_WHITE, C_INK, rgb(70, 0, 10), 1);
    const int bh = textBlock(t, F_NEWS, cx, cy + hh + SY(8), body, cw - SX(24), bodyPx, C_INK, 3);
    lblC(t, cx, cy + hh + SY(8) + bh + SY(9), "WE REGRET THE ERROR.", rgb(120, 20, 30), cw - SX(20), 11);
    static_assert(sizeof(RECORRECT) == sizeof(CORRECTIONS), "a correction for every correction");
    if (segT >= TURN) {   // the turn: another card lands on that one
        const float k = out3(prog(segT, TURN, TURN + 260)); const int w2 = cw - SX(14), h2 = ch - SY(6), x2 = cx - w2 / 2 + SX(5), y2 = cy + SY(9) - (int)((1 - k) * H);
        bar(t, x2 - 3, y2 - 3, w2 + 6, h2 + 6, C_INK); bar(t, x2, y2, w2, h2, rgb(255, 250, 200)); bar(t, x2, y2, w2, hh, rgb(180, 120, 0));
        const int hw = (y2 < boxBot() ? boxL() : x2 + w2) - x2; plainC(t, F_NEWS, x2 + hw / 2, y2 + (hh - sfCap(sfPx(F_NEWS, TS > 1 ? 18 : 13))) / 2, "CORRECTION TO THE CORRECTION", hw - SX(12), TS > 1 ? 18 : 13, C_WHITE);
        lblC(t, cx + SX(5), y2 + h2 - SY(11), "WE REGRET THE REGRET.", rgb(130, 80, 0), w2 - SX(20), 11);
        textBlock(t, F_NEWS, cx + SX(5), y2 + hh + SY(10), RECORRECT[ci], w2 - SX(20), bodyPx, C_INK, 3);
    }
    const int s = talkSlot(segT); char line[110] = "";
    static const char* const SORRY[] = { "I'M SORRY. I'M SO SORRY. THE CARD SAID IT.", "THAT WAS ME. I SAID THAT. I'M THE INTERN.", "I'VE BEEN ASKED TO READ THIS. I'M READING IT." };
    if (s == 0) snprintf(line, sizeof line, "%s", SORRY[deckPick(3, 169, 0)]);
    else if (s == 1) narrator(t, NARRATION[deckPick(sizeof NARRATION / sizeof NARRATION[0], 170, 2)]);
    else if (s == 2) { static const char* const MORE[] = { "THERE'S ANOTHER CARD. WHY IS THERE ANOTHER CARD.", "WHO KEEPS HANDING ME CARDS. I DON'T HAVE HANDS.", "WE REGRET THE REGRET. I WANT MY MOM. SHE'S A LASAGNA." }; snprintf(line, sizeof line, "%s", MORE[deckPick(3, 184, 2)]); }
    else if (s == 3 && !tossLine(ST_MEATY, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_MEATY, now, s >= 0 && s != 1 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, ST_MEATY, line);
    strip(t, eng, now);
}

// ---- COLD CASE (Agent Tinfoil) --------------------------------------------------------------
void pinCard(TFT_eSPI& t, int x, int y, int w, int h, const char* a, const char* b, uint16_t c) {
    bar(t, x + 2, y + 2, w, h, rgb(40, 24, 10));
    bar(t, x, y, w, h, rgb(240, 234, 214));
    t.fillCircle(x + w / 2, y + 3, 2 + TS, C_RED);
    lblC(t, x + w / 2, y + h / 3 + 2, a, rgb(90, 80, 70), w - 6, TS > 1 ? 11 : 8);
    lblC(t, x + w / 2, y + h * 2 / 3 + 2, b, c, w - 6, TS > 1 ? 16 : 12);
}
void segColdCase(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    t.fillRect(0, 0, W, H - STRIP_H, rgb(120, 82, 46));
    for (int i = 0; i < 90; i++) t.drawPixel((int)(unit(i * 13 + 1) * W), (int)(unit(i * 7 + 3) * (H - STRIP_H)), rgb(96, 64, 34));
    const int top = segHead(t, "COLD CASE", rgb(255, 230, 200));
    const char* name = "UNKNOWN"; uint8_t days = 3; DetectionType ty = DetectionType::CAMERA;
    const uint8_t rn = Regulars::count();
    if (rn) Regulars::at((uint8_t)(s_loop % rn), name, days, ty);
    const int bot = H - STRIP_H - capRoom() + SY(2);
    // the photo, pinned in the middle
    const int fw = SX(84), fh = (bot - top) * 70 / 100, fx = W / 2 - fw / 2, fy = top + SY(6);
    bar(t, fx + 3, fy + 3, fw, fh, rgb(40, 24, 10));
    bar(t, fx, fy, fw, fh, rgb(236, 232, 224));
    bar(t, fx + 4, fy + 4, fw - 8, fh - SY(20), rgb(30, 30, 34));
    iconIn(t, ty, fx + fw / 2, fy + 4 + (fh - SY(20)) / 2, (fh - SY(20)) / 3);
    for (int i = 0; i < 30; i++) t.drawPixel(fx + 4 + (int)(unit(i + now / 200) * (fw - 8)), fy + 4 + (int)(unit(i * 3 + now / 200) * (fh - SY(24))), rgb(110, 110, 110));
    lblC(t, fx + fw / 2, fy + fh - SY(9), name, C_INK, fw - 6, 12);
    // three cards round it, tied on with red string
    char d1[16], d2[16]; snprintf(d1, sizeof d1, "%u DAYS", (unsigned)days); snprintf(d2, sizeof d2, "%s", kindOf(ty).word);
    const int cw = SX(70), chh = SY(40);
    const int c1x = SX(10), c1y = top + SY(10), c2x = SX(10), c2y = bot - chh, c3x = W - cw - SX(10), c3y = (top + bot) / 2 - chh / 2 + SY(8) > boxBot() + SY(2) ? (top + bot) / 2 - chh / 2 + SY(8) : boxBot() + SY(2);
    const float k = prog(segT, 600, 2400);
    const int fcx = fx + fw / 2, fcy = fy + 4;
    if (k > 0.2f) t.drawLine(c1x + cw / 2, c1y + 3, fcx, fcy, C_RED);
    if (k > 0.5f) t.drawLine(c2x + cw / 2, c2y + 3, fcx, fcy, C_RED);
    if (k > 0.8f) t.drawLine(c3x + cw / 2, c3y + 3, fcx, fcy, C_RED);
    if (k > 0.1f) pinCard(t, c1x, c1y, cw, chh, "SEEN ON", d1, C_INK);
    if (k > 0.4f) pinCard(t, c2x, c2y, cw, chh, "KIND", d2, kindOf(ty).c);
    if (k > 0.7f) pinCard(t, c3x, c3y, cw, chh, "STATUS", "BACK", C_RED);
    const int s = talkSlot(segT); char line[110] = "";
    static const char* const A[] = { "%s. SEEN ON %u DIFFERENT DAYS. THAT'S NOT A COINCIDENCE. THAT'S A SCHEDULE.", "WE CALL IT %s. %u DAYS ON FILE. IT CALLS ITSELF NOTHING. SUSPICIOUS." };
    static const char* const B[] = { "A %s. THE KIND THAT COMES BACK. THEY ALWAYS COME BACK.", "IT'S A %s. OR IT WANTS US TO WRITE THAT DOWN. I WROTE IT DOWN." };
    static const char* const C[] = { "WAIT. THE STRING GOES TO ME. WHY DOES IT GO TO ME.", "NEW SUSPECT. TALL. FOIL HAT. HANDSOME. OH NO.", "I HAVE AN ALIBI. I WAS HERE. ON TV. LOOKING GUILTY." };
    if (segT >= TURN) {   // the turn: one more string, and it goes to his own box
        const float k3 = out3(prog(segT, TURN, TURN + 900)); const int x1 = boxL() + SX(10), y1 = boxBot() - SY(8);
        const int x0 = c3x + cw / 2, y0 = c3y + 3;
        for (int d2 = 0; d2 <= TS; d2++) t.drawLine(x0 + d2, y0, x0 + d2 + (int)((x1 - x0) * k3), y0 + (int)((y1 - y0) * k3), C_RED);
    }
    if (s == 0) snprintf(line, sizeof line, A[deckPick(2, 171, 0)], name, (unsigned)days);
    else if (s == 1) snprintf(line, sizeof line, B[deckPick(2, 172, 1)], kindOf(ty).word);
    else if (s == 2) snprintf(line, sizeof line, "%s", C[deckPick(3, 173, 2)]);
    else if (s == 3 && !tossLine(ST_TINFOIL, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_TINFOIL, now, s >= 0 && ((segT / 170) & 1));
    if (segT >= TURN + 900) {
        const int bx = boxL() + 2, bw = boxW(), by = boxBot() - SY(17);
        bar(t, bx, by, bw, SY(15), (now / 300) & 1 ? C_RED : C_INK); lblC(t, bx + bw / 2, by + SY(8), "SUSPECT", C_WHITE, bw - 6, 12);
        for (int d2 = 0; d2 < 3; d2++) t.drawCircle(bx + bw / 2, 4 + boxH() / 2, SY(30) + d2, C_RED);
    }
    if (line[0]) staffSay(t, ST_TINFOIL, line);
    strip(t, eng, now);
}

// ---- HIGHLIGHTS (Big Jaws) --------------------------------------------------------------
void segHilites(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    const int fb = H - STRIP_H;
    for (int i = 0; i < 8; i++) t.fillRect(i * W / 8, 0, W / 8 + 1, fb, (i & 1) ? rgb(30, 110, 50) : rgb(36, 126, 58));
    for (int i = 1; i < 8; i++) t.drawFastVLine(i * W / 8, 0, fb, rgb(220, 240, 220));
    const int top = segHead(t, "PLAY OF THE NIGHT", C_YEL);
    const Detection* best = nullptr;
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && (!best || d->rssi > best->rssi)) best = d; }
    if (segT < TURN && ((now / 500) & 1)) {   // the tag is as wide as its words need (never less than before)
        const uint8_t sk = lblCode("SLOW MOTION", SX(80), 10); const int sw = narrowPanel() ? std::max((int)SX(84), sfW("SLOW MOTION", sk) + SX(8)) : (int)SX(84);
        bar(t, SX(12), top, sw, SY(16), C_RED);
        if (sw == (int)SX(84)) lblC(t, SX(54), top + SY(8), "SLOW MOTION", C_WHITE, SX(80), 10); else ft(t, SX(12) + (sw - sfW("SLOW MOTION", sk)) / 2, top + SY(8) - sfCap(sk) / 2, "SLOW MOTION", C_WHITE, sk);
    }
    const int bot = H - STRIP_H - capRoom() - SY(10);
    const int s = talkSlot(segT); char line[110] = "";
    if (best) {
        // the replay: in slow motion from the left, circled as it lands
        const uint32_t rt = segT < TURN ? segT : TURN - 1;   // the turn: he stops the tape, and draws on it
        const float k = ease(prog(rt, 300, 5200));
        const int r = (bot - top) / 4, x = SX(30) + (int)((W / 2 - SX(30)) * k), y = (top + bot) / 2 + SY(6);
        for (int g = 1; g <= 3; g++) t.fillCircle(x - g * SX(10), y, r - g * 3, mix565(rgb(36, 126, 58), C_WHITE, 0.18f / g));
        t.fillCircle(x, y, r + 2, C_INK); iconIn(t, best->type, x, y, r - 2);
        if (k >= 1) {
            const float c = prog(rt, 5200, 6400);
            for (int a = 0; a < (int)(60 * c); a++) { const float th = a / 60.0f * 6.283f; t.fillCircle(x + (int)(cosf(th) * (r + SX(10))), y + (int)(sinf(th) * (r + SX(8))), 1 + TS, C_YEL); }
            t.drawLine(x + r + SX(14), y - r - SX(4), x + r + SX(40), y - r - SX(24), C_YEL);
        }
        auto ink = [&](int x0, int y0, int x1, int y1, float p) { for (int i = 0; i <= 14 * p; i++) t.fillCircle(x0 + (x1 - x0) * i / 14, y0 + (y1 - y0) * i / 14, 1 + TS, C_YEL); };
        if (segT > TURN) {   // the mustache, then the hat
            const float a = prog(segT, TURN + 200, TURN + 1100), b = prog(segT, TURN + 1300, TURN + 2300); const int mw = r * 7 / 10;
            for (int i = -14; i <= 14; i++) if (a > 0 && (i + 14) / 28.0f <= a) t.fillCircle(x + i * mw / 14, y + r / 4 + (int)(fabsf(sinf(i / 14.0f * 3.1416f)) * r / 5) - abs(i) * r / 60, 2 + TS, C_YEL);
            if (b > 0) ink(x - r, y - r * 8 / 10, x + r, y - r * 8 / 10, prog(segT, TURN + 1300, TURN + 1600));
            if (b > 0.3f) ink(x - r * 6 / 10, y - r * 8 / 10, x - r * 6 / 10, y - r * 14 / 10, 1);
            if (b > 0.5f) ink(x - r * 6 / 10, y - r * 14 / 10, x + r * 6 / 10, y - r * 14 / 10, 1);
            if (b > 0.8f) ink(x + r * 6 / 10, y - r * 14 / 10, x + r * 6 / 10, y - r * 8 / 10, 1);
        }
        char db[10]; snprintf(db, sizeof db, "%d", best->rssi);
        // the readout: clear of the anchor's box and of the edge on a narrow panel
        const bool nw = narrowPanel();
        const int dbx = nw ? std::min((int)(W - SX(96)), W - tw(t, db, TS + 2) - 6) : (int)(W - SX(96)), boxB = nw ? 4 + boxH() + 6 : 0;
        const int dly = std::max(bot - 8 * (TS + 2) - 8 * TS - SY(8), boxB), dny = std::max(bot - 8 * (TS + 2), dly + 8 * TS + SY(4));
        txt(t, dbx, dny, db, C_WHITE, TS + 2);
        txt(t, dbx, dly, "DBM", C_YEL, TS);
        static const char* const A[] = { "LOOK AT THIS! MINUS %d! FROM RIGHT THERE! UNBELIEVABLE!", "MINUS %d! IN THIS ROOM! THE CROWD GOES QUIET!" };
        static const char* const B[] = { "HERE IT COMES AGAIN, SLOW MOTION. LOOK AT THE FORM ON THAT %s.", "WATCH THE %s COME IN. NOBODY'S MARKING IT. NOBODY!" };
        static const char* const C[] = { "NOW WATCH WHAT HAPPENS WHEN I GIVE HIM A MUSTACHE! THAT'S COACHING!", "PUT A HAT ON HIM! LOOK AT THAT! NOW HE'S A CLOSER!" };
        if (s == 0) snprintf(line, sizeof line, A[deckPick(2, 174, 0)], -(int)best->rssi);
        else if (s == 1) snprintf(line, sizeof line, B[deckPick(2, 175, 1)], Plain::shortName(*best));
        else if (s == 2) snprintf(line, sizeof line, "%s", C[deckPick(2, 176, 2)]);
    } else if (s >= 0 && s <= 2) snprintf(line, sizeof line, "NO PLAYS TONIGHT. I REPLAYED THE ROUTER. IT DIDN'T MOVE.");
    if (s == 3 && !tossLine(ST_JAWS, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_JAWS, now, s >= 0 && ((segT / 150) & 1));
    if (line[0]) staffSay(t, ST_JAWS, line);
    strip(t, eng, now);
}

// ---- THE PANEL: two of the staff argue over one catch; the Elder sleeps ----------------------
constexpr uint16_t PANEL_MS = 17600;
void panelists(uint8_t& a, uint8_t& b) {
    static const uint8_t P[] = { ST_TINFOIL, ST_SUNNY, ST_JAWS, ST_LEFTY, ST_NIGHT, ST_ORBIT, ST_CAPTAIN, ST_DALE };
    constexpr uint8_t PN = sizeof P;
    a = P[hash32(s_loop * 3u + 11u) % PN];
    b = P[(hash32(s_loop * 3u + 11u) % PN + 1 + hash32(s_loop * 5u + 2u) % (PN - 1)) % PN];
}
void segPanel(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_PURP, now);
    uint8_t a, b; panelists(a, b);
    const Guest* g = s_guestN ? &s_guest[s_loop % s_guestN] : nullptr;
    segHead(t, "THE PANEL", C_PINK);
    // tonight's question, up by the title
    char q[40]; snprintf(q, sizeof q, "ON: %s", g ? g->title : "THE ROOM");
    lblR(t, W - SX(10), SY(16), q, C_WHITE, W - SX(150), 12);
    const int s = talkSlot(segT);   // 0 a, 1 b, 2 a, 3 b, 4 the Elder
    const int deskY = H - STRIP_H - capRoom() - SY(6);
    const uint8_t who[3] = { a, ST_ELDER, b };
    const int xs[3] = { W * 20 / 100, W / 2, W * 80 / 100 };
    for (int i = 0; i < 3; i++) {
        const bool talk = (i == 0 && (s == 0 || s == 2)) || (i == 2 && (s == 1 || s == 3)) || (i == 1 && s == 4);
        squachy(t, staffLook(who[i]), xs[i], deskY + SY(22), now, H > W ? 1.35f : 1.6f, talk && ((segT / 170) & 1), i == 1 && s != 4 ? VP::SLEEPY : VP::NONE);
    }
    bar(t, 0, deskY, W, SY(30), rgb(40, 24, 70)); bar(t, 0, deskY, W, 2, C_PINK);
    for (int i = 0; i < 3; i++) {
        const int pw = W * 29 / 100;
        bar(t, xs[i] - pw / 2, deskY + SY(5), pw, SY(14), C_INK);
        if (narrowPanel()) lblCutC(t, xs[i], deskY + SY(12), STAFF[who[i]].name, STAFF[who[i]].c, pw - 6, 9);
        else lblC(t, xs[i], deskY + SY(12), STAFF[who[i]].name, STAFF[who[i]].c, pw - 6, 9);
    }
    if (s != 4) { const int zt = (int)((now / 300) % 6); txt(t, xs[1] + SX(20) + zt, deskY - SY(80) - zt * 2, "z", C_WHITE, TS + (zt > 2)); }
    char line[110] = ""; uint8_t sp = a;
    const DetectionType ty = g ? g->type : DetectionType::META;
    if (s == 0 || s == 2) { sp = a; snprintf(line, sizeof line, "%s", g ? voiceTurn(a, ty, (uint8_t)s) : voiceOpen(a, (uint8_t)s)); }
    else if (s == 1 || s == 3) { sp = b; snprintf(line, sizeof line, "%s", g ? voiceTurn(b, ty, (uint8_t)s) : voiceOpen(b, (uint8_t)s)); }
    else if (s == 4) { sp = ST_ELDER; static const char* const Z[] = { "ZZZ. WHAT? YES. GUILTY. WHO ARE YOU PEOPLE?", "IN MY DAY WE HAD ONE CHANNEL. IT WAS A CAMPFIRE.", "I WASN'T ASLEEP. I WAS VOTING." };
        static const char* const VD[] = { "MORE PANELS", "LUNCH", "ASK AGAIN LATER" };
        const float vk = out3(prog(segT, 400 + 4 * LINE_MS + 300, 400 + 4 * LINE_MS + 600));
        if (vk > 0) { const int vh = SY(44), vy = SY(4) - (int)((1 - vk) * SY(60)), vw = W - SX(60); coverText(0, 0, W, SY(50)); bar(t, 0, 0, W, SY(4) + vh + SY(2), rgb(40, 24, 70)); bar(t, SX(30), vy, vw, vh, C_INK); for (int i = 0; i < 2; i++) t.drawRect(SX(30) + 2 + i, vy + 2 + i, vw - 4 - 2 * i, vh - 4 - 2 * i, C_YEL);
            lblC(t, W / 2, vy + SY(12), "THE PANEL HAS DECIDED", C_WHITE, vw - 12, 10); plainC(t, F_SHOUT, W / 2, vy + SY(21), VD[deckPick(3, 185, 4)], vw - 14, 18, C_YEL); } snprintf(line, sizeof line, "%s", Z[deckPick(3, 177, 4)]); }
    if (line[0]) staffSay(t, sp, line, g);
    strip(t, eng, now);
}

// ---- HTP INVESTIGATES (Agent Tinfoil): one story in three parts, an episode apart ---------------
void segInvest(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    t.fillRect(0, 0, W, H - STRIP_H, rgb(8, 8, 14));
    // the searchlight
    const float a = sinf(now / 1400.0f) * 0.5f;
    const int ox = W / 2, oy = H - STRIP_H, len = H;
    t.fillTriangle(ox, oy, ox + (int)(sinf(a - 0.18f) * len), oy - (int)(cosf(a - 0.18f) * len), ox + (int)(sinf(a + 0.18f) * len), oy - (int)(cosf(a + 0.18f) * len), rgb(28, 28, 40));
    const int top = segHead(t, "HTP INVESTIGATES", C_RED);
    const uint8_t part = (uint8_t)(ShowMem::episode() % 3) + 1;
    char pt[16]; snprintf(pt, sizeof pt, "PART %u OF 3", (unsigned)part);
    bar(t, SX(12), top, SX(90), SY(16), C_RED); lblC(t, SX(57), top + SY(8), pt, C_WHITE, SX(86), 10);
    // the subject: the week's most-seen, else tonight's first guest
    const char* title = "THE ROUTER"; DetectionType ty = DetectionType::META;
    if (ShowMem::topCount()) { title = ShowMem::topAt(0).title; ty = (DetectionType)ShowMem::topAt(0).type; }
    else if (s_guestN) { title = s_guest[0].title; ty = s_guest[0].type; }
    const int bot = H - STRIP_H - capRoom() - SY(12), cx = W / 2, cy = (top + SY(20) + bot) / 2, r = (bot - top - SY(20)) / 3;
    t.fillCircle(cx, cy, r + 4, rgb(30, 30, 44)); iconIn(t, ty, cx, cy, r - 2);
    // the magnifier drifting over it
    const int mx = cx + (int)(cosf(now / 900.0f) * r * 0.6f), my = cy + (int)(sinf(now / 700.0f) * r * 0.4f);
    t.drawCircle(mx, my, r + SX(4), C_WHITE); t.drawCircle(mx, my, r + SX(5), C_WHITE);
    t.drawLine(mx + (int)((r + SX(5)) * 0.7f), my + (int)((r + SX(5)) * 0.7f), mx + r + SX(24), my + r + SX(24), rgb(200, 170, 120));
    const bool lights = segT >= TURN && segT < TURN + LINE_UP;
    lblC(t, cx, lights ? bot + SY(1) : bot - SY(4), title, lights ? C_INK : C_WHITE, W - SX(40), 12);
    if (lights) {   // the turn: it was a closet
        const int fl2 = H - STRIP_H - SY(30);
        t.fillRect(0, 0, W, fl2, rgb(226, 214, 186)); t.fillRect(0, fl2, W, H - STRIP_H - fl2, rgb(150, 110, 70));
        const int shy = SY(58); bar(t, SX(12), shy, SX(128), SY(5), rgb(130, 90, 54));
        static const uint16_t TIN[4] = { rgb(200, 60, 50), rgb(60, 120, 190), rgb(240, 200, 70), rgb(90, 160, 90) };
        for (int i = 0; i < 4; i++) { bar(t, SX(18 + i * 30), shy - SY(20 + (i & 1) * 5), SX(20), SY(20 + (i & 1) * 5), TIN[i]); bar(t, SX(20 + i * 30), shy - SY(13), SX(16), SY(6), C_WHITE); }
        t.drawFastVLine(SX(166), 0, SY(16), C_INK); t.fillCircle(SX(166), SY(22), SY(8), C_YEL); t.drawCircle(SX(166), SY(22), SY(8), C_INK);
        // the mop, in its bucket
        for (int i = 0; i < 2 + TS; i++) t.drawLine(SX(34) + i, SY(74), SX(46) + i, SY(160), rgb(170, 120, 70));
        bar(t, SX(30), SY(130), SX(36), SY(30), rgb(70, 130, 200)); bar(t, SX(28), SY(128), SX(40), SY(4), rgb(110, 170, 230));
        // the evidence was a picture on a stick
        for (int i = 0; i < 2 + TS; i++) t.drawFastVLine(cx + i, cy, SY(70), rgb(170, 120, 70));
        t.fillCircle(cx, cy, r + 3, C_WHITE); t.drawCircle(cx, cy, r + 3, C_INK); iconIn(t, ty, cx, cy, r - 2);
    }
    static const char* const LIT[] = { "WHO TURNED ON THE LIGHT. THIS IS UNDERCOVER. THIS IS A CLOSET.", "THAT'S NOT A CRIME SCENE. THAT'S WHERE WE KEEP THE MOP.", "SOMEBODY NEEDED PAPER TOWELS. THE TRUTH CAN WAIT." };
    static const char* const P1[] = { "PART ONE. IT WAS THERE WHEN WE TURNED THE BOARD ON.", "%s. THE MOST-SEEN DEVICE THIS WEEK. WHY. THAT'S THE QUESTION.", "WE ASKED IT FOR COMMENT. IT SENT A BEACON. EVERY HUNDRED MILLISECONDS." };
    static const char* const P2[] = { "PART TWO. IT WAS THERE WHEN WE WENT TO BED.", "WE FOLLOWED THE SIGNAL. IT LED TO THE KITCHEN. THEN BACK.", "SOURCES SAY %s NEVER SLEEPS. THE SOURCE IS ME." };
    static const char* const P3[] = { "PART THREE. IT WAS ALWAYS %s. I ALWAYS KNEW.", "WE PULLED THE THREAD. IT WAS A CABLE. IT ONLY CHARGES.", "IT WAS ALWAYS %s. WE KNEW. WE ALWAYS KNEW." };
    const char* const* P = part == 1 ? P1 : part == 2 ? P2 : P3;
    const int s = talkSlot(segT); char line[110] = "";
    if (s == 2) snprintf(line, sizeof line, "%s", LIT[deckPick(3, 186, 2)]);
    else if (s >= 0 && s <= 1) snprintf(line, sizeof line, P[s], title);
    else if (s == 3) snprintf(line, sizeof line, "%s", part < 3 ? "TO BE CONTINUED. DON'T TELL ANYONE. ESPECIALLY THE ROUTER." : "CASE CLOSED. NEW CASE OPENS NEXT EPISODE. THERE'S ALWAYS A CASE.");
    if (s == 3) { const int sty = std::max(cy - (int)SY(14), boxBot() + (int)SY(3)); bar(t, 0, sty, W, SY(28), C_INK); coverText(0, sty, W, SY(28)); plainC(t, F_SHOUT, W / 2, sty + SY(5), part < 3 ? "TO BE CONTINUED" : "CASE CLOSED", W - SX(20), TS > 1 ? 24 : 18, part < 3 ? C_YEL : C_RED); }
    staffBox(t, ST_TINFOIL, now, s >= 0 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, ST_TINFOIL, line);
    strip(t, eng, now);
}

// ---- VIEWER MAIL (Sunny) --------------------------------------------------------------------
struct Letter { const char* q; const char* a; };
const Letter LETTERS[] = {
    { "My board only works with the case off.",           "THEN LEAVE IT OFF! FREEDOM!" },
    { "Which cable carries data?",                        "THE ONE YOU DIDN'T TRY! IT'S ALWAYS THAT ONE!" },
    { "How long do I hold BOOT?",                         "UNTIL YOU FEEL IT! THEN ONE MORE SECOND!" },
    { "Why is my screen upside down?",                    "IT'S NOT! YOU ARE! TRY THE OTHER ROTATION!" },
    { "My parts have been in transit since spring.",      "THEY'RE ON A JOURNEY! LIKE ALL OF US!" },
    { "The serial monitor is just screaming symbols.",    "IT'S HAPPY TO SEE YOU! ALSO, CHECK THE BAUD!" },
    { "I printed a case. It almost fits.",                "ALMOST IS A KIND OF FITS! I BELIEVE IN IT!" },
    { "Is that a camera in my doorbell?",                 "YES! SAY HI! THEN READ THE SETTINGS!" },
    { "It worked yesterday. I changed nothing.",          "YOU CHANGED SOMETHING! WE ALL DO! IT'S GROWTH!" },
    { "How many cables is too many?",                     "THERE'S NO SUCH NUMBER! BUY A BIGGER DRAWER!" },
    { "My touchscreen presses the wrong thing.",          "THAT'S CALIBRATION! OR FATE! TRY BOTH!" },
    { "Do I really need a bigger battery?",               "YES! YOU ALWAYS DO! EVERYONE ALWAYS DOES!" },
};
constexpr uint8_t LETTERS_N = sizeof(LETTERS) / sizeof(LETTERS[0]);
// The turn: the letter has another side.
const Letter OVERLEAF[] = {
    { "P.S. Is this still the pizza place?",             "IT IS NOW! TWO LARGE! FORTY MINUTES!" },
    { "P.S. I live next door. You are very loud.",       "HI, NEIGHBOR! WE'LL BE LOUDER SO YOU CAN HEAR!" },
    { "P.S. This is the router. Please go to bed.",      "THE ROUTER LEARNED TO WRITE! I'M SO PROUD!" },
    { "P.S. I'm in the lobby.",                          "WE DON'T HAVE A LOBBY! HOW EXCITING!" },
    { "P.S. Your intern owes me money.",                 "HE OWES EVERYBODY! JOIN THE CLUB! THERE ARE JACKETS!" },
    { "P.S. Please stop saying my name on the air.",     "WE WON'T SAY IT, GREG!" },
};
void segLetters(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    ribs(t, 0, H - STRIP_H, PAL_HOT, now);
    const int top = segHead(t, "VIEWER MAIL", C_PINK);
    const bool ps = segT >= TURN - 300; const Letter& L = ps ? OVERLEAF[deckPick(sizeof(OVERLEAF) / sizeof(OVERLEAF[0]), 187, 0)] : LETTERS[deckPick(LETTERS_N, 178, 0)];
    const int bot = H - STRIP_H - capRoom() - SY(10);
    const int px = SX(14), pw = W * 64 / 100 < boxL() - px - SX(6) ? W * 64 / 100 : boxL() - px - SX(6), ph = bot - top - SY(4), py = top + SY(4);
    const float in = segT < TURN - 700 ? out3(prog(segT, 0, 800)) : segT < TURN - 300 ? 1 - prog(segT, TURN - 700, TURN - 300) : out3(prog(segT, TURN - 300, TURN + 300));
    const int yy = py + (int)((1 - in) * (H - py));
    bar(t, px + 3, yy + 3, pw, ph, rgb(40, 10, 30));
    bar(t, px, yy, pw, ph, rgb(250, 244, 228));
    for (int y = yy + SY(22); y < yy + ph - 4; y += SY(14)) t.drawFastHLine(px + 6, y, pw - 12, rgb(200, 210, 236));
    ft(t, px + SX(10), yy + SY(8), ps ? "(over)" : "Dear Desk,", rgb(40, 40, 110), sfPx(F_SCRIPT, TS > 1 ? 24 : 17));
    // textBlock counts lines; the signature goes under the last one, or not at all
    const int qcap = TS > 1 ? 20 : 17, qy = yy + std::max((int)SY(28), 26);
    const int qn = textBlock(t, F_SCRIPT, px + pw / 2, qy, L.q, pw - SX(16), qcap, rgb(40, 40, 110), 3);
    const uint8_t qc = sf(F_SCRIPT, qcap);
    const int sy = qy + (qn - 1) * sfLine(qc) + sfCap(qc) + SY(9);
    if (!ps && sy <= yy + ph - SY(7)) lblR(t, px + pw - SX(8), sy, "- A BUILDER, SOMEWHERE", rgb(90, 90, 120), pw - SX(16), 9);
    const int s = talkSlot(segT); char line[110] = "";
    static const char* const READ[] = { "OOH, A LETTER! LET'S SEE!", "MAIL! I LOVE MAIL! EVEN THIS MAIL!", "A VIEWER WRITES! HI, VIEWER!" };
    if (s == 0) snprintf(line, sizeof line, "%s", READ[deckPick(3, 179, 0)]);
    else if (s == 1) snprintf(line, sizeof line, "%s", L.a);
    else if (s == 2) snprintf(line, sizeof line, "%s", L.a);
    else if (s == 3 && !tossLine(ST_SUNNY, line, sizeof line)) line[0] = 0;
    staffBox(t, ST_SUNNY, now, s >= 0 && ((segT / 170) & 1));
    if (line[0]) staffSay(t, ST_SUNNY, line);
    strip(t, eng, now);
}

// ---- the rundown: the newsroom's own segments, in turn -----------------------------------------
uint8_t s_staffRot = 0;
void staffSegments(const DetectionEngine& eng, uint32_t now, uint8_t want) {
    static const Seg ORDER[] = { Seg::TRAFFIC, Seg::MARKETS, Seg::PANEL, Seg::MEMORIAM, Seg::LETTERS, Seg::COLDCASE, Seg::HILITES, Seg::CORRECT, Seg::INVEST };
    constexpr uint8_t ON = sizeof(ORDER) / sizeof(ORDER[0]);
    const Detection* tmp[1] = { nullptr };
    uint8_t added = 0;
    for (uint8_t k = 0; k < ON && added < want; k++) {
        const Seg sg = ORDER[(s_staffRot + k) % ON];
        bool ok = true;
        if (sg == Seg::COLDCASE) ok = Regulars::count() > 0;
        else if (sg == Seg::MEMORIAM) ok = departed(eng, now, tmp, 1) > 0 || hash32(s_loop * 3u) % 3 == 0;
        else if (sg == Seg::HILITES) ok = eng.logCount() > 0;
        if (!ok) continue;
        add(sg, sg == Seg::PANEL ? PANEL_MS : STAFF_MS);
        added++; s_staffRot = (uint8_t)((s_staffRot + k + 1) % ON); k = (uint8_t)-1;
    }
}
