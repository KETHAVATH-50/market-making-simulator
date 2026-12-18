#pragma once
#include "book.hpp"
#include <array>
#include <cstdlib>
#include <random>

namespace mm {
using namespace lob;
using Money = std::int64_t; // hundredths of a tick
struct Config {
    int steps = 1000, seeds = 20, limit = 12, fee = 2, lag = 3;
};
struct Account {
    int position = 0, volume = 0;
    Money cash = 0;
    void fill(Side s, Price p, int qty, const Config& cfg) {
        const int signed_qty = s == Side::Buy ? qty : -qty;
        if (std::abs(position+signed_qty) > cfg.limit) throw std::logic_error("risk limit");
        position += signed_qty;
        volume += qty;
        cash -= Money(signed_qty)*p*100 + Money(qty)*cfg.fee;
    }
    Money equity(Price ref) const { return cash + Money(position)*ref*100; }
};
struct Event { Price ref; int qty; Side taker; };
enum class Regime { Balanced, Falling, Volatile };
inline const char* name(Regime r) {
    if (r == Regime::Balanced) return "balanced";
    return r == Regime::Falling ? "falling" : "volatile";
}
inline std::vector<Event> scenario(unsigned seed, Regime regime, int n) {
    std::mt19937 rng(seed);
    Price ref = 30000;
    std::vector<Event> path;
    for (int t=0; t<n; ++t) {
        int draw = int(rng()%100);
        if (regime == Regime::Volatile) ref += draw<35 ? 3 : (draw<70 ? -3 : 0);
        else if (draw<15) ++ref;
        else if (draw<(regime == Regime::Falling ? 42 : 30)) --ref;
        auto side = rng()%100 < (regime==Regime::Falling ? 36u : 50u) ? Side::Buy : Side::Sell;
        path.push_back({ref,1+int(rng()%4),side});
    }
    return path;
}
// Only the current observable reference and pre-trade position enter this policy.
using Targets = std::array<Price,2>;
inline Targets decide(Price ref, int position, bool skew) {
    int shift = skew ? std::clamp(position/4,-1,1) : 0;
    return {ref-2-shift,ref+2-shift};
}
inline Targets guard(Targets target, int position, Price ref, int limit) {
    // An exchange-side guard enforces risk and post-only rules when a quote arrives.
    if (position>=limit || target[0]>=ref+2) target[0]=0;
    if (position<=-limit || target[1]<=ref-2) target[1]=0;
    return target;
}
}
