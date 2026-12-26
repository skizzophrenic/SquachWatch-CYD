// Made from the Sound Lab 3 page's recipes (2026-12-23). One list of parts per
// sound; the kinds and fields are explained in sound_kit.cpp.

// ---- SQUACHY TALKS ----
static const Part TALK_TRACKER[] = {
    { VOICE, 0, COS, 0, 300, 0, 12, 60, 100, { 190, 185, 290 }, { UH, UH, AH }, { 0, 0.1f, 50 } } };
static const Part TALK_CAMERA[] = {
    { VOICE, 0, COS, 0, 420, 0, 12, 60, 100, { 210, 300, 250 }, { OO, OO, OO }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 160, 0, 12, 60, 100, { 200, 150 }, { EH, EH }, { 0, 0.1f } } };
static const Part TALK_POLICE[] = {
    { AIR, 0, 0, 0, 150, 40, 4, 70, 80, { 4200, 5200 }, {}, { 1.4f } },
    { VOICE, 0, COS, 0, 300, 0, 12, 60, 100, { 250, 370, 300 }, { EH, EE, EE }, { 0, 0.1f, 45 } } };
static const Part TALK_DRONE[] = {
    { VOICE, 0, COS, 0, 620, 0, 12, 60, 100, { 170, 320, 190 }, { OO, OH, AH }, { 0, 0.1f } } };
static const Part TALK_HACKER[] = {
    { VOICE, 0, COS, 0, 110, 45, 12, 60, 100, { 230, 190 }, { EH, EH }, { 0, 0.1f, 45 } },
    { VOICE, 0, COS, 0, 110, 45, 12, 60, 100, { 208, 168 }, { EH, EH }, { 0, 0.1f, 45 } },
    { VOICE, 0, COS, 0, 110, 45, 12, 60, 100, { 186, 146 }, { EH, EH }, { 0, 0.1f, 45 } } };
static const Part TALK_OTHER[] = {
    { VOICE, 0, COS, 0, 170, 0, 12, 60, 100, { 170, 195 }, { MM, MM }, { 0, 0.1f } } };
static const Part TALK_WATCH[] = {
    { VOICE, 0, COS, 0, 300, 90, 12, 60, 100, { 240, 380, 330 }, { EH, EE, EE }, { 0, 0.1f, 50 } },
    { VOICE, 0, COS, 0, 380, 0, 12, 60, 100, { 260, 430, 340 }, { EH, EE, EE }, { 0, 0.1f, 50 } } };
static const Part TALK_SQUAD[] = {
    { VOICE, 0, COS, 0, 330, 0, 12, 60, 100, { 190, 330, 240 }, { EE, OH, OO }, { 0, 0.1f } } };
static const Part TALK_LOW[] = {
    { VOICE, 0, COS, 0, 1100, 0, 12, 50, 100, { 200, 290, 230, 110 }, { AH, AH, OH, MM }, { 0, 0.3f } } };
static const Part TALK_MSG[] = {
    { VOICE, 0, COS, 0, 150, 50, 12, 60, 100, { 190, 180 }, { MM, MM }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 220, 0, 12, 60, 100, { 230, 290 }, { MM, MM }, { 0, 0.1f } } };
static const Part TALK_VISIT[] = {
    { VOICE, 0, COS, 0, 260, 40, 12, 60, 100, { 240, 340, 260 }, { AH, EE }, { 0, 0.1f, 60 } },
    { VOICE, 0, COS, 0, 190, 0, 12, 60, 100, { 250, 200 }, { EH, EH }, { 0, 0.1f } } };
static const Part TALK_THROW[] = {
    { VOICE, 0, COS, 0, 720, 0, 12, 60, 100, { 260, 520, 600, 420 }, { OO, EE, EE, EE }, { 0, 0.1f, 0, 0.03f } } };
static const Part TALK_LAND[] = {
    { TONE, SIN, 0, 0, 80, 0, 1, 20, 90, { 120, 45 }, {}, {} },
    { VOICE, 0, WITH | COS, 0, 230, 0, 6, 45, 100, { 175, 150, 105 }, { UH, OO, OO }, { 0, 0.1f } } };
static const Part TALK_PLUG[] = {
    { VOICE, 0, COS, 0, 560, 0, 12, 60, 100, { 160, 230, 200 }, { AH, AH, OH }, { 0, 0.25f } } };
