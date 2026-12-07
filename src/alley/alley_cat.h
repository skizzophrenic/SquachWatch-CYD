#pragma once
#include <cstdint>
#include "alley_physics.h"
#include "developer_layout.h"

class TFT_eSPI;

class AlleyCat {
public:
    enum class Reaction { None, Boop, Pet, Land, Chirp, Swat, BoxMove, Sleep, Ambient, Alert,
                          ShelfClunk, Mew };
    enum class BoxState { Empty, Peeking, Hidden, Sleeping, Swatting, Flipping,
                          Inverted, Shuffling, Checking };
    void reset(uint32_t now);
    void cancelTouch(uint32_t now);
    void pause(uint32_t now);
    void resume(uint32_t now);
    void draw(TFT_eSPI& canvas, uint32_t now, int ceiling, int floor, bool perchAllowed = true);
    void drawBehind(TFT_eSPI& canvas, uint32_t now, int ceiling, int floor, bool perchAllowed);
    bool touch(bool down, int x, int y, uint32_t now, Reaction& reaction);
    void notice(uint32_t now);
    void routeAwayFromSquachy(uint32_t now);
    void returnFromShop(uint32_t now);
    Reaction takeSound() { const auto sound = sound_; sound_ = Reaction::None; return sound; }
    bool takeShelfKnock() { const bool pending = shelfKnockPending_; shelfKnockPending_ = false; return pending; }
    int x() const { return cat_.x; }
    int y() const { return cat_.y; }
#if defined(SQUACH_SIM)
    void debugCatHitRect(int& left, int& top, int& right, int& bottom) const {
        left = catHit_.left; top = catHit_.top; right = catHit_.right; bottom = catHit_.bottom;
    }
    void debugBoxHitRect(int& left, int& top, int& right, int& bottom) const {
        left = boxHit_.left; top = boxHit_.top; right = boxHit_.right; bottom = boxHit_.bottom;
    }
    void debugCatSpriteRect(int& left, int& top, int& right, int& bottom) const {
        left = catSprite_.left; top = catSprite_.top; right = catSprite_.right; bottom = catSprite_.bottom;
    }
    void debugBoxSpriteRect(int& left, int& top, int& right, int& bottom) const {
        left = boxSprite_.left; top = boxSprite_.top; right = boxSprite_.right; bottom = boxSprite_.bottom;
    }
    void debugPlace(int catX, int catY, int boxX, int boxY, uint32_t now, int floor = 188, int verticalOffset = 0);
    int debugVisualSize() const { return visualSize_; }
    int debugGroundY() const { return groundY_; }
    int debugSupport() const { return sceneSpot_; }
    bool debugInFlight() const { return airborne(); }
    bool debugBehind() const { return preparedBehind_; }
    bool debugBoxEntering() const { return pose_ == Pose::BoxEnter || pose_ == Pose::DuckUnderBox; }
    bool debugBoxOccupied() const { return box_.occupied; }
    int debugBoxX() const { return box_.x; }
    int debugBoxFoot() const { return boxFoot(); }
    int debugBoxDepth() const { return box_.depth; }
#endif
    bool tapEnvironment(int x, int y, uint32_t now);
    bool requestEnvironment(int spot, uint32_t now);
    bool requestGround(int x, int y, uint32_t now);
    bool requestShopEntry(int dumpsterSpot, int panelX, int panelY, uint32_t now);
    bool requestShopExit(int doorX, uint32_t now);
    void cancelShopTransition(uint32_t now);
    bool takeShopEntry() { const bool pending = shopEntryPending_; shopEntryPending_ = false; return pending; }
    bool takeShopExit() { const bool pending = shopExitPending_; shopExitPending_ = false; return pending; }
    bool shelfBoxHit(int x, int y) const;
    bool foregroundHit(int x, int y) const { return !preparedBehind_ && catHit_.contains(x, y); }
    BoxState boxState() const { return box_.state; }

private:
    enum class Pose { Sit, Turn, Walk, Run, Jump, Fall, Flight, DuckUnderBox, Crawl, BoxEnter, Land, Explore, Investigate, Platform, ShelfWalk, Knock, Curl, Sleep, Wake, Groom,
                      Inspect, Pounce, Boop, Pet, Carry, Attached, Concealed };
    enum class Facing { Front, Right, Rear, Left };
    enum class Target { Ground, Box, Crown, Hand, Platform, Environment, ShopEntry, ShopExit };
    enum class ShopRoute { None, Enter, Exit };
    enum class Contact { None, Cat, Box };
    struct Point { int x = 0, y = 0; };
    struct Hit {
        int left = 0, top = 0, right = 0, bottom = 0;
        bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
    };
    struct Box {
        BoxState state = BoxState::Empty;
        int x = AlleyLayout::BoxStartX, from = AlleyLayout::BoxStartX, to = AlleyLayout::BoxStartX;
        int lift = 0, depth = 0, support = -1;
        bool inverted = false, occupied = false;
        uint8_t swat = 0;
        uint32_t start = 0, duration = 0;
    };

