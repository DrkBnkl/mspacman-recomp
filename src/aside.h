// Ruft Routinen des Spiels nebenher auf, ohne dass fuer das Spiel Zeit vergeht: keine Unterbrechungen, kein
// Weiterlaufen der Geraete, danach alle Register wie vorher. Um den Speicher kuemmert sich der Aufrufer.
#pragma once

#include <cstdint>
#include <functional>
#include <utility>

#include "dream/runtime/mem/dc_memory.h"
#include "dream/runtime/sh4/abi.h"

namespace mspacman {

class Aside final : public dream::sh4::Hooks {
public:
    struct Stuck {};  // haengt oder wartet auf etwas, das nebenher nicht kommt

    Aside(dream::sh4::Ctx& c, dream::mem::DcMemory& memory)
        : ctx_(c), memory_(memory), saved_(c), hooks_(dream::sh4::hooks()), device_(std::exchange(memory.on_device_access, nullptr)) {
        dream::sh4::set_hooks(this);
        limit_ = c.next_event = c.cycles + kLimit;
    }
    ~Aside() override {
        dream::sh4::set_hooks(hooks_);
        memory_.on_device_access = std::move(device_);
        ctx_ = saved_;
    }
    Aside(const Aside&) = delete;
    Aside& operator=(const Aside&) = delete;

    std::uint32_t operator()(std::uint32_t at, std::uint32_t r4 = 0, std::uint32_t r5 = 0, std::uint32_t r6 = 0) {
        ctx_.r[4] = r4, ctx_.r[5] = r5, ctx_.r[6] = r6;
        back_ = ctx_.pr;
        dream::sh4::run_guest(ctx_, memory_, at);  // manche kehren ueber mehrere Ebenen zurueck
        if (stuck_)
            throw Stuck{};
        return ctx_.r[0];
    }

    // Aendert das Spiel seine Unterbrechungsmaske, fragt die Engine sofort nach, ob etwas ansteht. Hier nie.
    void on_poll(dream::sh4::Ctx& c, dream::Memory& m) override {
        if (c.cycles >= limit_)
            stop(c, m);
        c.next_event = limit_;
    }
    void on_trapa(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t) override { stop(c, m); }
    void on_rte(dream::sh4::Ctx& c, dream::Memory& m) override { stop(c, m); }
    void on_untranslated(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t) override { stop(c, m); }
    void on_resume(dream::sh4::Ctx& c, dream::Memory& m, std::uint32_t) override { stop(c, m); }
    bool in_exception_frame() const noexcept override { return false; }

private:
    // Eine Ausnahme kaeme nicht durch den beim Start uebersetzten Code. Darum der Weg, den die Engine auch fuer
    // Ruecksprunge ueber mehrere Ebenen geht: direkt dorthin, wo der Aufruf herkam.
    [[noreturn]] void stop(dream::sh4::Ctx& c, dream::Memory& m) {
        stuck_ = true;
        c.next_event = ~std::uint64_t{0};
        dream::sh4::nonlocal_return(c, m, back_);
    }

    static constexpr std::uint64_t kLimit = 20'000'000;  // Takte, ein Zehntel einer Sekunde der Konsole
    dream::sh4::Ctx& ctx_;
    dream::mem::DcMemory& memory_;
    const dream::sh4::Ctx saved_;
    dream::sh4::Hooks* hooks_;
    std::function<void()> device_;
    std::uint64_t limit_ = 0;
    std::uint32_t back_ = 0;
    bool stuck_ = false;
};

}  // namespace mspacman
