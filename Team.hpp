#pragma once
#include "Players.hpp"
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <vector>

struct Modifiers { double ctrl=1, create=1, quality=1, solid=1, win=1, fatigue=1, foul=1, risk=1, counter=1, corner=1, trap=0; };

class TacticalStrategy {            // abstract strategy
public:
    virtual ~TacticalStrategy() = default;
    virtual void apply(Modifiers& m) const = 0;
};
#define STRATEGY(Name, body) class Name : public TacticalStrategy { public: void apply(Modifiers& m) const override { (void)m; body } };
STRATEGY(BalancedStrategy, )
STRATEGY(PossessionStrategy, m.ctrl*=1.18; m.create*=0.95; m.quality*=1.06;)
STRATEGY(CounterAttackStrategy, m.ctrl*=0.85; m.counter*=1.45;)
STRATEGY(WingPlayStrategy, m.create*=1.1; m.quality*=0.96; m.corner*=1.4;)
STRATEGY(DirectStrategy, m.ctrl*=0.9; m.create*=1.18; m.quality*=0.92;)
STRATEGY(HighPressStrategy, m.win*=1.18; m.fatigue*=1.3; m.foul*=1.2; m.risk*=1.12;)
STRATEGY(MidBlockStrategy, m.win*=1.05; m.fatigue*=0.95;)
STRATEGY(DefensiveStrategy, m.ctrl*=0.86; m.solid*=1.18; m.create*=0.88; m.fatigue*=0.85;)
STRATEGY(GegenpressStrategy, m.win*=1.25; m.fatigue*=1.4; m.foul*=1.25; m.risk*=1.15; m.counter*=1.15;)

struct Setting { const char* name; std::vector<std::string> options; int start; };
inline const std::vector<Setting> SETTINGS{
    {"Attack", {"Balanced","Possession","Counter-attacking","Wing play","Direct"}, 0},
    {"Defence", {"Balanced","High press","Mid-block","Low block","Gegenpress"}, 0},
    {"Mentality", {"Very defensive","Defensive","Balanced","Attacking","All-out attack"}, 2},
    {"Pressing", {"Very low","Low","Normal","High","Extreme"}, 2},
    {"Line height", {"Very deep","Deep","Normal","High","Very high"}, 2},
    {"Tempo", {"Very slow","Slow","Normal","Fast","Very fast"}, 2},
    {"Width", {"Very narrow","Narrow","Normal","Wide","Very wide"}, 2},
    {"Passing", {"Mixed","Short","Long"}, 0},
    {"Build-up", {"Mixed","From the back","Go long"}, 0},
    {"Counter instruction", {"Off","On"}, 0},
    {"Offside trap", {"Off","On"}, 0},
    {"Marking", {"Zonal","Man"}, 0}};
enum { ATTACK, DEFENCE, MENTALITY, PRESS, LINE, TEMPO, WIDTH, PASSING, BUILDUP, COUNTER, OFFSIDE, MARKING };

class Tactics {
    std::vector<int> v;
public:
    Tactics() { for (auto& s : SETTINGS) v.push_back(s.start); }
    int get(int k) const { return v.at(k); }
    void set(int k, int o) { if (o >= 0 && o < (int)SETTINGS.at(k).options.size()) v[k] = o; }
    const std::string& label(int k) const { return SETTINGS[k].options[v[k]]; }
    Modifiers modifiers() const {
        static const BalancedStrategy bal; static const PossessionStrategy pos; static const CounterAttackStrategy cnt;
        static const WingPlayStrategy wing; static const DirectStrategy dir; static const HighPressStrategy high;
        static const MidBlockStrategy mid; static const DefensiveStrategy low; static const GegenpressStrategy geg;
        const TacticalStrategy* a[]{&bal,&pos,&cnt,&wing,&dir};
        const TacticalStrategy* d[]{&bal,&high,&mid,&low,&geg};
        Modifiers m; a[v[ATTACK]]->apply(m); d[v[DEFENCE]]->apply(m);   // POLYMORPHISM
        auto n = [&](int k) { return v[k] - 2; };
        m.create *= 1 + n(MENTALITY)*0.11 + n(TEMPO)*0.04 + n(WIDTH)*0.025;
        m.solid *= 1 - n(MENTALITY)*0.08 - n(WIDTH)*0.025;
        m.win *= 1 + n(PRESS)*0.07; m.fatigue *= 1 + n(PRESS)*0.12 + n(TEMPO)*0.08; m.foul *= 1 + n(PRESS)*0.08;
        m.ctrl *= 1 + n(LINE)*0.03 - n(TEMPO)*0.02; m.risk *= 1 + n(LINE)*0.06; m.corner *= 1 + n(WIDTH)*0.12;
        if (v[PASSING]==1) { m.ctrl*=1.07; m.create*=0.96; }
        if (v[PASSING]==2) { m.ctrl*=0.9; m.create*=1.08; }
        if (v[BUILDUP]==1) { m.ctrl*=1.06; m.risk*=1.04; }
        if (v[BUILDUP]==2) { m.ctrl*=0.92; m.risk*=0.94; }
        if (v[COUNTER]) { m.counter*=1.2; m.ctrl*=0.96; }
        if (v[OFFSIDE]) m.trap = 0.1 + n(LINE)*0.04;
        if (v[MARKING]) { m.win*=1.07; m.fatigue*=1.08; m.foul*=1.12; }
        return m;
    }
};
inline const std::vector<std::string> FORMATIONS{"4-3-3","4-2-3-1","4-4-2","3-5-2","3-4-3","4-1-4-1","5-3-2","4-2-4"};

