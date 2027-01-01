#pragma once
#include <array>

namespace pb {
enum Control {
    gesture, tune, decay, hardness, position, coupling, variance, friction,
    tine1, tine2, tine3, tine4, tine5,
    slotA, pitchA, clampA, slotB, pitchB, clampB,
    centre, side, piezo, tone, drive, bias, battery, hiss, drift, width, level, quality,
    exciter, sensitivity, clip1, clipTune1, grip1, clip2, clipTune2, grip2,
    count
};
enum Gesture { natural, strike, pluck, bow, scrape, whip };
enum Tool { standard, finger, felt, wooden, pick, wireBrush, coin, ball };
inline constexpr const char* tools[] = {
    "Original", "Fingertip", "Felt mallet", "Wood stick", "Steel pick", "Wire brush",
    "Coin edge", "Rubber ball", nullptr };
enum Clip { bare, bell, washer, glass, keys, spiral, block };
inline constexpr const char* clips[] = {
    "Bare rod", "Brass bell", "Washer", "Glass bead", "Key ring", "Wire spiral", "Wood block", nullptr };
enum Object { empty, bigCoil, smallCoil, clockwork, shortSpring, longSpring, reverb,
              tongue, rubber, longRubber, wire, mini, tension, brush, marbles, chopsticks, magnets };
inline constexpr const char* objects[] = {
    "Empty", "Large coil", "Small coil", "Clock spring", "Short wobble", "Long wobble",
    "Reverb spring", "FR4 tongue", "Rubber band", "Long rubber", "Steel wire", "Mini spring",
    "Tension spring", "Bamboo brush", "Steel marbles", "Chopsticks", "Magnet pair", nullptr };
inline constexpr const char* gestures[] = { "Natural", "Strike", "Pluck", "Bow", "Scrape", "Whip", nullptr };
inline constexpr const char* rates[] = { "1x", "2x", "4x", "8x", nullptr };
struct Spec {
    const char* id;
    const char* name;
    float lo, hi, initial;
    const char* unit = "%";
    const char* const* options = nullptr;
};
inline constexpr Spec specs[count] = {
    {"gesture","Gesture",0,5,0,"",gestures},
    {"tune","Pitch",-36,24,0,"st"}, {"decay","Decay",0,100,46},
    {"hard","Hardness",0,100,56}, {"position","Position",0,100,38},
    {"body","Body",0,100,54}, {"variance","Variance",0,100,18},
    {"friction","Friction",0,100,55},
    {"key1","Tine 1",-1200,1200,0,"ct"}, {"key2","Tine 2",-1200,1200,0,"ct"},
    {"key3","Tine 3",-1200,1200,0,"ct"}, {"key4","Tine 4",-1200,1200,0,"ct"},
    {"key5","Tine 5",-1200,1200,0,"ct"},
    {"slotA","Mount A",0,16,reverb,"",objects}, {"pitchA","A pitch",-24,24,0,"st"},
    {"clampA","A clamp",0,100,62},
    {"slotB","Mount B",0,16,marbles,"",objects}, {"pitchB","B pitch",-24,24,0,"st"},
    {"clampB","B clamp",0,100,44},
    {"centre","Centre",0,40,25,"dB"}, {"side","Side",0,40,23,"dB"},
    {"piezo","Piezo",0,100,42}, {"tone","Tone",0,100,72},
    {"drive","Drive",0,30,5,"dB"}, {"bias","Bias",-100,100,8},
    {"battery","Battery",5,9,8.8f,"V"}, {"hiss","Hiss",0,100,0},
    {"drift","Drift",0,100,12}, {"width","Width",0,100,62},
    {"level","Output",-60,6,-6,"dB"}, {"quality","Oversampling",0,3,1,"",rates},
    {"exciter","Exciter",0,7,0,"",tools}, {"velocity","Velocity",0,100,100},
    {"clip1","Rod 1 clip",0,6,0,"",clips}, {"clipTune1","Clip 1 pitch",-24,24,0,"st"},
    {"grip1","Clip 1 grip",0,100,55},
    {"clip2","Rod 2 clip",0,6,0,"",clips}, {"clipTune2","Clip 2 pitch",-24,24,0,"st"},
    {"grip2","Clip 2 grip",0,100,55}
};
using Values = std::array<float,count>;
inline Values defaults() {
    Values v{};
    for (int i=0;i<count;++i) v[i]=specs[i].initial;
    return v;
}
inline constexpr int pads = 14;
inline constexpr int padNotes[pads] = {36,37,38,39,40,41,42,43,44,45,46,47,48,49};
inline constexpr const char* padNames[pads] = {
    "Wood", "Rod I", "Rod II", "Spring I", "Spring II", "Spring III", "Sandpaper",
    "Tine I", "Tine II", "Tine III", "Tine IV", "Tine V", "Mount A", "Mount B"
};
inline int padFor(int note) {
    if (note>=36 && note<=49) return note-36;
    if (note>=50 && note<=55) return note-49;
    if (note>=60 && note<=127) return 7+(note-60)%5;
    return -1;
}
}
