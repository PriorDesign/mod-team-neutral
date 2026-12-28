This is a module for AzerothCore that transforms TEAM_NEUTRAL into a playable faction.  
From a former Neutral Pandaren.

---
**[简体中文](README.md)** | **English**

---
## Description

In vanilla 3.3.5a Wrath of the Lich King, neither the client nor the server had sufficient support for neutral factions to allow a purely neutral character to play normally. It wasn't until the introduction of the Pandaren race in 5.0 that Blizzard allowed races with a value of 2 in the 14th column "ALLIANCE" of ChrRaces.dbc to appear on the character creation screen—and even then, they still couldn't participate in core gameplay mechanics (from a former Neutral Pandaren). This module primarily completes the logic for the neutral faction (TEAM_NEUTRAL), legalizes the faction enum, and provides a mercenary mechanism that switches between "Alliance", "Horde", and "Neutral" stances based on equipped tabards. Systems that neutral characters interact with in World of Warcraft—such as Battlegrounds, Arenas, and Random Dungeon queues—are now in a fully functional state.

The module needs to be placed under the `modules` directory of the official core source folder, patched using the `team-neutral-core.patch` provided by the module, and then compiled.

The module itself does not include ready-to-use neutral races; you need to install a custom race mod yourself and manually modify it into a neutral faction template. The files that require manual modification are `ChrRaces.dbc`, `FactionTemplate.dbc`, and `Faction.dbc` on both the server and local client. For database-related content, you can reuse the SQL files from various custom race mods to manually unlock quests, equipment, and mounts bound to Horde or Alliance races. Items that simply specify faction restrictions are already allowed for neutral races by the core patch.