static const Part TALK_UNPLUG[] = {
    { VOICE, 0, COS, 0, 480, 0, 12, 60, 100, { 270, 240, 150 }, { AH, OH, OH }, { 0, 0.1f } } };
static const Part TALK_FIX[] = {
    { VOICE, 0, COS, 0, 340, 0, 12, 60, 100, { 250, 480, 440 }, { OO, OO, OO }, { 0, 0.1f } } };
static const Part TALK_LOST[] = {
    { VOICE, 0, COS, 0, 130, 80, 12, 60, 100, { 250, 240 }, { UH, UH }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 280, 0, 12, 60, 100, { 200, 165 }, { OH, OH }, { 0, 0.1f } } };

// ---- DEEP WOODS ----
static const Part WOODS_TRACKER[] = {
    { AIR, 0, 0, 0, 35, 0, 1, 10, 100, { 950 }, {}, { 2.5f } },
    { TONE, SIN, WITH, 0, 70, 130, 1, 10, 100, { 480, 300 }, {}, {} },
    { AIR, 0, 0, 0, 35, 0, 1, 10, 100, { 900 }, {}, { 2.5f } },
    { TONE, SIN, WITH, 0, 80, 0, 1, 10, 100, { 460, 280 }, {}, {} } };
static const Part WOODS_CAMERA[] = {
    { VOICE, 0, COS, 0, 170, 110, 12, 60, 100, { 370, 390 }, { OO, OO }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 460, 0, 12, 60, 100, { 390, 410, 360 }, { OO, OO, OO }, { 0, 0.1f, 0, 0.02f } } };
static const Part WOODS_POLICE[] = {
    { VOICE, 0, COS, 0, 150, 75, 6, 60, 100, { 540, 430 }, { AH, AH }, { 0, 0.55f } },
    { VOICE, 0, COS, 0, 150, 75, 6, 60, 100, { 520, 430 }, { AH, AH }, { 0, 0.55f } },
    { VOICE, 0, COS, 0, 150, 75, 6, 60, 100, { 500, 430 }, { AH, AH }, { 0, 0.55f } } };
static const Part WOODS_DRONE[] = {
    { TONE, SAW, COS, 0, 760, 0, 120, 50, 100, { 420, 560, 520, 380 }, {}, { 0.05f, 21 } } };
static const Part WOODS_HACKER[] = {
    { VOICE, 0, COS, 0, 60, 28, 4, 60, 100, { 520, 430 }, { IH, EE }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 60, 28, 4, 60, 100, { 550, 430 }, { IH, EE }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 60, 28, 4, 60, 100, { 580, 430 }, { IH, EE }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 60, 28, 4, 60, 100, { 610, 430 }, { IH, EE }, { 0, 0.1f } } };
static const Part WOODS_OTHER[] = {
    { TONE, SIN, 0, 0, 55, 35, 6, 60, 100, { 4200 }, {}, { 0, 0, 0, 55 } },
    { TONE, SIN, 0, 0, 55, 35, 6, 60, 100, { 4200 }, {}, { 0, 0, 0, 55 } },
    { TONE, SIN, 0, 0, 70, 0, 6, 60, 100, { 4200 }, {}, { 0, 0, 0, 55 } } };
static const Part WOODS_WATCH[] = {
    { VOICE, 0, COS, 0, 520, 120, 25, 70, 100, { 240, 300, 500 }, { OO, OO, OO, OH }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 560, 0, 25, 70, 100, { 240, 300, 520 }, { OO, OO, OO, OH }, { 0, 0.1f } } };
static const Part WOODS_SQUAD[] = {
    { VOICE, 0, COS, 0, 480, 0, 40, 60, 100, { 250, 310, 480 }, { OO, OO, OO }, { 0, 0.2f } } };
static const Part WOODS_LOW[] = {
    { TONE, SAW, 0, 0, 240, 120, 20, 60, 100, { 190, 150 }, {}, { 0, 0, 0, 34 } },
    { TONE, SAW, COS, 0, 420, 0, 20, 60, 100, { 170, 115 }, {}, { 0, 0, 0, 26 } } };
static const Part WOODS_MSG[] = {
    { TONE, SIN, COS, 0, 210, 30, 14, 60, 100, { 2350, 2300 }, {}, {} },
    { TONE, SIN, COS, 0, 300, 0, 14, 60, 100, { 1950, 1900 }, {}, {} } };
