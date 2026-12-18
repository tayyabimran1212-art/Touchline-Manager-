#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
inline double rnd() { return std::rand() / (RAND_MAX + 1.0); }

class Player {                      // ABSTRACTION: cannot be instantiated
    int ovr_{50};
    double fit_{100};               // ENCAPSULATION
protected:
    int attr(int offset) const { return std::clamp(ovr_ + offset, 1, 99); }
public:
    std::string name, nation, instruction{"Default"};
    int age, goals{}, assists{}, yellow{};
    double mod{};
    char pos, foot;
    bool off{}, injured{};
    Player(std::string n, std::string nat, int a, char p, int o, char f)
        : name(n), nation(nat), age(a), pos(p), foot(f) { setOvr(o); }
    virtual ~Player() = default;
    int ovr() const { return ovr_; }
    void setOvr(int v) { ovr_ = std::clamp(v, 1, 99); }
    double fitness() const { return fit_; }
    void changeFitness(double d) { fit_ = std::clamp(fit_ + d, 20.0, 100.0); }
    void reset() { fit_ = 100; goals = assists = yellow = 0; mod = 0; off = injured = false; }
    virtual int pace() const = 0;
    virtual int shooting() const = 0;
    virtual int passing() const = 0;
    virtual int dribbling() const = 0;
    virtual int defending() const = 0;
    virtual int physical() const = 0;
    // Effective skill. OVERLOADED: with or without an out-of-position penalty.
    double skill(int value) const { return value * (0.6 + 0.4 * fit_ / 100); }
    double skill(int value, char slot) const {
        return skill(value) * (slot == pos ? 1 : (slot == 'G' || pos == 'G') ? 0.45 : 0.88);
    }
    virtual std::string performAction() { mod += 0.15; return name + " makes a tackle"; }
    virtual double executeRole() const { return 1; }   // share of shooting chances
    virtual double getPerformanceRating() const {
        return std::clamp(6.3 + mod + goals + 0.6 * assists, 3.0, 10.0);
    }
    virtual std::string profile() const {
        return name + " (" + nation + ", " + std::to_string(age) + ", " + foot + " foot) OVR " + std::to_string(ovr_) +
            "\n  PAC " + std::to_string(pace()) + " SHO " + std::to_string(shooting()) + " PAS " + std::to_string(passing()) +
            " DRI " + std::to_string(dribbling()) + " DEF " + std::to_string(defending()) + " PHY " + std::to_string(physical());
    }
};

class Goalkeeper : public Player {  // INHERITANCE
public:
    using Player::Player;
    int pace() const override { return attr(-30); }
    int shooting() const override { return attr(-60); }
    int passing() const override { return attr(-15); }
    int dribbling() const override { return attr(-35); }
    int defending() const override { return attr(-55); }
    int physical() const override { return attr(-8); }
    int diving() const { return attr(1); }
    int reflexes() const { return attr(2); }
    int handling() const { return attr(-2); }
    int positioning() const { return attr(0); }
    int kicking() const { return attr(-6); }
    double save(char slot) const { return skill((diving() + reflexes() + handling() + positioning()) / 4, slot); }
    std::string performAction() override { mod += 0.3; return name + " pulls off a fine save"; }
    double executeRole() const override { return 0.01; }
    std::string profile() const override {
        return Player::profile() + "\n  DIV " + std::to_string(diving()) + " REF " + std::to_string(reflexes()) +
            " HAN " + std::to_string(handling()) + " POS " + std::to_string(positioning()) + " KIC " + std::to_string(kicking());
    }
};
class Defender : public Player {
public:
    using Player::Player;
    int pace() const override { return attr(-6); }
    int shooting() const override { return attr(-30); }
    int passing() const override { return attr(-8); }
    int dribbling() const override { return attr(-10); }
    int defending() const override { return attr(3); }
    int physical() const override { return attr(1); }
    std::string blockShot() { mod += 0.15; return name + " throws himself in to block"; }
    double executeRole() const override { return 0.25; }
};
class Midfielder : public Player {
public:
    using Player::Player;
    int pace() const override { return attr(-6); }
    int shooting() const override { return attr(-9); }
    int passing() const override { return attr(3); }
    int dribbling() const override { return attr(1); }
    int defending() const override { return attr(-10); }
    int physical() const override { return attr(-5); }
    std::string createChance() const { return name + " opens up the defence"; }
    double getPerformanceRating() const override { return std::min(10.0, Player::getPerformanceRating() + 0.2 * assists); }
};
class Forward : public Player {
public:
    using Player::Player;
    int pace() const override { return attr(2); }
    int shooting() const override { return attr(2); }
    int passing() const override { return attr(-9); }
    int dribbling() const override { return attr(0); }
    int defending() const override { return attr(-45); }
    int physical() const override { return attr(-3); }
    double takeShot(char slot) const { return skill(shooting(), slot); }
    double executeRole() const override { return 3; }
    double getPerformanceRating() const override { return std::min(10.0, Player::getPerformanceRating() + 0.3 * goals); }
};
