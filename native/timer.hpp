#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace talktle {
constexpr int width = 120, height = 135, last = 80, columns = 9;
constexpr int periods[] = {20, 300, 600, 1200, 1800, 2700, 3600};
constexpr int opacity[] = {100, 80, 60, 40};

struct Settings {
    int seconds = 1200, alpha = 100;
    bool top = true, pass = false;

    // Only accept the compact record written by Talktle (including Electron).
    void load(FILE *file) {
        if (!file)
            return;
        char data[256] = {};
        auto n = fread(data, 1, sizeof(data) - 1, file);
        fclose(file);
        if (!n || data[n - 1] != '}')
            return;
        auto has = [&](const char *key, const char *value) {
            char token[64];
            int len = snprintf(token, sizeof token, "\"%s\":%s", key, value);
            const char *match = strstr(data, token);
            return match && (match[len] == ',' || match[len] == '}');
        };
        for (int s : periods) {
            char num[10];
            snprintf(num, sizeof num, "%d", s);
            if (has("seconds", num))
                seconds = s;
        }
        if (has("opacity", "0.8"))
            alpha = 80;
        if (has("opacity", "0.6"))
            alpha = 60;
        if (has("opacity", "0.4"))
            alpha = 40;
        top = !has("top", "false");
        pass = has("pass", "true");
    }
    bool save(FILE *file) const {
        if (!file)
            return false;
        int result = fprintf(file, "{\"seconds\":%d,\"top\":%s,\"pass\":%s,\"opacity\":%s}",
                             seconds, top ? "true" : "false", pass ? "true" : "false",
                             alpha == 40   ? "0.4"
                             : alpha == 60 ? "0.6"
                             : alpha == 80 ? "0.8"
                                           : "1");
        return fclose(file) == 0 && result > 0;
    }
};

using Ms = std::int64_t;
struct Frame {
    int index, delay;
};
struct Timer {
    Ms start = 0;
    int retreat = 0;

    void reset(Ms now, int visible) {
        start = now;
        retreat = visible;
    }
    Frame next(Ms now, const Settings &cfg) {
        const int duration = cfg.seconds * 1000;
        Ms elapsed = std::max<Ms>(0, now - start);
        if (cfg.pass && elapsed >= duration + 7000) {
            reset(now, last);
            elapsed = 0;
        }
        if (retreat && elapsed < 280) {
            const int remaining = 280 - int(elapsed);
            return {retreat * remaining * remaining / (280 * 280), 35};
        }
        retreat = 0;
        if (elapsed >= duration)
            return {last, cfg.pass ? int(duration + 7000 - elapsed) : 0};
        int index = int(elapsed * last / duration);
        return {index, int((index + 1) * duration / last - elapsed)};
    }
};
} // namespace talktle
