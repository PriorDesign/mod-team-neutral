/*
 * mod-team-neutral - True Neutral Faction & Mercenary Tabard System
 * Build & Architecture UUID: 7f9c4e2a-8b1d-4d6e-9a3c-5e8b2f1d7a40
 */
#include "ScriptMgr.h"
#include "Config.h"
#include "Player.h"
#include "Item.h"
#include "Chat.h"
#include "DBCStores.h"
#include "ObjectMgr.h"
#include "Battlefield.h"
#include "BattlefieldMgr.h"
#include "WorldSessionMgr.h"
#include "WorldSession.h"
#include "ChannelMgr.h"
#include "Channel.h"
#include "MapMgr.h"
#include "InstanceSaveMgr.h"
#include "Group.h"
#include "Battleground.h"

namespace
{
    constexpr uint32 RACEMASK_ALLIANCE_ONLY = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 6) | (1 << 10); // Human, Dwarf, NightElf, Gnome, Draenei
    constexpr uint32 RACEMASK_HORDE_ONLY    = (1 << 1) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9);  // Orc, Undead, Tauren, Troll, BloodElf
    constexpr uint32 ZONE_WINTERGRASP       = 4197;

    // Cached config values (loaded once on startup and on `.reload config`)
    bool   s_ModuleEnabled             = true;
    uint32 s_FallbackNeutralFactionTemplate = 2500;
    bool   s_MercenaryTabardEnabled    = true;
    bool   s_MercenaryTabardNotify     = true;
    bool   s_GrantDualLanguages        = true;
    uint32 s_BgAllianceFaction         = 1;
    uint32 s_BgHordeFaction            = 2;
	
    // 检查当前玩家（或所在小队）是否已经拥有一个已初始化激活的双阵营副本实例
    bool HasActiveFactionInstance(Player* player, uint32 mapId)
    {
        if (!player)
            return false;

        MapEntry const* mapEntry = sMapStore.LookupEntry(mapId);
        Difficulty diff = player->GetDifficulty(mapEntry && mapEntry->IsRaid());

        // 1. 检查玩家个人是否已绑定该副本的活跃实例
        if (InstancePlayerBind* bind = sInstanceSaveMgr->PlayerGetBoundInstance(player->GetGUID(), mapId, diff))
        {
            if (bind->save)
            {
                if (Map* map = sMapMgr->FindMap(mapId, bind->save->GetInstanceId()))
                    if (map->GetPlayersCountExceptGMs() > 0)
                        return true;
            }
        }

        // 2. 检查当前小队/团队（队长绑定进度或已有队友在该副本内）
        if (Group* grp = player->GetGroup())
        {
            if (InstancePlayerBind* leaderBind = sInstanceSaveMgr->PlayerGetBoundInstance(grp->GetLeaderGUID(), mapId, diff))
            {
                if (leaderBind->save)
                {
                    if (Map* map = sMapMgr->FindMap(mapId, leaderBind->save->GetInstanceId()))
                        if (map->GetPlayersCountExceptGMs() > 0)
                            return true;
                }
            }

            for (GroupReference* itr = grp->GetFirstMember(); itr != nullptr; itr = itr->next())
            {
                if (Player* member = itr->GetSource())
                {
                    if (member != player && member->GetMapId() == mapId && member->IsInWorld())
                        return true;
                }
            }
        }

        return false;
    }
	
    void LoadModuleConfig()
    {
        s_ModuleEnabled                  = sConfigMgr->GetOption<bool>("TeamNeutral.Enable", true);
        s_FallbackNeutralFactionTemplate = sConfigMgr->GetOption<uint32>("TeamNeutral.FallbackFactionTemplate", 2500);
        s_MercenaryTabardEnabled         = sConfigMgr->GetOption<bool>("TeamNeutral.MercenaryTabard.Enable", true);
        s_MercenaryTabardNotify          = sConfigMgr->GetOption<bool>("TeamNeutral.MercenaryTabard.Notify", true);
        s_GrantDualLanguages             = sConfigMgr->GetOption<bool>("TeamNeutral.GrantDualLanguages", true);
        s_BgAllianceFaction              = sConfigMgr->GetOption<uint32>("TeamNeutral.Battleground.AllianceFaction", 1);
        s_BgHordeFaction                 = sConfigMgr->GetOption<uint32>("TeamNeutral.Battleground.HordeFaction", 2);
    }

    bool IsModuleEnabled() { return s_ModuleEnabled; }

	uint32 GetRaceNativeFactionTemplate(Player* player)
	{
		if (player)
		{
			if (ChrRacesEntry const* rEntry = sChrRacesStore.LookupEntry(player->getRace()))
				if (rEntry->FactionID > 0 && sFactionTemplateStore.LookupEntry(rEntry->FactionID))
					return rEntry->FactionID;
		}

		if (s_FallbackNeutralFactionTemplate > 0 && sFactionTemplateStore.LookupEntry(s_FallbackNeutralFactionTemplate))
			return s_FallbackNeutralFactionTemplate;

		return 1665;
	}
    uint32 GetBattlegroundAllianceFaction(){ return s_BgAllianceFaction; }
    uint32 GetBattlegroundHordeFaction()   { return s_BgHordeFaction; }

    bool IsChineseLocale(Player* player)
    {
        if (!player || !player->GetSession())
            return false;

        LocaleConstant locale = player->GetSession()->GetSessionDbLocaleIndex();
        return locale == LOCALE_zhCN || locale == LOCALE_zhTW;
    }

    std::string GetLocalizedTabardName(Player* player, ItemTemplate const* proto)
    {
        if (!proto)
            return "";

        if (player && player->GetSession())
        {
            LocaleConstant locale = player->GetSession()->GetSessionDbLocaleIndex();
            if (locale != LOCALE_enUS)
            {
                if (ItemLocale const* itemLocale = sObjectMgr->GetItemLocale(proto->ItemId))
                {
                    if (itemLocale->Name.size() > size_t(locale) && !itemLocale->Name[locale].empty())
                        return itemLocale->Name[locale];
                }
            }
        }

        return proto->Name1;
    }

    bool IsWintergraspAtWar()
    {
        if (Battlefield* bf = sBattlefieldMgr->GetBattlefieldByBattleId(BATTLEFIELD_BATTLEID_WG))
            return bf->IsWarTime();
        return false;
    }

    TeamId GetTabardMercenaryTeam(ItemTemplate const* proto)
    {
        if (!proto || proto->InventoryType != INVTYPE_TABARD)
            return TEAM_NEUTRAL;

        if (proto->HasFlag2(ITEM_FLAG2_FACTION_ALLIANCE) && !proto->HasFlag2(ITEM_FLAG2_FACTION_HORDE))
            return TEAM_ALLIANCE;
        if (proto->HasFlag2(ITEM_FLAG2_FACTION_HORDE) && !proto->HasFlag2(ITEM_FLAG2_FACTION_ALLIANCE))
            return TEAM_HORDE;

        if (proto->AllowableRace != 0 && proto->AllowableRace != uint32(-1))
        {
            bool allowAlly  = (proto->AllowableRace & RACEMASK_ALLIANCE_ONLY) != 0;
            bool allowHorde = (proto->AllowableRace & RACEMASK_HORDE_ONLY) != 0;
            if (allowAlly && !allowHorde)
                return TEAM_ALLIANCE;
            if (allowHorde && !allowAlly)
                return TEAM_HORDE;
        }

        if (proto->RequiredReputationFaction > 0)
        {
            if (FactionEntry const* factionEntry = sFactionStore.LookupEntry(proto->RequiredReputationFaction))
            {
                if (factionEntry->team == 469 || factionEntry->ID == 1094)
                    return TEAM_ALLIANCE;
                if (factionEntry->team == 67 || factionEntry->ID == 1124)
                    return TEAM_HORDE;
            }
        }

        return TEAM_NEUTRAL;
    }

    bool IsFactionLockedDungeon(uint32 mapId)
    {
        switch (mapId)
        {
            case 631: // Icecrown Citadel (ICC)
            case 632: // The Forge of Souls (FoS)
            case 649: // Trial of the Crusader (ToC)
            case 650: // Trial of the Champion (ToC 5-man)
            case 658: // Pit of Saron (PoS)
            case 668: // Halls of Reflection (HoR)
                return true;
            default:
                return false;
        }
    }

    void EnsureDualLanguages(Player* player)
    {
		if (!s_GrantDualLanguages)
			return;

        if (!player->HasSpell(668)) player->learnSpell(668, false);
        if (!player->HasSpell(669)) player->learnSpell(669, false);
        player->SetSkill(98, player->GetSkillStep(98), 300, 300);
        player->SetSkill(109, player->GetSkillStep(109), 300, 300);
    }

    // 记录本帧刚脱下战袍的玩家 GUID，用于消除“直接替换战袍”时的中间冗余提示
    std::unordered_set<ObjectGuid> s_PendingNeutralNotify;

    // 随阵营立场切换刷新公共频道（仅在未开启全局跨阵营频道时生效）
    void SwitchFactionChannels(Player* player, TeamId oldTeam, TeamId newTeam)
    {
        if (oldTeam == newTeam || sWorld->getBoolConfig(CONFIG_ALLOW_TWO_SIDE_INTERACTION_CHANNEL))
            return;

        // 1. 迁移玩家已加入的所有自定义频道（如 World、大脚世界频道等）到新立场频道池
        ChannelMgr::MigrateCustomChannels(player, oldTeam, newTeam);

        // 2. 刷新当前区域的系统内置频道（综合 / 本地防务 / 交易等）
        player->UpdateLocalChannels(player->GetZoneId());
    }
    void EnforceBattlegroundCombatState(Player* player)
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace() || !player->InBattleground())
            return;

        TeamId realBgTeam = player->GetBgTeamId();
        if (realBgTeam != TEAM_ALLIANCE && realBgTeam != TEAM_HORDE)
            realBgTeam = player->GetTeamId();

        if (realBgTeam != TEAM_ALLIANCE && realBgTeam != TEAM_HORDE)
            return;

        uint32 expectedFaction = (realBgTeam == TEAM_HORDE) ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction();

        if (player->GetTeamId() != realBgTeam)
        {
            TeamId oldTeam = player->GetTeamId();
            player->setTeamId(realBgTeam);
            SwitchFactionChannels(player, oldTeam, realBgTeam);
        }

        if (player->GetFaction() != expectedFaction)
            player->SetFaction(expectedFaction);
    }
    void SyncMercenaryTabardStance(Player* player, Item* overrideTabard = nullptr, bool isUnequipping = false, bool notify = true)
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        if (player->InBattleground() || (player->GetZoneId() == ZONE_WINTERGRASP && IsWintergraspAtWar()))
            return;

        Item* tabard = isUnequipping ? nullptr : (overrideTabard ? overrideTabard : player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_TABARD));
        TeamId newTeam = (s_MercenaryTabardEnabled && tabard)
            ? GetTabardMercenaryTeam(tabard->GetTemplate())
            : TEAM_NEUTRAL;

        TeamId oldTeam = player->GetTeamId();
        if (oldTeam == newTeam)
            return;

        player->setTeamId(newTeam);
        SwitchFactionChannels(player, oldTeam, newTeam);

        if (notify && s_MercenaryTabardNotify && player->IsInWorld())
        {
            if (newTeam == TEAM_NEUTRAL)
            {
                // 延迟到下一个玩家心跳再播报，若同一帧内直接替换了另一阵营战袍则自动取消此提示
                s_PendingNeutralNotify.insert(player->GetGUID());
            }
            else
            {
                s_PendingNeutralNotify.erase(player->GetGUID());
                bool zh = IsChineseLocale(player);
                std::string tabardName = tabard ? GetLocalizedTabardName(player, tabard->GetTemplate()) : "";

                if (newTeam == TEAM_ALLIANCE)
                {
                    ChatHandler(player->GetSession()).PSendSysMessage(
                        zh ? "|cff00ccff[雇佣兵姿态]|r 已装备联盟战袍（{}），当前立场切换为：|cff0070dd联盟阵营|r。"
                           : "|cff00ccff[Mercenary Stance]|r Equipped Alliance tabard ({}). Current stance switched to: |cff0070ddAlliance|r.",
                        tabardName);
                }
                else if (newTeam == TEAM_HORDE)
                {
                    ChatHandler(player->GetSession()).PSendSysMessage(
                        zh ? "|cff00ccff[雇佣兵姿态]|r 已装备部落战袍（{}），当前立场切换为：|cffff3333部落阵营|r。"
                           : "|cff00ccff[Mercenary Stance]|r Equipped Horde tabard ({}). Current stance switched to: |cffff3333Horde|r.",
                        tabardName);
                }
            }
        }
    }
}
class TeamNeutralPlayerScript : public PlayerScript
{
public:
    TeamNeutralPlayerScript() : PlayerScript("TeamNeutralPlayerScript") { }

