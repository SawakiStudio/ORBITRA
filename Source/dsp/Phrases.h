#pragma once
#include "MotionEngine.h"

namespace atmos
{
// Positions are offsets from the editable anchor. Time is in sixteenths
// of the full cycle. Both ends rest at the anchor with zero velocity.
struct Cue { float time, az, el, cm; };
struct Phrase
{
    const char* name;
    const char* note;
    int cycle;
    float az, el, metres, spread, room, depth, direction;
    Cue cues[5];
};
inline constexpr const char* banks[] { "VOCALS", "RHYTHM", "SPACE", "TRANSITIONS" };
inline constexpr Phrase phrases[] {
    { "DOUBLE L / 4", "Vocal double. Hold the consonants, then fan out on the long notes.", 2,-29,6,1.34f,13,8,80,-1,
      {{2,0,0,0},{5,11,4,4},{8,6,2,0},{12,18,8,7},{14,18,8,7}} },
    { "DOUBLE R / 4", "Pair with Double L on a different take. Both sides open together.", 2,29,6,1.34f,13,8,80,1,
      {{2,0,0,0},{5,11,4,4},{8,6,2,0},{12,18,8,7},{14,18,8,7}} },
    { "CHOIR L / 8", "Harmony stack. Open from the front to the side, lifting in bar six.", 3,-48,14,1.58f,32,18,90,-1,
      {{3,5,2,0},{6,23,8,6},{8,23,8,6},{11,48,32,14},{14,32,23,8}} },
    { "CHOIR R / 8", "Mirror Choir L. Keep the lead dry and centred.", 3,48,14,1.58f,32,18,90,1,
      {{3,5,2,0},{6,23,8,6},{8,23,8,6},{11,48,32,14},{14,32,23,8}} },
    { "LAST WORD L / 2", "Delay return. Wait one bar, then toss the last word to the rear.", 1,-38,5,1.44f,15,12,95,-1,
      {{8,0,0,0},{9,17,2,3},{11,67,19,12},{13,106,34,27},{14,106,34,27}} },
    { "LAST WORD R / 2", "Right delay throw. Automate the send into the second bar.", 1,38,5,1.44f,15,12,95,1,
      {{8,0,0,0},{9,17,2,3},{11,67,19,12},{13,106,34,27},{14,106,34,27}} },
    { "AD LIB REPLY / 4", "Ad libs trade sides behind the listener. The third bar stays high.", 2,136,12,1.52f,17,17,90,1,
      {{3,0,0,0},{5,97,8,5},{7,97,8,5},{9,43,32,12},{12,43,32,12}} },
    { "BREATH VEIL / 8", "Whispers. Two unequal swells above the rear arc.", 3,178,26,1.64f,42,24,75,1,
      {{2,-32,8,7},{5,-19,16,11},{8,6,2,-4},{12,36,23,9},{14,21,15,5}} },

    { "SHAKER L / 1", "Subtle offbeat push on the left. Leave kick and snare fixed.", 0,-54,8,1.25f,8,5,72,-1,
      {{2,15,5,2},{4,1,0,0},{6,10,4,1},{9,0,0,0},{14,21,8,4}} },
    { "SHAKER R / 1", "Mirror Shaker L with a complementary percussion layer.", 0,54,8,1.25f,8,5,72,1,
      {{2,15,5,2},{4,1,0,0},{6,10,4,1},{9,0,0,0},{14,21,8,4}} },
    { "CLAVE 3+3+2 / 1", "Alternating side and rear accents on a 3+3+2 eighth-note grid.", 0,85,6,1.36f,11,6,88,1,
      {{4,0,0,0},{6,54,8,4},{10,54,8,4},{12,-23,20,0},{14,-23,20,0}} },
    { "GHOST NOTES / 2", "Quiet percussion. Two small flicks and a longer answer at the back.", 1,-106,8,1.42f,10,8,78,1,
      {{3,23,7,1},{4,0,0,0},{7,18,13,2},{8,0,0,0},{13,-42,21,7}} },
    { "TOM CASCADE / 1", "Fill only. A descending staircase across the front on beats three and four.", 0,-61,34,1.45f,14,10,95,1,
      {{8,0,0,0},{10,39,-10,-4},{12,84,-20,-7},{14,126,-33,-10},{15,126,-33,-10}} },
    { "RIM RELAY / 2", "Four placements on the rear arc. Use a short rim or woodblock.", 1,-98,9,1.48f,9,8,90,-1,
      {{3,0,0,0},{4,63,14,6},{8,119,6,3},{12,181,18,8},{13,181,18,8}} },
    { "HAT SKIP / 1", "A small late sixteenth pickup. Designed for the hat layer only.", 0,44,10,1.22f,7,4,68,1,
      {{3,-9,6,0},{5,1,0,0},{10,13,4,2},{13,0,0,0},{15,24,13,4}} },
    { "TRIPLET BELLS / 1", "Three equal pulses climb across the ceiling. Try mallets or a pluck.", 0,-110,32,1.58f,16,18,90,-1,
      {{4,0,0,0},{16.f/3,73,20,5},{9,73,20,5},{32.f/3,141,42,12},{14,141,42,12}} },

    { "STRING L / 16", "Long string arc. Keep the first four bars low, lift the last phrase.", 4,-52,9,1.64f,30,20,85,-1,
      {{4,7,1,2},{7,18,9,6},{10,24,17,9},{13,42,33,13},{15,20,14,6}} },
    { "STRING R / 16", "Mirror String L on the opposite divisi section.", 4,52,9,1.64f,30,20,85,1,
      {{4,7,1,2},{7,18,9,6},{10,24,17,9},{13,42,33,13},{15,20,14,6}} },
    { "PAD TIDE / 16", "Wide pad. Drift along the back wall with a delayed height crest.", 4,171,19,1.63f,52,25,90,1,
      {{3,-49,5,7},{6,-35,17,9},{10,43,22,4},{12,54,37,12},{14,39,18,6}} },
    { "HALL TAIL / 8", "Wet hall return. Recede first, then rise and settle slowly.", 3,155,12,1.49f,58,0,88,1,
      {{2,6,1,16},{4,26,7,29},{7,38,38,35},{10,31,42,20},{13,14,20,6}} },
    { "GLASS CANOPY / 8", "High harmonics. Trace an uneven triangle above the listener.", 3,-63,49,1.73f,32,19,85,1,
      {{3,118,6,0},{5,118,6,0},{8,226,12,5},{11,226,12,5},{13,106,36,-5}} },
    { "ROOM BREATH / 4", "Small depth changes for live room mics. Keep close mics stationary.", 2,177,7,1.45f,44,0,72,1,
      {{3,-8,1,4},{5,-5,4,9},{8,0,0,0},{11,11,6,12},{13,8,3,6}} },
    { "PIANO HALO / 8", "Piano reverb. High side-to-side bloom with a quiet first bar.", 3,-75,32,1.55f,39,0,82,-1,
      {{2,0,0,0},{5,54,19,7},{8,129,38,12},{11,211,16,6},{13,152,40,15}} },
    { "CROWD WAVE / 16", "Audience beds. Broad rear sweep with a second, smaller swell.", 4,-112,6,1.72f,64,16,96,-1,
      {{4,81,14,8},{7,144,4,0},{10,99,6,3},{12,121,12,6},{14,68,8,4}} },

    { "RISER L / 4", "Build for 15 beats. Land back at the front on the next downbeat.", 2,-38,4,1.43f,18,12,96,-1,
      {{5,6,4,2},{9,21,13,5},{12,48,31,10},{14,77,54,16},{15,96,77,22}} },
    { "RISER R / 4", "Pair with Riser L for a symmetrical lift into the drop.", 2,38,4,1.43f,18,12,96,1,
      {{5,6,4,2},{9,21,13,5},{12,48,31,10},{14,77,54,16},{15,96,77,22}} },
    { "DIVE L / 2", "Start high behind the left shoulder. Dive to the front by beat six.", 1,-144,64,1.72f,15,10,98,1,
      {{3,7,-4,-2},{6,37,-19,-8},{9,95,-47,-22},{10,123,-63,-42},{12,123,-63,-42}} },
    { "DIVE R / 2", "Right-hand dive. Use with a reverse crash or a noise tail.", 1,144,64,1.72f,15,10,98,-1,
      {{3,7,-4,-2},{6,37,-19,-8},{9,95,-47,-22},{10,123,-63,-42},{12,123,-63,-42}} },
    { "DROP VACUUM / 1", "Pull the FX return inward and up before releasing on beat one.", 0,154,11,1.78f,22,9,95,1,
      {{6,0,0,0},{9,9,9,-12},{12,26,36,-40},{14,47,69,-66},{15,47,69,-66}} },
    { "IMPACT WAKE / 2", "Keep the impact dry. Send only its decay over the right shoulder.", 1,17,3,1.25f,26,12,96,1,
      {{1,0,0,0},{3,42,9,12},{6,105,27,32},{10,154,49,56},{13,154,49,56}} },
    { "REVERSE SKY / 4", "Reverse texture. Cross the crown, descend, then retrace at altitude.", 2,-155,12,1.65f,24,15,98,1,
      {{4,13,19,6},{7,72,73,4},{10,153,32,-12},{12,175,4,-23},{14,91,74,1}} },
    { "BREAKDOWN / 8", "Thin out the sides in the middle four bars, then reopen behind.", 3,105,12,1.62f,36,18,85,1,
      {{3,18,7,2},{5,82,54,12},{10,82,54,12},{12,113,32,8},{14,45,15,4}} }
};
inline constexpr int phraseCount = (int)(sizeof phrases / sizeof phrases[0]);
static_assert (phraseCount == 32);
}