    void enter(Pose pose, uint32_t now, uint32_t duration, const char* line = nullptr);
    void setBox(BoxState state, uint32_t now, uint32_t duration = 0);
    void turnTo(Facing facing, uint32_t now);
    void queueLine(const char* line, uint32_t now);
    void walkTo(int x, uint32_t now, Target target, bool run = false, int depthY = -1);
    void startWalk(uint32_t now);
    void approachEnvironment(int spot, uint32_t now);
    void arriveEnvironment(int spot, uint32_t now);
    void inspectBox(uint32_t now);
    void startBoxApproach(uint32_t now);
    void leaveSupport(uint32_t now);
    void dropShelfBox(uint32_t now);
    void placeBox(uint32_t now);
    int boxSupportSpot() const { return box_.support; }
    int boxSizeAt(int base, int feet, int support) const;
    int sizeOnPlatform(int spot, int size) const;
    int platformX(int spot, int x, int size) const;
    int nearGround() const;
    bool movesBehindSquachy(int targetX) const;
    bool airborne() const;
    bool moving() const;
    void leap(Point destination, uint32_t now, Target target, bool falling = false);
    int boxGround() const { return floor_ - box_.depth; }
    int boxFoot() const { return boxGround() - box_.lift; }
    int boxDepthY() const;
    void throwCat(uint32_t now, float vx = 0, float vy = 0);
    void leaveBox(uint32_t now);
    void flipBox(uint32_t now);
    void advanceBox(uint32_t now);
    void advanceCat(uint32_t now);
    void tapBox(uint32_t now);
    void shuffle(uint32_t now);
    unsigned animationId() const;
    int catFrame(uint32_t now) const;
    int boxFrame(uint32_t now) const;
    int clampCat(int x) const;
    int clampBox(int x) const;
    Point socket(Target target) const;
    bool fits(Target target) const;
    static Hit paint(TFT_eSPI& t, int frame, Point feet, int size, bool mirror = false);
    void prepare(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool perchAllowed);
    void refreshAnchors(bool perchAllowed);
    void paintBox(TFT_eSPI& t, uint32_t now);
    void paintCat(TFT_eSPI& t, uint32_t now);
    void drawSpeech(TFT_eSPI& t, uint32_t now);

    Box box_{};
    AlleyMotion::Flick flick_{};
    AlleyMotion::Flight flight_{};
    Reaction sound_ = Reaction::None;
    int boxGrabX_ = 0, boxGrabY_ = 0, visualSize_ = 36, depthScale_ = 100;
    bool boxDragging_ = false, emerging_ = false;
    int boxDropOffset_ = 0;
    bool shelfBoxFall_ = false;
    bool shelfBoxSwipe_ = false, shelfBoxTapPending_ = false;
    uint32_t boxDropStarted_ = 0;
    uint32_t boxTapAt_ = 0, sceneTalkAt_ = 0, preparedAt_ = 0;
    bool sceneSeen_ = false, preparedBehind_ = false, preparedBoxBehind_ = false;
    bool groundRequestPending_ = false;
    bool shopEntryPending_ = false, shopExitPending_ = false;
    ShopRoute shopRoute_ = ShopRoute::None;
    int shopPanelX_ = 0, shopPanelY_ = 0, shopDoorX_ = 0;
    int queuedGroundX_ = 0, queuedGroundY_ = 0;
    int sceneSpot_ = -1, queuedSceneSpot_ = -1, routeSpot_ = -1;
    int groundY_ = 190, fromGroundY_ = 190, toGroundY_ = 190, jumpFromSize_ = 36;
    int boxApproachX_ = 0, boxApproachY_ = 0;
    bool onBoxTop_ = false, behindWalk_ = false, startPending_ = true, prepared_ = false;
    const char* sceneLine_ = nullptr;
    Pose pose_ = Pose::Sit;
    Facing facing_ = Facing::Front, facingTo_ = Facing::Front;
    Target target_ = Target::Ground;
    Contact contact_ = Contact::None;
    Point cat_{AlleyLayout::CatStartX, AlleyLayout::CatStartY}, from_{}, to_{}, crown_{}, hand_{}, pressAt_{}, grab_{};
    Hit catHit_{}, boxHit_{}, catSprite_{}, boxSprite_{};
    int width_ = 320, floor_ = 190, ceiling_ = 50, catSize_ = 36, boxSize_ = 44;
#if defined(SQUACH_SIM)
    int debugVerticalOffset_ = 0;
    bool debugPlacement_ = false;
#endif
    bool down_ = false, gestureDone_ = false, moved_ = false, anchorReady_ = false;
    bool allowCrown_ = false, run_ = false, boxRequested_ = false, snakePending_ = false;
    bool lineStarted_ = false, walkingAfterTurn_ = false, paused_ = false, catBehindBox_ = false;
    bool shelfKnockPending_ = false;
    uint32_t pausedAt_ = 0;
    uint32_t at_ = 0, duration_ = 0, pressedAt_ = 0, lineAt_ = 0, lastLine_ = 0, snakeAt_ = 0;
    const char* line_ = nullptr;
    const char* lastPhrase_ = nullptr;
    int lastChoice_ = -1;
    // SquachWatch: her words are read off the card (AlleyBg::line), so each
    // spoken line is copied here and kept as long as it is shown.
    const char* pick(uint8_t group);
    const char* sceneSay(const char* line);
    void holdLine(const char* line);
    char picked_[48] = {}, lineText_[48] = {}, sceneText_[48] = {};
    uint8_t lastGroup_ = 0xFF, lastPick_ = 0xFF;
};