    void OnPlayerCreate(Player* player) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        player->SetFaction(GetRaceNativeFactionTemplate(player));
        player->setTeamId(TEAM_NEUTRAL);
        EnsureDualLanguages(player);
    }

    void OnPlayerLogin(Player* player) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        player->SetFaction(GetRaceNativeFactionTemplate(player));
        EnsureDualLanguages(player);

        player->setTeamId(TEAM_NEUTRAL);
        SyncMercenaryTabardStance(player, nullptr, false, false);
        player->UpdateLocalChannels(player->GetZoneId());
    }

    void OnPlayerEquip(Player* player, Item* it, uint8 /*bag*/, uint8 slot, bool /*update*/) override
    {
        if (slot == EQUIPMENT_SLOT_TABARD && it)
            SyncMercenaryTabardStance(player, it, false, true);
    }

    void OnPlayerUnequip(Player* player, Item* it) override
    {
        if (it && it->GetTemplate()->InventoryType == INVTYPE_TABARD)
            SyncMercenaryTabardStance(player, nullptr, true, true);
    }

    void OnPlayerAfterSetVisibleItemSlot(Player* player, uint8 slot, Item* item) override
    {
        if (slot == EQUIPMENT_SLOT_TABARD && !item)
            SyncMercenaryTabardStance(player, nullptr, true, true);
    }

    void OnPlayerAddToBattleground(Player* player, Battleground* /*bg*/) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        TeamId oldTeam = player->GetTeamId();
        TeamId bgTeam  = player->GetBgTeamId();
        player->setTeamId(bgTeam);
        player->SetFaction(bgTeam == TEAM_HORDE ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction());
        SwitchFactionChannels(player, oldTeam, bgTeam);
    }

    void OnPlayerRemoveFromBattleground(Player* player, Battleground* /*bg*/) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        TeamId oldTeam = player->GetTeamId();
        player->SetFaction(GetRaceNativeFactionTemplate(player));
        player->setTeamId(TEAM_NEUTRAL);
        SwitchFactionChannels(player, oldTeam, TEAM_NEUTRAL);
        SyncMercenaryTabardStance(player, nullptr, false, false);
    }

    void OnPlayerMapChanged(Player* player) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace())
            return;

        if (player->InBattleground())
        {
            TeamId oldTeam = player->GetTeamId();
            TeamId bgTeam  = player->GetBgTeamId();
            player->setTeamId(bgTeam);
            player->SetFaction(bgTeam == TEAM_HORDE ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction());
            SwitchFactionChannels(player, oldTeam, bgTeam);
        }
        else
        {
            TeamId oldTeam = player->GetTeamId();
            player->SetFaction(GetRaceNativeFactionTemplate(player));
            player->setTeamId(TEAM_NEUTRAL);
            SwitchFactionChannels(player, oldTeam, TEAM_NEUTRAL);
            SyncMercenaryTabardStance(player, nullptr, false, false);
        }
    }


	void OnPlayerJoinNeutralQueue(Player* player, uint8 /*queueType*/) override
	{
		if (!IsModuleEnabled() || !player)
			return;

		ChatHandler(player->GetSession()).SendSysMessage(
			IsChineseLocale(player)
				? "|cffff3333[组排立场冲突]|r 当前队伍同时包含联盟与部落立场成员，无法共同排入战场或竞技场。请统一队伍立场后再试！"
				: "|cffff3333[Party Stance Conflict]|r Your party contains both Alliance and Horde stances and cannot queue together for Battlegrounds or Arenas. Please align party stances first!");
	}


    bool OnPlayerBeforeTeleport(Player* player, uint32 mapid, float /*x*/, float /*y*/, float /*z*/, float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace() || player->IsGameMaster())
            return true;

        if (player->GetTeamId() == TEAM_NEUTRAL && IsFactionLockedDungeon(mapid))
        {
            // 如果队伍里的联盟/部落队友已经率先进入并初始化了副本实例，则直接放行纯中立成员
            if (HasActiveFactionInstance(player, mapid))
                return true;

            ChatHandler(player->GetSession()).SendSysMessage(
                IsChineseLocale(player)
                    ? "|cffff3333[中立立场限制]|r 你是首位进入该强阵营关联副本的成员，请先装备一件|cff0070dd联盟|r或|cffff3333部落|r阵营战袍以确定副本阵营线（或等待队友先进本）！"
                    : "|cffff3333[Neutral Stance Restriction]|r You are the first to enter this dual-faction instance. Please equip an |cff0070ddAlliance|r or |cffff3333Horde|r tabard to set the instance faction (or wait for a teammate to enter first)!");
            return false;
        }

        return true;
    }

    void OnPlayerUpdateZone(Player* player, uint32 newZone, uint32 /*newArea*/) override
    {
        if (!IsModuleEnabled() || !player || !player->IsNeutralRace() || player->IsGameMaster())
            return;
		uint32 nativeFaction = GetRaceNativeFactionTemplate(player);
        if (newZone == ZONE_WINTERGRASP)
        {
            if (IsWintergraspAtWar())
            {
                if (player->GetTeamId() == TEAM_NEUTRAL)
                {
                    ChatHandler(player->GetSession()).SendSysMessage(
                        IsChineseLocale(player)
                            ? "|cffff3333[中立立场限制]|r 冬拥湖战斗已打响，纯粹中立者无法参战。请先装备一件|cff0070dd联盟|r或|cffff3333部落|r阵营战袍后再进入！"
                            : "|cffff3333[Neutral Stance Restriction]|r Wintergrasp is currently at war. Please equip an |cff0070ddAlliance|r or |cffff3333Horde|r tabard before entering!");
                    player->TeleportTo(571, 5804.15f, 624.77f, 647.76f, 1.64f);
                    return;
                }
                player->SetFaction(player->GetTeamId() == TEAM_HORDE ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction());
            }
            else if (player->GetFaction() != nativeFaction)
            {
				player->SetFaction(nativeFaction);
            }
        }
        else if (!player->InBattleground() && player->GetFaction() != nativeFaction)
        {
            player->SetFaction(nativeFaction);
        }
    }
    void OnPlayerUpdate(Player* player, uint32 /*p_time*/) override
    {
        if (!player)
            return;

        // 1. 战场内持续守护作战阵营与模板，防止被 Battleground::AddPlayer 覆盖回 2500
        if (player->InBattleground())
            EnforceBattlegroundCombatState(player);

        // 2. 延迟回归中立提示防抖处理
        if (s_PendingNeutralNotify.empty())
            return;

        auto itr = s_PendingNeutralNotify.find(player->GetGUID());
        if (itr != s_PendingNeutralNotify.end())
        {
            s_PendingNeutralNotify.erase(itr);
            if (s_MercenaryTabardNotify && player->IsInWorld() && player->GetTeamId() == TEAM_NEUTRAL)
            {
                ChatHandler(player->GetSession()).SendSysMessage(
                    IsChineseLocale(player)
                        ? "|cff00ccff[雇佣兵姿态]|r 已解除阵营战袍，回归：|cffffcc00纯粹中立 (TEAM_NEUTRAL)|r。"
                        : "|cff00ccff[Mercenary Stance]|r Faction tabard removed. Reverted to: |cffffcc00Pure Neutral (TEAM_NEUTRAL)|r.");
            }
        }
    }

    void OnPlayerLogout(Player* player) override
    {
        if (player)
            s_PendingNeutralNotify.erase(player->GetGUID());
    }
};

