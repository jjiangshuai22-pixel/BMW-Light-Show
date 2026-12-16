// SPDX-License-Identifier: MPL-2.0
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "nbt/app/clock.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/log.hpp"
#include "nbt/ui/window.hpp"
#include "lightshow_core.hpp"

static const char* lamps[34] = {
    "左天使眼", "右天使眼",
    "左近光", "右近光",
    "左远光", "右远光",
    "左前雾灯", "右前雾灯",
    "左前转向", "右前转向",
    "左尾灯", "右尾灯",
    "左制动灯", "右制动灯",
    "高位制动灯",
    "左后转向", "右后转向",
    "左倒车灯", "右倒车灯",
    "后雾灯", "牌照灯",
    "左后视镜灯", "右后视镜灯",
    "左迎宾灯", "右迎宾灯",
    "左门把手灯", "右门把手灯",
    "左氛围灯", "右氛围灯",
    "左脚窝灯", "右脚窝灯",
    "前阅读灯", "后阅读灯", "顶灯"
};

static const char* presets[10] = {
    "车外灯光秀 01",
    "车外灯光秀 02",
    "车外灯光秀 03",
    "车外灯光秀 04",
    "车外灯光秀 05",
    "全车灯光秀 01",
    "全车灯光秀 02",
    "全车灯光秀 03",
    "全车灯光秀 04",
    "车内灯光秀"
};

static void apply_settings(
    const nbt::app::Lifecycle& lifecycle) {

    nbt::app::log_set_debug(
        !strcmp(
            lifecycle.settings().get(
                "debug_log", "off"),
            "on"));
}

int main(int argc, char** argv) {

    nbt::app::log_init("myapp");

    nbt::app::Lifecycle lifecycle;

    const int started =
        lifecycle.init(argc, argv);

    if (started != 0)
        return started;

    nbt::app::log_install_crash_handlers();

    apply_settings(lifecycle);

    nbt::ui::Window window;

    const nbt::ui::WindowConfig look = {
        "BMW Light Show",
        0,
        0,
        false,
        NULL,
        0
    };

    if (!window.open(lifecycle, look))
        return 1;

    nbt::ui::Page page;
    nbt::ui::ItemList<48> items;

    page.title = "宝马灯光秀大师";
    page.items = &items;
    page.hint = "屏幕模拟模式 - 不控制车辆";

    lightshow::Core core;

    core.capabilities(lightshow::all);

    // Simulation only.
    // No vehicle hardware commands.
    lightshow::State sim;

    sim.parked = true;
    sim.fresh = true;
    sim.connected = true;
    sim.audio = true;

    unsigned mode = 0;
    unsigned bpm = 120;

    uint64_t next = 0;
    uint64_t mask = 0;

    bool dirty = true;

    // Required SDK startup diagnostics.
    nbt::app::log_info(
        "ready, %dx%d, caps %s",
        window.width(),
        window.height(),
        lifecycle.bridge_caps());

    if (!lifecycle.send_ready()) {
        core.stop();
        window.close();
        lifecycle.close_fds();
        return 1;
    }

    while (!lifecycle.stopping()) {

        const uint64_t now =
            nbt::app::monotonic_ms();

        window.poll(now);

        for (nbt::ui::NavEvent e;
             window.next(now, &e);) {

            const nbt::ui::Action a =
                window.handle(page, e);

            if (a.kind ==
                    nbt::ui::Action::kQuit ||
                a.kind ==
                    nbt::ui::Action::kBack) {

                if (a.kind ==
                    nbt::ui::Action::kQuit) {

                    nbt::app::log_info(
                        "BACK held: closing");
                }

                core.stop();
                mask = 0;

                lifecycle.request_stop();

                break;
            }

            if (a.kind ==
                nbt::ui::Action::kChoose) {

                if (a.index == 0) {

                    if (core.running()) {

                        core.stop();
                        mask = 0;

                    } else {

                        core.start(mode, sim, now);
                        next = now;
                    }

                } else if (a.index == 1) {

                    bpm = bpm >= 300 ?
                          300 : bpm + 10;

                    next = now;

                } else if (a.index == 2) {

                    bpm = bpm <= 20 ?
                          20 : bpm - 10;

                    next = now;

                } else if (a.index >= 3 &&
                           a.index < 13) {

                    mode =
                        static_cast<unsigned>(
                            a.index - 3);

                    core.stop();
                    mask = 0;
                }

                dirty = true;
            }
        }

        if (lifecycle.stopping())
            break;

        const bool was_running =
            core.running();

        const bool beat =
            core.running() && now >= next;

        if (beat)
            next = now + 60000 / bpm;

        const uint64_t m =
            core.tick(sim, now, beat);

        if (m != mask ||
            was_running != core.running()) {

            mask = m;
            dirty = true;
        }

        if (dirty) {

            items.clear();

            items.add(
                core.running() ?
                "停止模拟" : "开始模拟",
                nbt::ui::kItemAction);

            char b[32];

            snprintf(
                b, sizeof(b),
                "%u BPM", bpm);

            items.add(
                "加快节拍",
                nbt::ui::kItemAction,
                b);

            items.add(
                "减慢节拍",
                nbt::ui::kItemAction,
                b);

            for (unsigned i = 0;
                 i < 10; ++i) {

                items.add(
                    presets[i],
                    nbt::ui::kItemEntry,
                    i == mode ?
                    "已选" : "");
            }

            for (unsigned i = 0;
                 i < 34; ++i) {

                const bool active =
                    (mask &
                    (uint64_t(1) << i)) != 0;

                items.add(
                    lamps[i],
                    nbt::ui::kItemEntry,
                    active ?
                    "模拟亮" : "模拟灭");
            }

            dirty = false;
        }

        bool changed = false;

        lifecycle.tick(
            now,
            core.running() ?
            "Preview running" :
            "Preview ready",
            &changed);

        if (changed)
            apply_settings(lifecycle);

        (void)
            lifecycle.consume_show_requested();

        window.show(page, now);

        window.wait(30);
    }

    core.stop();

    window.close();

    lifecycle.close_fds();

    return 0;
}
