#include <initializer_list>
#include "hunt_turn.h"
#include <cassert>
int main() {
  for (float z : {1.f, -1.f}) {
    HuntTurn turn;
    float a[3] = {0,0,z}, g[3] = {0,0,0.8f};
    unsigned t=1000;
    for (int i=0;i<100;i++) turn.feed(t+=10,a,g);
    assert(turn.ready() && turn.turnDegrees()==0);
    g[2] -= z*90;
    for (int i=0;i<100;i++) turn.feed(t+=10,a,g);
    g[2]=0.8f;
    turn.feed(t+=10,a,g);
    assert(turn.turnDegrees()==90);
    g[2]+=z*90;
    for (int i=0;i<200;i++) turn.feed(t+=10,a,g);
    g[2]=0.8f;
    turn.feed(t+=10,a,g);
    assert(turn.turnDegrees()==270);
    turn.feed(t+=500,a,g);
    assert(!turn.ready());
  }
}
