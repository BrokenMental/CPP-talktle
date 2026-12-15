#include "timer.hpp"
#include <cassert>
using namespace talktle;
int main() {
    Settings cfg;
    Timer timer;
    assert(timer.next(0, cfg).delay == 15000);
    for (int period : periods) {
        cfg.seconds = period;
        for (int i = 0; i <= last; ++i) {
            Ms time = i * period * 1000 / last;
            auto frame = timer.next(time, cfg);
            assert(frame.index == i);
            assert(frame.delay == (i == last ? 0 : period * 1000 / last));
        }
    }
    cfg.seconds = 20;
    assert(timer.next(20000, cfg).delay == 0);
    cfg.pass = true;
    assert(timer.next(26999, cfg).delay == 1);
    assert(timer.next(27000, cfg).index == last);
    assert(timer.next(27140, cfg).index == 20);
    // 280 ms into a 20 s cycle, the first 250 ms frame has elapsed.
    assert(timer.next(27280, cfg).index == 1);
    assert(timer.next(27280, cfg).delay == 220);
    timer.reset(30000, 40);
    assert(timer.next(30140, cfg).index == 10);
    assert(timer.next(50000, cfg).index == last);
    cfg.alpha = 60;
    cfg.top = false;
    assert(cfg.save(fopen(".build/test-settings.json", "wb")));
    Settings loaded;
    loaded.load(fopen(".build/test-settings.json", "rb"));
    assert(!loaded.top && loaded.pass && loaded.seconds == 20 && loaded.alpha == 60);
    puts("Native timer and settings OK");
}
