#include "strategy.hpp"
#include <cassert>
#include <iostream>
using namespace mm;
int main() {
    Config c;
    Account a;
    a.fill(Side::Buy,99,1,c);
    assert(a.position==1 && a.cash==-9902 && a.equity(100)==98);
    a.fill(Side::Sell,101,1,c);
    assert(!a.position && a.cash==196 && a.volume==2);
    assert((decide(100,4,true)==Targets{97,101}));
    assert((decide(100,-4,true)==Targets{99,103}));
    assert((decide(100,12,false)==Targets{98,102}));
    assert(guard({98,102},12,100,12)[0]==0);
    assert(guard({98,102},-12,100,12)[1]==0);
    assert(guard({102,106},0,100,12)[0]==0);
    bool rejected=false;
    try { a.fill(Side::Buy,100,13,c); } catch (const std::logic_error&) { rejected=true; }
    assert(rejected && a.position==0);
    std::cout << "Quotes, post-only guard, inventory limits and round trip passed.\n";
}
