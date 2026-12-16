#pragma once
#include <stdint.h>

namespace lightshow {

typedef uint64_t Mask;

static const Mask all = (Mask(1) << 34) - 1;
static const Mask exterior = (Mask(1) << 27) - 1;
static const Mask interior = all ^ exterior;

struct State {
    bool parked = false;
    bool fresh = false;
    bool connected = false;
    bool audio = false;
};

class Core {
    Mask supported_ = 0;
    Mask active_ = 0;
    unsigned mode_ = 0;
    unsigned step_ = 0;
    bool running_ = false;
    uint64_t last_ = 0;
    uint64_t observed_ = 0;

public:
    void capabilities(Mask m) {
        stop();
        supported_ = m & all;
    }

    void stop() {
        running_ = false;
        active_ = 0;
        step_ = 0;
    }

    bool start(unsigned mode, State s, uint64_t now) {
        stop();

        if (mode >= 10 || !s.connected ||
            !s.fresh || !s.parked || !s.audio)
            return false;

        mode_ = mode;
        last_ = observed_ = now;
        running_ = true;
        return true;
    }

    Mask tick(State s, uint64_t now, bool beat) {
        if (!running_ || !s.connected ||
            !s.fresh || !s.parked || !s.audio ||
            now < observed_ || now - last_ > 3500) {
            stop();
            return 0;
        }

        observed_ = now;

        if (beat) {
            last_ = now;

            Mask scope = mode_ < 5 ? exterior :
                         mode_ < 9 ? all : interior;

            Mask pattern = 0;

            for (unsigned i = 0; i < 34; ++i) {
                if ((i + step_ + mode_) %
                    (2 + mode_ % 4) == 0)
                    pattern |= Mask(1) << i;
            }

            active_ = pattern & scope & supported_;
            ++step_;
        } else if (now - last_ > 250) {
            active_ = 0;
        }

        return active_;
    }

    bool running() const {
        return running_;
    }
};

}