static const Part WOODS_VISIT[] = {
    { AIR, 0, 0, 0, 110, 110, 12, 30, 100, { 1500, 2600 }, {}, { 0.8f, 38 } },
    { AIR, 0, 0, 0, 110, 110, 12, 30, 100, { 1750, 2600 }, {}, { 0.8f, 38 } },
    { AIR, 0, 0, 0, 110, 110, 12, 30, 100, { 2000, 2600 }, {}, { 0.8f, 38 } } };
static const Part WOODS_THROW[] = {
    { TONE, SIN, 0, 0, 48, 18, 6, 60, 100, { 1300, 1900 }, {}, {} },
    { TONE, SIN, 0, 0, 48, 18, 6, 60, 100, { 1510, 2130 }, {}, {} },
    { TONE, SIN, 0, 0, 48, 18, 6, 60, 100, { 1720, 2360 }, {}, {} },
    { TONE, SIN, 0, 0, 48, 18, 6, 60, 100, { 1930, 2590 }, {}, {} },
    { TONE, SIN, 0, 0, 48, 18, 6, 60, 100, { 2140, 2820 }, {}, {} } };
static const Part WOODS_LAND[] = {
    { TONE, SIN, 0, 0, 90, 0, 1, 20, 100, { 150, 50 }, {}, {} },
    { AIR, 0, WITH, 0, 260, 0, 2, 20, 100, { 2600, 900 }, {}, { 0.6f, 30 } } };
static const Part WOODS_PLUG[] = {
    { AIR, 0, 0, 0, 420, 0, 160, 70, 100, { 400, 1500 }, {}, { 0.7f } },
    { AIR, 0, WITH, 0, 14, 0, 1, 20, 120, { 2600 }, {}, { 2 } },
    { AIR, 0, WITH, 90, 14, 0, 1, 20, 120, { 2600 }, {}, { 2 } },
    { AIR, 0, WITH, 150, 14, 0, 1, 20, 120, { 2600 }, {}, { 2 } },
    { AIR, 0, WITH, 270, 14, 0, 1, 20, 120, { 2600 }, {}, { 2 } } };
static const Part WOODS_UNPLUG[] = {
    { AIR, 0, COS, 0, 420, 0, 20, 30, 100, { 1900, 500 }, {}, { 0.8f } } };
static const Part WOODS_FIX[] = {
    { TONE, SIN, 0, 0, 90, 40, 8, 60, 100, { 1500, 2300 }, {}, {} },
    { TONE, SIN, 0, 0, 110, 0, 8, 60, 100, { 1800, 2900 }, {}, {} } };
static const Part WOODS_LOST[] = {
    { VOICE, 0, COS, 0, 300, 60, 12, 60, 100, { 330, 420, 350 }, { OO, OO, OO }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 360, 0, 12, 60, 100, { 340, 310 }, { OO, OO }, { 0, 0.1f } } };