class TeamNeutralBattlefieldScript : public BattlefieldScript
{
public:
    TeamNeutralBattlefieldScript() : BattlefieldScript("TeamNeutralBattlefieldScript") { }

    void OnBattlefieldBeforeInvitePlayerToWar(Battlefield* bf, Player* player) override
    {
        if (!IsModuleEnabled() || !bf || bf->GetZoneId() != ZONE_WINTERGRASP || !player || !player->IsNeutralRace() || player->IsGameMaster())
            return;

        if (player->GetTeamId() == TEAM_NEUTRAL)
        {
            ChatHandler(player->GetSession()).SendSysMessage(
                IsChineseLocale(player)
                    ? "|cffff3333[中立立场限制]|r 冬拥湖战斗已打响！纯粹中立者无法参战，请立即装备|cff0070dd联盟|r或|cffff3333部落|r阵营战袍，否则将在倒计时结束后被传送出战区。"
                    : "|cffff3333[Neutral Stance Restriction]|r Wintergrasp battle has begun! Equip an |cff0070ddAlliance|r or |cffff3333Horde|r tabard immediately, or you will be teleported out when the timer expires.");
            return;
        }

        player->SetFaction(player->GetTeamId() == TEAM_HORDE ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction());
    }

    void OnBattlefieldPlayerJoinWar(Battlefield* bf, Player* player) override
    {
        if (!IsModuleEnabled() || !bf || bf->GetZoneId() != ZONE_WINTERGRASP || !player || !player->IsNeutralRace() || player->IsGameMaster())
            return;

        if (player->GetTeamId() == TEAM_NEUTRAL)
        {
            ChatHandler(player->GetSession()).SendSysMessage(
                IsChineseLocale(player)
                    ? "|cffff3333[中立立场限制]|r 你未佩戴联盟或部落阵营战袍，无法以纯粹中立身份加入冬拥湖战役！"
                    : "|cffff3333[Neutral Stance Restriction]|r You do not have an Alliance or Horde tabard equipped and cannot join the Wintergrasp battle as Pure Neutral!");
            bf->KickPlayerFromBattlefield(player->GetGUID());
            return;
        }

        player->SetFaction(player->GetTeamId() == TEAM_HORDE ? GetBattlegroundHordeFaction() : GetBattlegroundAllianceFaction());
    }

    void OnBattlefieldWarEnd(Battlefield* bf, bool /*endByTimer*/) override
    {
        if (!IsModuleEnabled() || !bf || bf->GetZoneId() != ZONE_WINTERGRASP)
            return;

        for (auto const& [accId, session] : sWorldSessionMgr->GetAllSessions())
        {
            if (Player* player = session ? session->GetPlayer() : nullptr)
            {
                if (player->IsInWorld() && player->GetZoneId() == ZONE_WINTERGRASP &&
                    player->IsNeutralRace() && !player->InBattleground())
                {
                    player->SetFaction(GetRaceNativeFactionTemplate(player));
                }
            }
        }
    }
};

class TeamNeutralWorldScript : public WorldScript
{
public:
    TeamNeutralWorldScript() : WorldScript("TeamNeutralWorldScript") { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        LoadModuleConfig();
    }
};

void AddSC_mod_team_neutral()
{
    new TeamNeutralWorldScript();
    new TeamNeutralPlayerScript();
    new TeamNeutralBattlefieldScript();
}