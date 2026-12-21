// Written by tools/panel.py: do not edit. The order and the ids are permanent.
#pragma once
#include "mpc_plugin.h"
namespace pz {
enum Param { kvolume, kwave, kwindow, kcycles, kdecay, kburston, kburstoff, kchance, kjitter, kchirp, kscatter, ksub, kair, kf1freq, kf1level, kf1pan, kf1track, kf2freq, kf2level, kf2pan, kf2track, kf3freq, kf3level, kf3pan, kf3track, kvowel, kvowelamt, kshift, keformant, kevowel, kedecay, kechirp, kvib, klformant, klvowel, ktrem, kvformant, kpformant, kpvowel, kwvowel, kaatk, kadec, kasus, karel, kmatk, kmdec, kmsus, kmrel, klrate, klshape, klsync, klfade, koctave, kglide, kbend, ktune, kchorus, kchrate, kchdepth, kwidth, kdmix, kdtime, kdfb, kdtone, krmix, krsize, krdamp, krmod, kdrive, klow, khigh, kvoices, kvellevel, kpresslevel, kwheelvib, klamp1, klamp2, klamp3, kmask, kscope, Count };
constexpr int kSound = klamp1, kLamps = 3;
inline mpc::Param descriptor(int i) {
    switch (i) {
    case 0: return mpc::floatParam("volume","Volume",-40,6,-8,"dB",1);
    case 1: return mpc::choiceParam("wave","Wave",{"Sine Sq","Sine","Triangle","Double","Buzz"},0);
    case 2: return mpc::choiceParam("window","Envelope",{"Flat","Gauss","Expodec","Rexpodec","Ramp","Hann"},0);
    case 3: return mpc::intParam("cycles","Cycles",1,16,3,"");
    case 4: return mpc::floatParam("decay","Pulse Decay",0,100,30,"%",0);
    case 5: return mpc::intParam("burston","Burst On",1,8,1,"");
    case 6: return mpc::intParam("burstoff","Burst Off",0,8,0,"");
    case 7: return mpc::floatParam("chance","Chance",0,100,100,"%",0);
    case 8: return mpc::floatParam("jitter","Jitter",0,100,0,"%",0);
    case 9: return mpc::floatParam("chirp","Chirp",-100,100,0,"%",0);
    case 10: return mpc::floatParam("scatter","Scatter",0,100,0,"%",0);
    case 11: return mpc::floatParam("sub","Sub",0,100,0,"%",0);
    case 12: return mpc::floatParam("air","Air",0,100,15,"%",0);
    case 13: return mpc::logParam("f1freq","F1 Freq",60,9000,700,"Hz",0);
    case 14: return mpc::floatParam("f1level","F1 Level",0,100,100,"%",0);
    case 15: return mpc::floatParam("f1pan","F1 Pan",-100,100,0,"%",0);
    case 16: return mpc::floatParam("f1track","F1 Track",0,100,0,"%",0);
    case 17: return mpc::logParam("f2freq","F2 Freq",60,9000,1150,"Hz",0);
    case 18: return mpc::floatParam("f2level","F2 Level",0,100,60,"%",0);
    case 19: return mpc::floatParam("f2pan","F2 Pan",-100,100,-45,"%",0);
    case 20: return mpc::floatParam("f2track","F2 Track",0,100,0,"%",0);
    case 21: return mpc::logParam("f3freq","F3 Freq",60,9000,2600,"Hz",0);
    case 22: return mpc::floatParam("f3level","F3 Level",0,100,35,"%",0);
    case 23: return mpc::floatParam("f3pan","F3 Pan",-100,100,45,"%",0);
    case 24: return mpc::floatParam("f3track","F3 Track",0,100,0,"%",0);
    case 25: return mpc::floatParam("vowel","Vowel",0,100,0,"%",0);
    case 26: return mpc::floatParam("vowelamt","Vowel Amount",0,100,0,"%",0);
    case 27: return mpc::floatParam("shift","Formant Shift",-24,24,0,"st",1);
    case 28: return mpc::floatParam("eformant","Env Formant",-100,100,0,"%",0);
    case 29: return mpc::floatParam("evowel","Env Vowel",-100,100,0,"%",0);
    case 30: return mpc::floatParam("edecay","Env Decay",-100,100,0,"%",0);
    case 31: return mpc::floatParam("echirp","Env Chirp",-100,100,0,"%",0);
    case 32: return mpc::floatParam("vib","Vibrato",0,100,0,"%",0);
    case 33: return mpc::floatParam("lformant","LFO Formant",-100,100,0,"%",0);
    case 34: return mpc::floatParam("lvowel","LFO Vowel",-100,100,0,"%",0);
    case 35: return mpc::floatParam("trem","Tremolo",0,100,0,"%",0);
    case 36: return mpc::floatParam("vformant","Vel Formant",0,100,0,"%",0);
    case 37: return mpc::floatParam("pformant","Press Formant",0,100,0,"%",0);
    case 38: return mpc::floatParam("pvowel","Press Vowel",0,100,0,"%",0);
    case 39: return mpc::floatParam("wvowel","Wheel Vowel",0,100,0,"%",0);
    case 40: return mpc::logParam("aatk","Amp Attack",1,8000,8,"ms",0);
    case 41: return mpc::logParam("adec","Amp Decay",5,10000,600,"ms",0);
    case 42: return mpc::floatParam("asus","Amp Sustain",0,100,85,"%",0);
    case 43: return mpc::logParam("arel","Amp Release",5,12000,350,"ms",0);
    case 44: return mpc::logParam("matk","Mod Attack",1,8000,4,"ms",0);
    case 45: return mpc::logParam("mdec","Mod Decay",5,10000,500,"ms",0);
    case 46: return mpc::floatParam("msus","Mod Sustain",0,100,20,"%",0);
    case 47: return mpc::logParam("mrel","Mod Release",5,12000,400,"ms",0);
    case 48: return mpc::logParam("lrate","LFO Rate",0.02,30,5.5,"Hz",2);
    case 49: return mpc::choiceParam("lshape","LFO Shape",{"Sine","Triangle","Saw","Square","Steps","Drift"},0);
    case 50: return mpc::choiceParam("lsync","LFO Sync",{"Free","8 Bars","4 Bars","2 Bars","1 Bar","1/2","1/4","1/8","1/16"},0);
    case 51: return mpc::floatParam("lfade","LFO Fade",0,5000,300,"ms",0);
    case 52: return mpc::intParam("octave","Octave",-5,2,0,"");
    case 53: return mpc::floatParam("glide","Glide",0,2000,0,"ms",0);
    case 54: return mpc::intParam("bend","Bend",1,24,2,"st");
    case 55: return mpc::floatParam("tune","Fine Tune",-100,100,0,"ct",0);
    case 56: return mpc::floatParam("chorus","Chorus",0,100,15,"%",0);
    case 57: return mpc::logParam("chrate","Chorus Rate",0.05,8,0.5,"Hz",2);
    case 58: return mpc::floatParam("chdepth","Chorus Depth",0,100,50,"%",0);
    case 59: return mpc::floatParam("width","Width",0,200,100,"%",0);
    case 60: return mpc::floatParam("dmix","Delay",0,100,0,"%",0);
    case 61: return mpc::choiceParam("dtime","Delay Time",{"1/16","1/8 T","1/8","1/8 D","1/4","1/4 D","1/2"},3);
    case 62: return mpc::floatParam("dfb","Delay Repeat",0,95,40,"%",0);
    case 63: return mpc::floatParam("dtone","Delay Tone",0,100,60,"%",0);
    case 64: return mpc::floatParam("rmix","Reverb",0,100,22,"%",0);
    case 65: return mpc::floatParam("rsize","Reverb Size",0,100,60,"%",0);
    case 66: return mpc::floatParam("rdamp","Reverb Damp",0,100,45,"%",0);
    case 67: return mpc::floatParam("rmod","Reverb Mod",0,100,30,"%",0);
    case 68: return mpc::floatParam("drive","Drive",0,100,0,"%",0);
    case 69: return mpc::floatParam("low","Low",-12,12,0,"dB",1);
    case 70: return mpc::floatParam("high","High",-12,12,0,"dB",1);
    case 71: return mpc::choiceParam("voices","Voices",{"Mono","Legato","2","4","6"},3);
    case 72: return mpc::floatParam("vellevel","Vel Level",0,100,40,"%",0);
    case 73: return mpc::floatParam("presslevel","Pressure Level",0,100,0,"%",0);
    case 74: return mpc::floatParam("wheelvib","Wheel Vibrato",0,100,40,"%",0);
    case 75: return mpc::floatParam("lamp1","Meter 1",0,1,0,"",0);
    case 76: return mpc::floatParam("lamp2","Meter 2",0,1,0,"",0);
    case 77: return mpc::floatParam("lamp3","Meter 3",0,1,0,"",0);
    case 78: return mpc::floatParam("mask","Mask View",0,1,0,"",0);
    case 79: return mpc::floatParam("scope","Scope View",0,1,0,"",0);
    default: return {};
    }
}
}