class Team {
    std::vector<std::unique_ptr<Player>> roster;  // COMPOSITION: team owns players
    int formation_{0};
public:
    std::string name;
    std::vector<Player*> squad;     // 0-10 XI, 11-19 bench, rest reserves
    Tactics tactics;                // COMPOSITION
    Player* captain{};
    explicit Team(const std::string& club, const std::string& file = "players.txt") : name(club) {
        std::ifstream in(file);
        if (!in) throw std::runtime_error("Cannot open " + file);
        std::string line; bool mine = false;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (line.empty()) continue;
            if (line[0]=='#') { mine = line.substr(1)==club; continue; }
            if (!mine) continue;
            std::istringstream ss(line); std::string n, nat, age, p, o, f;
            std::getline(ss,n,','); std::getline(ss,nat,','); std::getline(ss,age,','); std::getline(ss,p,','); std::getline(ss,o,','); std::getline(ss,f,',');
            add(n, nat, std::stoi(age), p[0], std::stoi(o), f=="L" ? 'L' : 'R');
        }
        if (roster.size() < 20) throw std::runtime_error("Squad too small for " + club);
        autoPick(); captain = squad[1];
    }
    void add(const std::string& n, const std::string& nat, int age, char p, int o, char f) {
        if (p=='G') roster.push_back(std::make_unique<Goalkeeper>(n,nat,age,p,o,f));
        else if (p=='D') roster.push_back(std::make_unique<Defender>(n,nat,age,p,o,f));
        else if (p=='M') roster.push_back(std::make_unique<Midfielder>(n,nat,age,p,o,f));
        else if (p=='F') roster.push_back(std::make_unique<Forward>(n,nat,age,p,o,f));
        else throw std::invalid_argument("Bad position");
    }
    const std::string& formation() const { return FORMATIONS[formation_]; }
    void setFormation(int f) { if (f >= 0 && f < (int)FORMATIONS.size()) formation_ = f; }
    char slot(int i) const {        // role required at lineup index i
        if (i == 0) return 'G';
        std::istringstream ss(formation()); std::vector<int> rows; std::string part;
        while (std::getline(ss, part, '-')) rows.push_back(std::stoi(part));
        if (i <= rows.front()) return 'D';
        return i > 10 - rows.back() ? 'F' : 'M';
    }
    void autoPick() {
        std::vector<Player*> left;
        for (auto& p : roster) left.push_back(p.get());
        std::stable_sort(left.begin(), left.end(), [](Player* a, Player* b) { return a->ovr() > b->ovr(); });
        squad.clear();
        auto take = [&](char r) {
            auto it = std::find_if(left.begin(), left.end(), [r](Player* p) { return p->pos==r; });
            if (it == left.end()) it = left.begin();
            squad.push_back(*it); left.erase(it);
        };
        for (int i = 0; i < 11; ++i) take(slot(i));
        take('G');
        squad.insert(squad.end(), left.begin(), left.end());
    }
    int rating() const { int s=0; for (int i=0;i<11;++i) s+=squad[i]->ovr(); return s/11; }
    void reset() { for (auto* p : squad) p->reset(); }
};

class Manager {                     // ASSOCIATION: manages a team it does not own
    Team& team;
public:
    explicit Manager(Team& t) : team(t) {}
    void swap(int i, int j) { std::swap(team.squad.at(i), team.squad.at(j)); }
};
class League {
public:
    static const std::vector<std::string>& clubs() {   // STATIC member
        static const std::vector<std::string> c{"Manchester City","Manchester United","Arsenal","Chelsea","Liverpool","Tottenham Hotspur"};
        return c;
    }
};
