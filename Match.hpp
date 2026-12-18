#pragma once
#include "Team.hpp"
#include <cmath>

struct MatchStatistics { int goals=0, poss=0, shots=0, target=0, corners=0, fouls=0, yellow=0, red=0, passes=0, completed=0; };

class Match {
    MatchStatistics stats_[2];      // COMPOSITION
    Team* teams_[2];                // AGGREGATION
public:
    std::vector<std::string> events, scorers;
    int minute=0, half=1, added, subs[2]{0,0};
    double momentum=0;
    Match(Team& h, Team& a) : teams_{&h,&a}, added(1+std::rand()%3) { h.reset(); a.reset(); }
    Team& team(int s) { return *teams_[s]; }
    MatchStatistics& edit(int s) { return stats_[s]; }         // used by the engine
    const MatchStatistics& stats(int s) const { return stats_[s]; }
    bool halfOver() const { return minute >= half*45 + added; }
    void secondHalf() {
        half=2; minute=45; added=3+std::rand()%4;
        for (auto* t : teams_) for (int i=0;i<11;++i) t->squad[i]->changeFitness(8);
    }
    std::string clock() const {
        int end = half*45;
        return minute > end ? std::to_string(end) + "+" + std::to_string(minute-end) : std::to_string(minute);
    }
    void log(const std::string& t) { events.push_back(clock() + "' " + t); }
    // Returns "" on success, otherwise why the change is illegal.
    std::string change(int side, int i, int j) {
        Team& t = team(side);
        if (i > j) std::swap(i, j);
        if (i<0 || j>=(int)t.squad.size() || i==j) return "Invalid choice.";
        Player *out=t.squad[i], *in=t.squad[j];
        if (j < 11) { if (out->off || in->off) return "That player has left the pitch."; }
        else {
            if (i >= 11) return "Choose one starter and one substitute.";
            if (j > 19) return "Only named substitutes can come on.";
            if (in->off) return "He has already left the match.";
            if (out->off && !out->injured) return "He cannot be replaced.";
            if (subs[side] >= 5) return "All five substitutions are used.";
            out->off = true; ++subs[side];
            log(t.name + " substitution: " + in->name + " for " + out->name);
        }
        Manager(t).swap(i, j);
        return "";
    }
};

class Referee {
public:
    void judge(Match& m, int side, Player& p) const {
        auto& s = m.edit(side); ++s.fouls;
        if (rnd() < 0.17) { ++s.yellow; p.mod -= 0.3; m.log("Yellow card: " + p.name); if (++p.yellow < 2) return; }
        else if (rnd() > 0.012) return;
        ++s.red; p.off = true; p.mod -= 2; m.log("RED CARD: " + p.name);
    }
};