// ---- LATE NIGHT ----
static const Part NIGHT_TRACKER[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 659 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 130, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_CAMERA[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 988 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_POLICE[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 392 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 150, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 150, 420, 0, 1, 80, 100, { 392 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_DRONE[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 85, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 85, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 85, 420, 0, 1, 80, 100, { 1175 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 85, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_HACKER[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 622 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 110, 420, 0, 1, 80, 100, { 659 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 110, 420, 0, 1, 80, 100, { 622 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_OTHER[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_WATCH[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 740 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 1175 }, {}, { 0.992f, 0.35f } },
    { TONE, SIN, 0, 0, 1, 120, 4, 60, 0, { 587 }, {}, {} },
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 659 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 988 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 55, 420, 0, 1, 80, 100, { 1319 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_SQUAD[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 1175 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_LOW[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 659 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 440 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_MSG[] = {
    { BELL, 0, 0, 0, 450, 0, 2, 0, 100, { 1568 }, {}, { 3.5f, 1, 260 } },
    { BELL, 0, WITH, 110, 520, 0, 2, 0, 100, { 2093 }, {}, { 3.5f, 1, 320 } } };
static const Part NIGHT_VISIT[] = {
    { BELL, 0, 0, 0, 420, 0, 2, 0, 100, { 1047 }, {}, { 2, 0.6f, 300 } },
    { BELL, 0, 0, -120, 620, 0, 2, 0, 100, { 784 }, {}, { 2, 0.6f, 420 } } };
static const Part NIGHT_THROW[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 523 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 659 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 1047 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 45, 420, 0, 1, 80, 100, { 1319 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_LAND[] = {
    { BELL, 0, 0, 0, 300, 0, 2, 0, 100, { 262 }, {}, { 4, 1.2f, 120 } },
    { BELL, 0, WITH, 0, 260, 0, 2, 0, 100, { 523 }, {}, { 4, 0.6f, 80 } } };
static const Part NIGHT_PLUG[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 440 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_UNPLUG[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 880 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 587 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 120, 420, 0, 1, 80, 100, { 440 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_FIX[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 784 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 90, 420, 0, 1, 80, 100, { 1175 }, {}, { 0.992f, 0.35f } } };
static const Part NIGHT_LOST[] = {
    { KALIMBA, 0, 0, 0, 420, 0, 1, 80, 100, { 740 }, {}, { 0.992f, 0.35f } },
    { KALIMBA, 0, WITH, 150, 420, 0, 1, 80, 100, { 554 }, {}, { 0.992f, 0.35f } } };

// ---- SATURDAY TOONS ----
static const Part TOON_TRACKER[] = {
    { TONE, TRI, 0, 0, 420, 0, 2, 20, 100, { 300, 420 }, {}, { 0.35f, 17, 170 } } };
static const Part TOON_CAMERA[] = {
    { AIR, 0, 0, 0, 22, 45, 1, 60, 100, { 2800 }, {}, { 1.5f } },
    { AIR, 0, 0, 0, 28, 30, 1, 60, 100, { 1900 }, {}, { 1.5f } },
    { BELL, 0, 0, 0, 480, 0, 2, 0, 100, { 2637 }, {}, { 3, 0.8f, 240 } } };
static const Part TOON_POLICE[] = {
    { TONE, SIN, 0, 0, 110, 60, 4, 60, 100, { 2350 }, {}, { 0.04f, 32 } },
    { TONE, SIN, 0, 0, 320, 0, 4, 60, 100, { 2350 }, {}, { 0.04f, 32 } } };
static const Part TOON_DRONE[] = {
    { TONE, SIN, 0, 0, 640, 0, 30, 60, 100, { 700, 1500, 1100, 1900 }, {}, { 0.02f, 9 } } };
static const Part TOON_HACKER[] = {
    { PLUCK, 0, 0, 0, 120, 45, 1, 80, 100, { 392 }, {}, { 0.975f, 0.7f } },
    { PLUCK, 0, 0, 0, 120, 45, 1, 80, 100, { 466 }, {}, { 0.975f, 0.7f } },
    { PLUCK, 0, 0, 0, 120, 45, 1, 80, 100, { 370 }, {}, { 0.975f, 0.7f } },
    { PLUCK, 0, 0, 0, 120, 45, 1, 80, 100, { 440 }, {}, { 0.975f, 0.7f } } };
static const Part TOON_OTHER[] = {
    { TONE, SIN, 0, 0, 75, 0, 4, 40, 100, { 420, 1150 }, {}, {} } };
static const Part TOON_WATCH[] = {
    { VOICE, 0, COS, 0, 230, 0, 12, 60, 100, { 230, 460 }, { AH, OO }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 560, 0, 12, 60, 100, { 460, 480, 210 }, { OO, OO, AH }, { 0, 0.1f, 0, 0.03f } } };
static const Part TOON_SQUAD[] = {
    { TONE, SQ, 0, 0, 90, 15, 4, 60, 100, { 523 }, {}, {} },
    { TONE, SQ, 0, 0, 90, 15, 4, 60, 100, { 698 }, {}, {} },
    { TONE, SQ, 0, 0, 90, 15, 4, 60, 100, { 880 }, {}, {} },
    { TONE, SQ, COS, 0, 240, 0, 4, 60, 100, { 1047 }, {}, {} } };
static const Part TOON_LOW[] = {
    { TONE, SAW, 0, 0, 190, 25, 20, 60, 100, { 330 }, {}, {} },
    { TONE, SAW, 0, 0, 190, 25, 20, 60, 100, { 311 }, {}, {} },
    { TONE, SAW, 0, 0, 190, 25, 20, 60, 100, { 294 }, {}, {} },
    { TONE, SAW, 0, 0, 620, 0, 20, 60, 100, { 277, 262 }, {}, { 0.035f, 6 } } };
static const Part TOON_MSG[] = {
    { VOICE, 0, COS, 0, 190, 20, 12, 60, 100, { 440, 520 }, { OO, OO }, { 0, 0.1f } },
    { VOICE, 0, COS, 0, 310, 0, 12, 60, 100, { 400, 350 }, { OO, OO }, { 0, 0.1f } } };
static const Part TOON_VISIT[] = {
    { AIR, 0, 0, 0, 38, 110, 1, 10, 80, { 850 }, {}, { 3 } },
    { AIR, 0, 0, 0, 38, 90, 1, 10, 110, { 1020 }, {}, { 3 } },
    { AIR, 0, 0, 0, 38, 90, 1, 10, 140, { 1190 }, {}, { 3 } } };
static const Part TOON_THROW[] = {
    { TONE, SIN, 0, 0, 420, 0, 10, 80, 100, { 380, 1900 }, {}, {} } };
static const Part TOON_LAND[] = {
    { AIR, 0, 0, 0, 70, 0, 1, 30, 100, { 1400, 400 }, {}, { 0.6f } },
    { TONE, SIN, WITH, 0, 80, 0, 1, 60, 100, { 190, 60 }, {}, {} },
    { TONE, TRI, 0, -20, 340, 0, 4, 10, 60, { 360 }, {}, { 0.3f, 19, 120 } } };
static const Part TOON_PLUG[] = {
    { TONE, SIN, 0, 0, 110, 35, 8, 60, 100, { 520, 190 }, {}, {} },
    { TONE, SIN, 0, 0, 110, 0, 6, 60, 100, { 210, 760 }, {}, {} } };
static const Part TOON_UNPLUG[] = {
    { TONE, SAW, 0, 0, 760, 0, 10, 60, 100, { 900, 1250, 700, 240 }, {}, { 0.09f, 24 } } };
static const Part TOON_FIX[] = {
    { TONE, SQ, 0, 0, 80, 40, 4, 60, 100, { 784 }, {}, {} },
    { TONE, SQ, COS, 0, 300, 0, 4, 60, 100, { 1047 }, {}, {} },
    { TONE, SQ, WITH | COS, 0, 300, 0, 4, 60, 100, { 1319 }, {}, {} } };
static const Part TOON_LOST[] = {
    { TONE, SIN, 0, 0, 700, 0, 10, 80, 100, { 1500, 260 }, {}, {} } };

// ---- CONTROL ROOM ----
static const Part CONTROL_TRACKER[] = {
    { BELL, 0, 0, 0, 620, 0, 2, 0, 100, { 1250 }, {}, { 1, 0.2f, 240 } } };
static const Part CONTROL_CAMERA[] = {
    { AIR, 0, 0, 0, 16, 35, 1, 60, 100, { 3200 }, {}, { 1.4f } },
    { AIR, 0, 0, 0, 22, 50, 1, 60, 100, { 2100 }, {}, { 1.4f } },
    { AIR, 0, 0, 0, 190, 0, 15, 60, 100, { 900, 1700 }, {}, { 2.5f, 42 } } };
static const Part CONTROL_POLICE[] = {
    { AIR, 0, 0, 0, 70, 25, 4, 60, 100, { 1800 }, {}, { 0.8f } },
    { TONE, SIN, 0, 0, 90, 25, 4, 60, 100, { 980 }, {}, {} },
    { TONE, SIN, 0, 0, 170, 15, 4, 60, 100, { 760 }, {}, {} },
    { AIR, 0, 0, 0, 80, 0, 4, 60, 100, { 1700 }, {}, { 0.8f } } };
static const Part CONTROL_DRONE[] = {
    { TONE, SIN, 0, 0, 420, 0, 60, 80, 100, { 500, 1900 }, {}, {} },
    { BELL, 0, 0, 0, 380, 0, 2, 0, 100, { 1900 }, {}, { 1, 0.3f, 160 } } };
static const Part CONTROL_HACKER[] = {
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 1200 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 2200 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 1200 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 2200 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 1800 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 1300 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 0, 2, 90, 100, { 2400 }, {}, {} },
    { AIR, 0, 0, 0, 130, 0, 4, 60, 100, { 1900 }, {}, { 1.2f } } };
static const Part CONTROL_OTHER[] = {
    { AIR, 0, 0, 0, 12, 48, 1, 20, 100, { 2300 }, {}, { 2 } },
    { AIR, 0, 0, 0, 12, 62, 1, 20, 100, { 2500 }, {}, { 2 } },
    { AIR, 0, 0, 0, 12, 76, 1, 20, 100, { 2700 }, {}, { 2 } } };
static const Part CONTROL_WATCH[] = {
    { BELL, 0, 0, 0, 300, 40, 2, 0, 100, { 1050 }, {}, { 1, 0.3f, 190 } },
    { BELL, 0, 0, 0, 260, 10, 2, 0, 100, { 1250 }, {}, { 1, 0.3f, 190 } },
    { BELL, 0, 0, 0, 520, 0, 2, 0, 100, { 1500 }, {}, { 1, 0.3f, 260 } } };
static const Part CONTROL_SQUAD[] = {
    { AIR, 0, 0, 0, 55, 20, 2, 60, 100, { 1700 }, {}, { 0.8f } },
    { TONE, SIN, 0, 0, 80, 30, 4, 60, 100, { 1400 }, {}, {} },
    { TONE, SIN, 0, 0, 80, 20, 4, 60, 100, { 1400 }, {}, {} },
    { AIR, 0, 0, 0, 70, 0, 2, 60, 100, { 1700 }, {}, { 0.8f } } };
static const Part CONTROL_LOW[] = {
    { TONE, SAW, COS, 0, 900, 0, 20, 60, 100, { 210, 190, 90 }, {}, { 0, 0, 0, 16 } } };
static const Part CONTROL_MSG[] = {
    { TONE, SIN, 0, 0, 42, 42, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 42, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 120, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 119, 42, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 119, 42, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 42, 42, 4, 90, 100, { 1050 }, {}, {} },
    { TONE, SIN, 0, 0, 119, 42, 4, 90, 100, { 1050 }, {}, {} } };
static const Part CONTROL_VISIT[] = {
    { TONE, SQ, 0, 0, 150, 70, 4, 60, 100, { 460, 450 }, {}, { 0, 0, 0, 60 } },
    { TONE, SQ, 0, 0, 210, 0, 4, 60, 100, { 460, 450 }, {}, { 0, 0, 0, 60 } } };
static const Part CONTROL_THROW[] = {
    { AIR, 0, 0, 0, 620, 0, 60, 70, 100, { 500, 3000 }, {}, { 0.8f } } };
static const Part CONTROL_LAND[] = {
    { BELL, 0, 0, 0, 320, 0, 2, 0, 100, { 410 }, {}, { 2.76f, 2.5f, 120 } },
    { AIR, 0, WITH, 0, 30, 0, 1, 60, 100, { 1300 }, {}, { 1 } } };
static const Part CONTROL_PLUG[] = {
    { AIR, 0, 0, 0, 14, 40, 1, 60, 100, { 2000 }, {}, { 2 } },
    { TONE, TRI, COS, 0, 420, 0, 80, 60, 100, { 240, 480 }, {}, {} } };
static const Part CONTROL_UNPLUG[] = {
    { TONE, SIN, 0, 0, 240, 0, 2, 40, 100, { 2600, 180 }, {}, {} },
    { AIR, 0, 0, -20, 30, 0, 1, 60, 40, { 3500 }, {}, { 1 } } };
static const Part CONTROL_FIX[] = {
    { TONE, SIN, 0, 0, 55, 40, 4, 60, 100, { 1100 }, {}, {} },
    { TONE, SIN, 0, 0, 55, 40, 4, 60, 100, { 1100 }, {}, {} },
    { TONE, SIN, COS, 0, 170, 0, 4, 60, 100, { 1650 }, {}, {} } };
static const Part CONTROL_LOST[] = {
    { AIR, 0, COS, 0, 420, 0, 4, 60, 100, { 2600, 1200 }, {}, { 0.6f, 23 } } };

static const Recipe SETS[SET_CLASSIC][EV_COUNT] = {
    {   // SQUACHY TALKS
        { SND(TALK_TRACKER), 0, 0, 0, 2.363f, "HUH?" },
        { SND(TALK_CAMERA), 0, 0, 0, 1.085f, "OOH, LOOK" },
        { SND(TALK_POLICE), 0, 0, 0, 0.983f, "PSST! HEY!" },
        { SND(TALK_DRONE), 120, 0.25f, 0.25f, 1.035f, "WHOA" },
        { SND(TALK_HACKER), 0, 0, 0, 2.502f, "HEH HEH HEH" },
        { SND(TALK_OTHER), 0, 0, 0, 1.566f, "MMM" },
        { SND(TALK_WATCH), 170, 0.3f, 0.3f, 1.669f, "HEY! HEY!" },
        { SND(TALK_SQUAD), 0, 0, 0, 1.819f, "YO!" },
        { SND(TALK_LOW), 0, 0, 0, 1.808f, "BIG YAWN" },
        { SND(TALK_MSG), 0, 0, 0, 1.179f, "MM-HMM!" },
        { SND(TALK_VISIT), 0, 0, 0, 1.354f, "HI THERE" },
        { SND(TALK_THROW), 0, 0, 0, 1.313f, "WHEEE!" },
        { SND(TALK_LAND), 0, 0, 0, 1.607f, "OOF" },
        { SND(TALK_PLUG), 0, 0, 0, 1.822f, "AHHH" },
        { SND(TALK_UNPLUG), 0, 0, 0, 1.97f, "AWW" },
        { SND(TALK_FIX), 0, 0, 0, 1.313f, "WOO!" },
        { SND(TALK_LOST), 0, 0, 0, 1.781f, "UH-OH" },
    },
    {   // DEEP WOODS
        { SND(WOODS_TRACKER), 150, 0.25f, 0.3f, 1.281f, "TWO TREE KNOCKS" },
        { SND(WOODS_CAMERA), 210, 0.3f, 0.3f, 1.629f, "OWL" },
        { SND(WOODS_POLICE), 0, 0, 0, 2.311f, "THREE CROW CAWS" },
        { SND(WOODS_DRONE), 0, 0, 0, 1.46f, "FAT MOSQUITO" },
        { SND(WOODS_HACKER), 0, 0, 0, 3.187f, "RACCOON CHATTER" },
        { SND(WOODS_OTHER), 0, 0, 0, 0.628f, "ONE CRICKET" },
        { SND(WOODS_WATCH), 190, 0.38f, 0.45f, 1.201f, "BIGFOOT WHOOPS" },
        { SND(WOODS_SQUAD), 230, 0.45f, 0.6f, 1.058f, "ONE FAR WHOOP" },
        { SND(WOODS_LOW), 0, 0, 0, 3.404f, "OLD BULLFROG" },
        { SND(WOODS_MSG), 0, 0, 0, 0.613f, "TWO-NOTE BIRD" },
        { SND(WOODS_VISIT), 0, 0, 0, 1.332f, "LEAF STEPS" },
        { SND(WOODS_THROW), 0, 0, 0, 0.776f, "STARTLED BIRD" },
        { SND(WOODS_LAND), 0, 0, 0, 0.824f, "INTO THE BUSHES" },
        { SND(WOODS_PLUG), 0, 0, 0, 0.845f, "CAMPFIRE" },
        { SND(WOODS_UNPLUG), 0, 0, 0, 0.775f, "BLOWN OUT" },
        { SND(WOODS_FIX), 0, 0, 0, 0.688f, "CHIRP UP" },
        { SND(WOODS_LOST), 0, 0, 0, 1.19f, "MOURNING DOVE" },
    },
    {   // LATE NIGHT
        { SND(NIGHT_TRACKER), 0, 0, 0, 1.362f, "TWO NOTES UP" },
        { SND(NIGHT_CAMERA), 0, 0, 0, 1.216f, "NOTES DOWN" },
        { SND(NIGHT_POLICE), 0, 0, 0, 1.764f, "LOW HIGH LOW" },
        { SND(NIGHT_DRONE), 0, 0, 0, 1.187f, "ROLLING FIVE" },
        { SND(NIGHT_HACKER), 0, 0, 0, 1.046f, "A CROOKED PAIR" },
        { SND(NIGHT_OTHER), 0, 0, 0, 1.062f, "ONE SOFT TAP" },
        { SND(NIGHT_WATCH), 240, 0.3f, 0.3f, 1.467f, "WARM CHORDS" },
        { SND(NIGHT_SQUAD), 0, 0, 0, 1.309f, "OPEN FIFTH" },
        { SND(NIGHT_LOW), 0, 0, 0, 1.264f, "SLOWING DOWN" },
        { SND(NIGHT_MSG), 0, 0, 0, 0.511f, "GLASS PAIR" },
        { SND(NIGHT_VISIT), 180, 0.3f, 0.3f, 0.564f, "FAR DOORBELL" },
        { SND(NIGHT_THROW), 0, 0, 0, 0.904f, "QUICK RUN UP" },
        { SND(NIGHT_LAND), 0, 0, 0, 0.838f, "MARIMBA THUD" },
        { SND(NIGHT_PLUG), 200, 0.3f, 0.3f, 1.068f, "SUNRISE" },
        { SND(NIGHT_UNPLUG), 200, 0.3f, 0.3f, 1.133f, "SUNSET" },
        { SND(NIGHT_FIX), 0, 0, 0, 1.534f, "SETTLED" },
        { SND(NIGHT_LOST), 0, 0, 0, 1.152f, "UNSETTLED" },
    },
    {   // SATURDAY TOONS
        { SND(TOON_TRACKER), 0, 0, 0, 1.263f, "BOING" },
        { SND(TOON_CAMERA), 0, 0, 0, 1.005f, "SNAP, TING!" },
        { SND(TOON_POLICE), 0, 0, 0, 0.607f, "COACH'S WHISTLE" },
        { SND(TOON_DRONE), 0, 0, 0, 0.62f, "SLIDE WHISTLE" },
        { SND(TOON_HACKER), 0, 0, 0, 1.978f, "TIPTOES" },
        { SND(TOON_OTHER), 0, 0, 0, 0.674f, "BUBBLE" },
        { SND(TOON_WATCH), 0, 0, 0, 1.441f, "AWOOGA!" },
        { SND(TOON_SQUAD), 0, 0, 0, 0.906f, "BUGLE" },
        { SND(TOON_LOW), 0, 0, 0, 1.779f, "SAD TROMBONE" },
        { SND(TOON_MSG), 0, 0, 0, 1.75f, "YOO-HOO!" },
        { SND(TOON_VISIT), 0, 0, 0, 1.944f, "THREE KNOCKS" },
        { SND(TOON_THROW), 0, 0, 0, 0.632f, "WHOOSH UP" },
        { SND(TOON_LAND), 0, 0, 0, 1.076f, "SPLAT, WOBBLE" },
        { SND(TOON_PLUG), 0, 0, 0, 1.019f, "GULP" },
        { SND(TOON_UNPLUG), 0, 0, 0, 1.322f, "BALLOON LEAK" },
        { SND(TOON_FIX), 0, 0, 0, 0.628f, "TA-DA!" },
        { SND(TOON_LOST), 110, 0.3f, 0.3f, 0.62f, "DOWN THE WELL" },
    },
    {   // CONTROL ROOM
        { SND(CONTROL_TRACKER), 260, 0.35f, 0.4f, 1.087f, "SONAR PING" },
        { SND(CONTROL_CAMERA), 0, 0, 0, 1.333f, "SHUTTER, WIND ON" },
        { SND(CONTROL_POLICE), 0, 0, 0, 0.707f, "TEN-FOUR" },
        { SND(CONTROL_DRONE), 0, 0, 0, 0.626f, "RADAR SWEEP" },
        { SND(CONTROL_HACKER), 0, 0, 0, 0.63f, "MODEM BURST" },
        { SND(CONTROL_OTHER), 0, 0, 0, 1.329f, "TELETYPE" },
        { SND(CONTROL_WATCH), 190, 0.35f, 0.35f, 1.179f, "CLOSING PINGS" },
        { SND(CONTROL_SQUAD), 0, 0, 0, 0.731f, "RADIO CHECK" },
        { SND(CONTROL_LOW), 0, 0, 0, 2.897f, "GENERATOR DYING" },
        { SND(CONTROL_MSG), 0, 0, 0, 0.532f, "MORSE S Q" },
        { SND(CONTROL_VISIT), 0, 0, 0, 1.386f, "DOOR BUZZER" },
        { SND(CONTROL_THROW), 0, 0, 0, 0.696f, "LIFT-OFF" },
        { SND(CONTROL_LAND), 0, 0, 0, 1.043f, "HATCH CLUNK" },
        { SND(CONTROL_PLUG), 0, 0, 0, 1.126f, "RELAY AND HUM" },
        { SND(CONTROL_UNPLUG), 0, 0, 0, 0.677f, "TV OFF" },
        { SND(CONTROL_FIX), 0, 0, 0, 0.643f, "LOCKED ON" },
        { SND(CONTROL_LOST), 0, 0, 0, 0.895f, "STATIC" },
    },
};