To keep the repository clean, database and DBC modification tools outside of `team-neutral-core.patch` can be found in the [tools-neutral-race-for-azerothcore](https://github.com/PriorDesign/tools-neutral-race-for-azerothcore) repository（empty for now）.

---

## Features

* TEAM_NEUTRAL can now be legally enumerated as a faction; the faction check in the original core pointing to `TeamID` in `ChrRaces.dbc` has been changed to the 14th column `Alliance` (0, 1, 2).
* Switch mercenary stance identities by equipping tabards from various Alliance or Horde factions, determining the assigned side for Battleground queues and strongly faction-tied instances such as ICC and Trial of the Crusader.
* Neutral faction characters can interact with any other faction, including grouping, whispering, and friend requests. Client UI issues require an additional addon to resolve; chat commands like `/w` are unaffected.
* Neutral characters now have their own channel system. Faction-linked social features such as chat channels now automatically switch along with the mercenary stance, including player-created channels like World chat.
* Random Battlegrounds and Arenas are open to neutral characters; currently requires equipping a tabard to become a mercenary.
* Neutral characters have their own Random Dungeon queue, and can also use tabards to join the queues of other factions.
* Guilds led by a neutral character can now invite both Alliance and Horde characters simultaneously, without triggering the different-faction check upon login.
* ICC, Trial of the Crusader, and 5-man dungeons with strong faction mechanics support neutral characters entering as party/raid members. When acting as party or raid leader, you need to equip a tabard or wait for an Alliance or Horde teammate to activate the instance first.
* Neutral faction characters can activate all reputations and progress through quests for both the Alliance and Horde.
* Regarding open-world mechanics, neutral characters determine NPC and faction hostility based on the hostility settings in `FactionTemplate.dbc` bound to the 3rd column of `ChrRaces.dbc`. Currently, only settings friendly to both Alliance and Horde and hostile to wild monsters have been tested.
* Neutral characters currently cannot participate in capturing open-world towers, nor will any prompts or progress bars pop up. Wintergrasp can be participated in normally when wearing a tabard, with complete queuing, prompting, and removal mechanisms added.
* Potential faction-related array out-of-bounds risks in the core C++ code have been fixed.

All of the above features have been tested.

---

## Known Issues

1. When the 14th column `Alliance` of `ChrRaces.dbc` for a neutral race is set to 2 (i.e., Neutral), the creation option is automatically hidden by the 3.3.5a client. Until this is fixed via UI modifications or disassembling `Wow.exe`, there are two workarounds: assign a faction flag of 0 or 1 to the neutral race in the client's `ChrRaces.dbc` while configuring 2 (Neutral faction) normally in the server's `ChrRaces.dbc`, or create the character in advance and then modify the DBC files.

2. PvP-related UI defaults to displaying as Horde. Setting the 2nd column `IdFaction` in `FactionTemplate.dbc` to 0 (which does not affect the neutral faction) hides all faction icons including the Battleground queue button icon, but causes the client to crash when hovering the mouse over slain enemy players inside a Battleground. Therefore, whether creating a new faction with a reputation bar in `Faction.dbc` or using a vanilla unplayable Alliance NPC faction like The Silver Covenant, UI display issues will occur. This awaits a new interface addon to fix the UI.

3. Alliance and Horde players entering a neutral player's Trial of the Crusader raid may not be able to see loot drops belonging to the opposing faction, similar to when cross-faction raids are enabled.

---

## Modification Guide

Divided into two parts: DBC files and MySQL database. The former handles the baseline of race and faction external relations (determining whether they can coexist peacefully), while the latter mainly deals with unlocking faction-restricted content such as quests, mounts, and equipment.

**Note! Make sure your custom race mod compiles and works properly before making any modifications!**

### **DBC Files:**

Please refer to the most comprehensive custom race creation tutorial currently available:  
Hextv: [Portal](https://github.com/Hextv/Adding-a-New-Race-Step-by-Step-Tutorial-3.3.5)

Once you have a general understanding of the basic file structures and the role of each row and column, you can start modifying your existing custom race.  
This mainly involves `ChrRaces.dbc`, `FactionTemplate.dbc`, `Faction.dbc`, and `SkillLineAbility.dbc` (if you want to learn both Common and Orcish simultaneously).

**ChrRaces.dbc:**  
Determines the race's faction affiliation in the underlying engine, default creature template, and placement on the client character creation screen. Modifying an already completed custom race mod is relatively straightforward.  
The 3rd column, `FactionID`, is the faction template ID, which determines actual hostility relationships in-game; fill in the newly added ID from `FactionTemplate.dbc` to define the character's friendly scope.  
The 14th column, `alliance`, is Blizzard's true entry point for faction determination: 0 represents Alliance, 1 represents Horde, and 2 represents Neutral. The server now relies on this value to handle faction checks.

**FactionTemplate.dbc:**  
Stores the hostility relationship templates for all factions. To implement a neutral race, you need to create a custom faction template (e.g., ID = 2500) to define the rules for neutral characters being friendly to both Alliance and Horde capital cities while remaining hostile to wild monsters in the open world.  
For example, the row `[2500, 0, 72, 1, 6, 8, 0, 0, 0, 0, 469, 67, 0, 0]` has ID = 2500, is friendly to both Alliance and Horde, and is only hostile to wild monsters.  
Using 0 in the 2nd column works fine on the server, but using it in the client DBC will crash the game when hovering over corpses to "Remove Insignia". Therefore, either point it to an existing faction in vanilla `Faction.dbc` or create your own city reputation in `Faction.dbc`—this does not affect actual hostility.  
For instance, `[2500, 1094, 72, 1, 6, 8, 0, 0, 0, 0, 469, 67, 0, 0]`, where 1094 is the vanilla Silver Covenant faction, will not affect friendly relationships with either the Alliance or Horde.

**SkillLineAbility.dbc:**  
Determines language usability; otherwise, even if Common/Orcish are added via `.learn`, viewing text in those languages will still appear as gibberish.  
Only one item needs to be modified here: add the new race to the race bitmask in the 4th column.

### **Database:**

A simple approach is as follows:

Unlock quests restricted to the Horde faction:
```sql
UPDATE acore_world.quest_template
SET `AllowableRaces` = `AllowableRaces` | <Custom Race Bitmask>
WHERE `AllowableRaces` > 0 AND (`AllowableRaces` & 690) > 0;
```

Unlock item faction restrictions for the Horde faction:
```sql
UPDATE acore_world.item_template
SET `AllowableRace` = `AllowableRace` | <Custom Race Bitmask>
WHERE `AllowableRace` > 0 AND (`AllowableRace` & 690) > 0;
```