class MatchEngine {                 // controls the simulation
    Match& m;
    Referee ref;
    struct Power { Modifiers mod; double atk, def, mid; };
    Power power(int s) {
        Team& t = m.team(s);
        double atk=0, aw=0.001, def=0, dw=0.001, mid=0, mw=0.001, n=0, defenders=0;
        for (int i=0;i<11;++i) {
            Player& p=*t.squad[i]; if (p.off) continue;
            char r=t.slot(i); ++n; if (r=='D') ++defenders;
            double a = r=='D'?0.2 : r=='M'?1 : r=='F'?2 : 0, d = r=='D'?2 : r=='M'?1 : r=='F'?0.2 : 0;
            const std::string& in=p.instruction;
            if (in=="Join attack"||in=="Overlap"||in=="Get forward") { a+=0.6; d*=0.7; }
            if (in=="Stay back"||in=="Hold position") { a*=0.6; d+=0.6; }
            atk += a*(p.skill(p.shooting(),r)+p.skill(p.dribbling(),r)+p.skill(p.pace(),r))/3; aw+=a;
            def += d*(p.skill(p.defending(),r)+p.skill(p.physical(),r))/2; dw+=d;
            double w = r=='M'?1:0.25; mid += w*p.skill(p.passing(),r); mw+=w;
        }
        double man=n/11, chem=man*(t.captain->off?1:1.015);
        return {t.tactics.modifiers(), atk/aw*chem, def/dw*chem*(0.94+defenders*0.015), mid/mw*man*chem};
    }
    template<class W> int pickIndex(int side, W weight) {   // weighted random player
        double w[11], total=0;
        for (int i=0;i<11;++i) { w[i] = m.team(side).squad[i]->off ? 0 : weight(i); total+=w[i]; }
        double r=rnd()*total;
        for (int i=0;i<11;++i) if (w[i]>0 && (r-=w[i])<=0) return i;
        return 10;
    }
    void attack(int s, const Power& a, const Power& d, bool onCounter) {
        Team &A=m.team(s), &D=m.team(1-s); auto& st=m.edit(s);
        int mk = pickIndex(s, [&](int i) { char r=A.slot(i); return r=='G'?0.0 : (r=='M'?3:1)*std::pow(A.squad[i]->skill(A.squad[i]->passing(),r),3); });
        int sh = pickIndex(s, [&](int i) {
            Player& p=*A.squad[i]; if (i==mk || A.slot(i)=='G') return 0.0;
            double w=p.executeRole();
            if (p.instruction=="Cut inside") w*=1.4;
            if (p.instruction=="Stay wide") w*=0.8;
            if (A.tactics.get(ATTACK)==3 && p.pace()>83) w*=1.5;
            return w; });
        Player &maker=*A.squad[mk], &shooter=*A.squad[sh];
        int di = pickIndex(1-s, [&](int i) { return D.slot(i)=='D'?1.0:0.02; });
        Player &blocker=*D.squad[di], &keeper=*D.squad[0];
        if (rnd() < d.mod.trap) { m.log(shooter.name + " is caught offside"); return; }
        ++st.shots; m.momentum += s ? -0.25 : 0.25;
        if (rnd() < 0.2*blocker.skill(blocker.defending())/80) {
            auto* df = dynamic_cast<Defender*>(&blocker);
            m.log(df ? df->blockShot() : blocker.name + " blocks");
            if (rnd() < 0.45*a.mod.corner) ++st.corners;
            return;
        }
        auto* fw = dynamic_cast<Forward*>(&shooter);
        double finish = fw ? fw->takeShot(A.slot(sh)) : shooter.skill(shooter.shooting(), A.slot(sh));
        if (rnd() > 0.48*std::pow(finish/82,2)*a.mod.quality) { m.log(shooter.name + " shoots wide"); return; }
        ++st.target;
        auto* gk = keeper.off ? nullptr : dynamic_cast<Goalkeeper*>(&keeper);
        double keep = gk ? gk->save('G') : 30;
        if (rnd() < 0.32*std::pow(finish/keep,3)*a.mod.quality*(onCounter?1.15:1)) {
            ++st.goals; ++shooter.goals; ++maker.assists; keeper.mod-=0.25; m.momentum = s ? -1 : 1;
            std::string text = shooter.name + " (assist " + maker.name + "), " + A.name;
            m.scorers.push_back(m.clock() + "' " + text);
            m.log("GOAL! " + text);
        } else {
            m.log((gk ? gk->performAction() : std::string("Scrambled away")) + " from " + shooter.name);
            if (rnd() < 0.4*a.mod.corner) ++st.corners;
        }
    }
    void opponentManager() {
        if (m.half<2 || m.minute<60) return;
        Team& t=m.team(1); int diff=m.stats(1).goals-m.stats(0).goals;
        t.tactics.set(MENTALITY, diff<0?3 : diff>0?1 : 2);
        if (rnd()>0.3 || m.subs[1]>=5) return;
        for (int i=0;i<11;++i) {
            Player& p=*t.squad[i];
            if (!(p.injured || (!p.off && p.fitness()<68))) continue;
            for (int j=11;j<20;++j) if (!t.squad[j]->off && t.squad[j]->pos==t.slot(i)) { m.change(1,i,j); return; }
        }
    }
public:
    explicit MatchEngine(Match& match) : m(match) {}
    void tick() {                   // one minute of play
        ++m.minute;
        Power P[2]{power(0),power(1)};
        auto c=[&](int s) { return std::pow(P[s].mid,6)*P[s].mod.ctrl*P[s].mod.win; };
        int s = rnd() < c(0)/(c(0)+c(1)) + m.momentum*0.05 ? 0 : 1;
        Team &A=m.team(s), &D=m.team(1-s); const Power &a=P[s], &d=P[1-s];
        auto& st=m.edit(s); ++st.poss; m.momentum*=0.9; st.passes+=7;
        double acc = a.mid/100 + (A.tactics.get(PASSING)==1?0.04:0) - (A.tactics.get(PASSING)==2?0.09:0) - (d.mod.win-1)*0.1;
        for (int i=0;i<7;++i) if (rnd()<acc) ++st.completed;
        for (int k=0;k<2;++k) for (int i=0;i<11;++i) {
            Player& p=*m.team(k).squad[i]; if (p.off) continue;
            bool runner = p.instruction=="Overlap"||p.instruction=="Get forward";
            p.changeFitness(-(i==0?0.05:0.28)*P[k].mod.fatigue*(p.age>31?1.2:1)*(runner?1.15:1));
        }
        if (rnd() < 0.2*d.mod.foul) ref.judge(m, 1-s, *D.squad[pickIndex(1-s,[](int i){return i?1.0:0.02;})]);
        if (rnd() < 0.003) {
            Player& p=*A.squad[pickIndex(s,[&](int i){return 110-A.squad[i]->fitness();})];
            p.off=p.injured=true; m.log("INJURY: " + p.name + " cannot continue");
        }
        bool onCounter = a.mod.counter>1 && d.mod.risk*(1+(D.tactics.get(MENTALITY)-2)*0.15)>1;
        double chance = 0.27*a.mod.create*(onCounter?1+(a.mod.counter-1)*0.6:1)*d.mod.risk/d.mod.solid*std::pow(a.atk/d.def,2);
        if (rnd() < chance) attack(s,a,d,onCounter);
        else if (rnd() < 0.1) m.log(D.squad[pickIndex(1-s,[&](int i){return D.slot(i)=='D'?3.0:0.5;})]->performAction());
        opponentManager();
    }
};
