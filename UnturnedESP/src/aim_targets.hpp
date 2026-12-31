#pragma once
#include "game.hpp"
#include "aim_assist.hpp"
namespace aim_assist {
inline std::vector<Candidate> player_candidates(std::span<const PlayerInfo> players,const Config& cfg) {
    std::vector<Candidate> result;
    for(const auto& player:players) {
        if(player.local || player.dead || !player.lifeKnown) continue;
        if(cfg.aim_bone!=1 && player.hasAimHead) result.push_back({player.obj^1ull,player.aimHead});
        if(cfg.aim_bone!=0 && player.hasAimSpine) result.push_back({player.obj^2ull,player.aimSpine});
    }
    return result;
}
}
