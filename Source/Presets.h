#pragma once
#include "Params.h"

namespace prx
{
struct Value { const char* id; float v; };
struct Preset { const char* name; std::vector<Value> values; };

// Cada preset parte de los valores por defecto y cambia lo indicado (choice = índice).
inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list
    {
        { "Vocal Clean",      {} },
        { "Vocal Warm",       { {"eq_low_gain",2.5f}, {"eq_mid_gain",-1}, {"eq_lpf",12000}, {"sat_drive",35}, {"sat_mode",1}, {"exc_amount",20}, {"rev_type",3}, {"dly_mix",6} } },
        { "Vocal Bright",     { {"eq_hpf",100}, {"eq_mid_gain",4}, {"eq_lpf",20000}, {"exc_amount",65}, {"exc_mix",55}, {"deess_thresh",-32}, {"deess_range",-8} } },
        { "Vocal Presence",   { {"eq_low_gain",-2}, {"eq_mid_freq",3000}, {"eq_mid_gain",4}, {"exc_color",0}, {"comp_mid_thresh",-24}, {"comp_mid_ratio",3} } },
        { "Vocal Natural",    { {"tune_amount",40}, {"tune_human",85}, {"tune_speed",120}, {"sat_drive",10}, {"exc_amount",15}, {"eq_mid_gain",1}, {"rev_mix",12}, {"dly_bypass",1} } },
        { "Vocal Radio",      { {"eq_hpf",350}, {"eq_hpf_slope",3}, {"eq_lpf",3800}, {"eq_lpf_slope",3}, {"eq_mid_freq",1800}, {"eq_mid_gain",6}, {"dist_bypass",0}, {"dist_drive",30}, {"dist_mix",35}, {"rev_bypass",1}, {"dly_bypass",1} } },
        { "Vocal Trap",       { {"tune_amount",100}, {"tune_human",0}, {"tune_speed",0}, {"eq_hpf",100}, {"eq_mid_gain",3}, {"sat_drive",35}, {"exc_amount",55}, {"dly_mix",18}, {"dly_time",3}, {"dly_pingpong",1}, {"rev_mix",20}, {"rev_type",1} } },
        { "Vocal Reggaeton",  { {"tune_amount",95}, {"tune_human",10}, {"tune_speed",8}, {"eq_hpf",110}, {"eq_low_gain",-2}, {"eq_mid_gain",3.5f}, {"comp_low_ratio",3}, {"comp_mid_thresh",-24}, {"comp_mid_ratio",3}, {"exc_amount",50}, {"dly_time",8}, {"rev_mix",14}, {"rev_decay",1.8f} } },
        { "Vocal R&B",        { {"tune_amount",75}, {"tune_human",60}, {"tune_speed",50}, {"eq_low_gain",1.5f}, {"eq_mid_freq",6000}, {"eq_mid_gain",2.5f}, {"rev_mix",25}, {"rev_decay",3.2f}, {"rev_type",1}, {"dly_mix",14} } },
        { "Vocal Aggressive", { {"eq_mid_gain",4}, {"comp_low_thresh",-28}, {"comp_mid_thresh",-30}, {"comp_high_thresh",-30}, {"comp_mid_ratio",5}, {"comp_low_makeup",3}, {"comp_mid_makeup",4}, {"comp_high_makeup",3}, {"sat_drive",55}, {"sat_mode",3}, {"dist_bypass",0}, {"dist_drive",45}, {"dist_mode",2}, {"dist_mix",22} } },
        { "Vocal Wide",       { {"flg_bypass",0}, {"flg_rate",0.15f}, {"flg_depth",35}, {"flg_feedback",10}, {"flg_mix",35}, {"dly_sync",1}, {"dly_ms",28}, {"dly_feedback",10}, {"dly_pingpong",1}, {"dly_mix",30}, {"rev_mix",22} } },
        { "Vocal Effects",    { {"tune_amount",100}, {"tune_human",0}, {"tune_speed",0}, {"flg_bypass",0}, {"fgate_bypass",0}, {"rev_mix",35}, {"rev_decay",4}, {"rev_type",1}, {"dly_mix",30}, {"dly_time",8}, {"dly_feedback",55}, {"dly_pingpong",1} } },
    };
    return list;
}
} // namespace prx
