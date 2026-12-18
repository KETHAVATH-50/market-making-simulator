#include "strategy.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
using namespace mm;

struct Files {
    std::ofstream runs{"results/runs.csv"}, path{"results/path.csv"}, fills{"results/fills.csv"},
                  snapshots{"results/quotes.csv"};
    Files() {
        if (!runs || !path || !fills || !snapshots) throw std::runtime_error("create results/ first");
        runs << "regime,seed,policy,lag,steps,limit,fee_ct,equity_ct,volume,mean_abs_position,"
                "max_abs_position,drawdown_ct,active_events,filled_events,markout_sum,markout_count\n";
        path << "regime,seed,policy,lag,step,ref,position,cash_ct,equity_ct,bid,ask,taker_buy,size\n";
        fills << "regime,seed,policy,lag,step,side,price,qty,maker,taker\n";
        snapshots << "step,bid,bid_qty,ask,ask_qty\n";
        runs << std::setprecision(12);
    }
};
struct Quote { Id id=0; Price price=0; };

void simulate(const std::vector<Event>& events, Regime regime, unsigned seed,
              bool skew, int lag, const Config& cfg, Files& files) {
    FlatBook book({Id(5*cfg.steps+1),8});
    Id sequence = 0;
    Account acct;
    std::array<Quote,2> quotes{};
    std::vector<Targets> decisions;
    Money peak=0, drawdown=0, exposure=0, markout=0;
    int worst=0, active=0, filled=0, marks=0;
    const std::string key = std::string(name(regime)) + "," + std::to_string(seed)
                            + (skew ? ",inventory," : ",fixed,") + std::to_string(lag) + ",";
    auto post = [&](Side side, Price price, int qty) {
        auto r = book.apply({Action::Limit,++sequence,side,price,qty});
        if (r.resting != qty) throw std::logic_error("unexpected cross or rejected post");
        return sequence;
    };
    for (int t=0; t<cfg.steps; ++t) {
        auto ref = events[t].ref;
        decisions.push_back(decide(ref,acct.position,skew));
        auto target = guard(t<lag ? Targets{} : decisions[t-lag],acct.position,ref,cfg.limit);
        // Cancel both changed quotes before inserting either new quote.
        for (int i=0; i<2; ++i) {
            if (quotes[i].id && quotes[i].price != target[i]) {
                if (book.apply({Action::Cancel,quotes[i].id}).error != Error::None)
                    throw std::logic_error("lost strategy order");
                quotes[i]={};
            }
        }
        Id bg_bid=post(Side::Buy,ref-2,2), bg_ask=post(Side::Sell,ref+2,2);
        for (int i=0; i<2; ++i) {
            if (target[i] && !quotes[i].id)
                quotes[i]={post(i ? Side::Sell : Side::Buy,target[i],1),target[i]};
        }
        if (quotes[0].id || quotes[1].id) ++active;
        if (seed==100 && regime==Regime::Balanced && skew && !lag) {
            const auto b=book.top(Side::Buy), a=book.top(Side::Sell);
            files.snapshots << t << ',' << b.price << ',' << b.qty << ',' << a.price << ',' << a.qty << '\n';
        }
        // Reveal the aggressor only after the quotes are committed.
        const auto taker = events[t].taker;
        const int i = taker==Side::Buy ? 1 : 0;
        auto result = book.apply({Action::Market,++sequence,taker,0,events[t].qty},[&](Fill f) {
            if (f.maker != quotes[i].id) return;
            acct.fill(other(taker),f.price,f.qty,cfg);
            ++filled;
            if (t+5<cfg.steps) {
                const int sign = i==0 ? 1 : -1;
                markout += sign*(events[t+5].ref-f.price);
                ++marks;
            }
            if (seed==100) files.fills << key << t << ',' << (i ? "SELL" : "BUY") << ','
                << f.price << ',' << f.qty << ',' << f.maker << ',' << f.taker << '\n';
            quotes[i]={};
        });
        if (result.error != Error::None) throw std::logic_error("aggressor rejected");
        book.apply({Action::Cancel,bg_bid}); // unknown means fully consumed
        book.apply({Action::Cancel,bg_ask});
        const auto equity = acct.equity(ref);
        peak=std::max(peak,equity);
        drawdown=std::max(drawdown,peak-equity);
        worst=std::max(worst,std::abs(acct.position));
        exposure+=std::abs(acct.position);
        if (seed==100) files.path << key << t << ',' << ref << ',' << acct.position << ','
            << acct.cash << ',' << equity << ',' << target[0] << ',' << target[1] << ','
            << (taker==Side::Buy) << ',' << events[t].qty << '\n';
    }
    files.runs << key << cfg.steps << ',' << cfg.limit << ',' << cfg.fee << ','
        << acct.equity(events.back().ref) << ',' << acct.volume << ',' << double(exposure)/cfg.steps
        << ',' << worst << ',' << drawdown << ',' << active << ',' << filled << ','
        << markout << ',' << marks << '\n';
}

int main(int argc, char** argv) {
    try {
        Config cfg;
        for (int i=1; i<argc; i+=2) {
            if (i+1==argc) throw std::invalid_argument("option needs an integer");
            const std::string arg=argv[i], value=argv[i+1];
            std::size_t pos=0;
            int n=std::stoi(value,&pos);
            if (pos!=value.size()) throw std::invalid_argument("expected an integer");
            if (arg=="--steps") cfg.steps=n;
            else if (arg=="--seeds") cfg.seeds=n;
            else if (arg=="--limit") cfg.limit=n;
            else if (arg=="--fee") cfg.fee=n;
            else if (arg=="--lag") cfg.lag=n;
            else throw std::invalid_argument("unknown option "+arg);
        }
        if (cfg.steps<10 || cfg.steps>9000 || cfg.seeds<1 || cfg.seeds>500
            || cfg.limit<1 || cfg.limit>1000 || cfg.fee<0 || cfg.fee>100000
            || cfg.lag<1 || cfg.lag>=cfg.steps) throw std::invalid_argument("parameter outside README range");
        Files files;
        for (auto regime : {Regime::Balanced,Regime::Falling,Regime::Volatile}) {
            for (unsigned seed=100; seed<100u+unsigned(cfg.seeds); ++seed) {
                const auto events = scenario(seed,regime,cfg.steps);
                for (int lag : {0,cfg.lag})
                    for (bool skew : {false,true})
                        simulate(events,regime,seed,skew,lag,cfg,files);
            }
        }
        if (!files.path.flush() || !files.fills.flush() || !files.runs.flush() || !files.snapshots.flush())
            throw std::runtime_error("could not write output");
        std::cout << 12*cfg.seeds << " simulation runs complete. Seed 100 logged in detail.\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
