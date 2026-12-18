// Bridge between the C++ game (all rules and state) and the browser (display only).
#include "Match.hpp"
#include <ctime>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#include <iostream>
#endif

class WebGame {
    std::unique_ptr<Team> home, away;
    std::unique_ptr<Match> match;
    std::unique_ptr<MatchEngine> engine;
    int phase = 0;      // 0 setup, 1 first half, 2 half-time, 3 second half, 4 full time
    std::string note;
    static std::string q(const std::string& s) { return "\"" + s + "\""; }
    static std::string list(const std::vector<std::string>& v) {
        std::string o = "[";
        for (size_t i=0;i<v.size();++i) o += (i?",":"") + q(v[i]);
        return o + "]";
    }
    static std::string team(Team& t) {
        std::string o = "{\"name\":"+q(t.name)+",\"formation\":"+q(t.formation())+",\"rating\":"+std::to_string(t.rating())+",\"tactics\":[";
        for (size_t k=0;k<SETTINGS.size();++k) o += (k?",":"") + std::to_string(t.tactics.get(k));
        o += "],\"squad\":[";
        for (size_t i=0;i<t.squad.size();++i) {
            Player& p=*t.squad[i];
            o += std::string(i?",":"") + "{\"name\":"+q(p.name)+",\"pos\":"+q(std::string(1,p.pos))+",\"ovr\":"+std::to_string(p.ovr())+
                 ",\"fit\":"+std::to_string((int)p.fitness())+",\"off\":"+(p.off?"true":"false")+",\"cap\":"+(t.captain==&p?"true":"false")+
                 ",\"rating\":"+std::to_string(p.getPerformanceRating())+",\"instr\":"+q(p.instruction)+
                 ",\"profile\":"+q(escapeLines(p.profile()))+"}";
        }
        return o + "]}";
    }
    static std::string escapeLines(const std::string& s) {
        std::string o; for (char c : s) { if (c=='\n') o += "\\n"; else o += c; } return o;
    }
    static std::string stats(const MatchStatistics& s) {
        int v[]{s.goals,s.poss,s.shots,s.target,s.passes?s.completed*100/s.passes:0,s.corners,s.fouls,s.yellow,s.red};
        std::string o="["; for (int i=0;i<9;++i) o += (i?",":"") + std::to_string(v[i]); return o+"]";
    }
    void start(int a, int b) {
        const auto& c = League::clubs();
        engine.reset(); match.reset(); phase=0;
        home = std::make_unique<Team>(c.at(a)); away = std::make_unique<Team>(c.at(b));
    }
public:
    std::string handle(const std::string& line) {
        std::istringstream in(line); std::string cmd; int i=0, j=0;
        in >> cmd >> i >> j; note.clear();
        if (cmd=="new" && i!=j) start(i,j);
        if (home) {
            int n = home->squad.size();
            bool valid = i>=0 && i<n;
            if (cmd=="swap" && valid && j>=0 && j<n && i!=j) {
                if (match && phase<4) note = match->change(0,i,j);
                else if (!match) Manager(*home).swap(i,j);
            }
            if (cmd=="formation") home->setFormation(i);
            if (cmd=="tactic" && i>=0 && i<(int)SETTINGS.size()) home->tactics.set(i,j);
            if (cmd=="captain" && valid && i<11) home->captain = home->squad[i];
            if (cmd=="instr" && valid) {
                static const char* v[]{"Default","Stay back","Join attack","Overlap","Cut inside","Stay wide","Get forward","Hold position"};
                if (j>=0 && j<8) home->squad[i]->instruction = v[j];
            }
            if (cmd=="kickoff" && !match) {
                if (home->squad[0]->pos!='G') note = "Put a goalkeeper in goal first.";
                else {
                    match = std::make_unique<Match>(*home,*away); engine = std::make_unique<MatchEngine>(*match);
                    away->tactics.set(ATTACK, std::rand()%5); away->tactics.set(DEFENCE, std::rand()%4);
                    match->log("Kick-off"); phase=1;
                }
            }
            if (cmd=="second" && phase==2) { match->secondHalf(); phase=3; }
            if (cmd=="tick" && (phase==1 || phase==3)) {
                engine->tick();
                if (match->halfOver()) { match->log(phase==1?"Half-time":"Full time"); ++phase; }
            }
            if (cmd=="rematch") {
                engine.reset(); match.reset(); phase=0; home->reset(); away->reset();
                away->autoPick(); away->tactics = Tactics();
            }
        }
        std::string o = "{\"clubs\":"+list(League::clubs())+",\"formations\":"+list(FORMATIONS)+",\"settings\":[";
        for (size_t k=0;k<SETTINGS.size();++k) o += std::string(k?",":"")+"["+q(SETTINGS[k].name)+","+list(SETTINGS[k].options)+"]";
        o += "],\"phase\":"+std::to_string(phase)+",\"note\":"+q(note);
        if (home) o += ",\"teams\":["+team(*home)+","+team(*away)+"]";
        if (match) o += ",\"clock\":"+q(match->clock())+",\"subs\":"+std::to_string(match->subs[0])+",\"stats\":["+stats(match->stats(0))+","+stats(match->stats(1))+"],\"events\":"+list(match->events)+",\"scorers\":"+list(match->scorers);
        return o + "}";
    }
};

extern "C" EMSCRIPTEN_KEEPALIVE const char* api(const char* command) {
    static WebGame game; static std::string reply;
    static bool seeded = (std::srand(std::time(nullptr)), true); (void)seeded;
    reply = game.handle(command);
    return reply.c_str();
}
#ifndef __EMSCRIPTEN__
int main() { std::string l; while (std::getline(std::cin,l)) std::cout << api(l.c_str()) << "\n"; }   // for testing
#endif
