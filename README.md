这是一个将TEAM_NEUTRAL改造为玩家可选阵营的module，适用于AzerothCore。  
来自一位前中立熊猫人。

---
**简体中文** | **[English](README_EN.md)**

---

## 说明

原版3.35a巫妖王之怒无论是客户端还是服务端对于中立阵营的处理都不足以支持纯粹的中立角色进行游戏，直到5.0熊猫人种族的出现暴雪才在客户端中允许ChrRace.dbc第十四列“ALLIANCE”数值为2的种族出现在角色创建栏，而且并不能参与游戏核心玩法（来自一位前中立熊猫人）。本模块主要对中立阵营（TEAM_NEUTRAL）进行了逻辑完善，合法化了阵营枚举，提供了一套以战袍归属切换“联盟”、“部落”、“中立”立场的雇佣兵机制，中立角色在魔兽世界中交互的各项系统如战场、竞技场、随机本排队等功能机制现在处于完全可用的状态。

模块需要放入官方核心源码文件夹下的module目录下，使用模块提供的team-neutral-core.patch对核心进行patch后进行编译。

模块本身不自带可用的中立种族，需自行安装自定义种族的mod然后手动修改为中立阵营模板，需要手动修改的有的ChrRaces.dbc，FactionTemplate.dbc，SkillLineAbility.dbc和Faction.dbc（可选）。数据库相关的内容可以可以复用各个自定义种族mod的sql文件，手动为自定义种族解锁绑定部落或联盟种族的任务、装备、坐骑，单纯标明阵营限制的物品已经由核心补丁对中立种族放行。

模块对中立种族的判定只看服务端中ChrRace.dbc中第十四列“ALLIANCE”的数值，为“2”即认定中立种族角色。

为保证仓库整洁，team-neutral-core.patch核心补丁以外的数据库和自动化dbc修改工具可从[tools-neutral-race-for-azerothcore](https://github.com/PriorDesign/tools-neutral-race-for-azerothcore)仓库中找到。

---

## 功能

* TEAM_NEUTRAL现在可以被合法的进行阵营枚举，原版核心中指向ChrRaces.dbc中TeamID的阵营判定改为第十四列的Alliance（0、1、2）。
* 通过装备联盟、部落方各势力的战袍切换雇佣兵立场身份，决定战场排位、ICC与十字军试炼等强阵营关联副本的所属方。
* 中立阵营角色可以和其他任何阵营进行交互，包括组队、密语、好友申请等。客户端UI问题需要额外安装插件解决，“/w”等聊天指令不受影响。
* 中立角色现在有自己的频道体系，聊天频道等阵营关联的社交功能现在可以随雇佣兵立场而自动切换，含世界频道等玩家自建的组。
* 随机战场、竞技场对中立角色开放，以装备战袍决定加入的阵营。纯中立状态进入排位时随机分边，与联盟或部落组队时自动进入相应队列，混合队伍时除非服务器开启了允许混合战场/竞技场，否则会阻止排队。
* 中立角色有自己的随机副本队列，也可以使用战袍加入其他阵营的队列。
* 中立角色任会长的公会现在可以同时邀请联盟、部落的角色进入，而且不会触发登陆时的非相同阵营检测。
* ICC、十字军试炼和有强阵营机制的五人副本支持中立角色作为成员进入，作为队长、团长时需要装备战袍或者等待联盟或部落的队友先行激活副本。
* 中立阵营角色可以激活联盟和部落方所有的声望并推进任务。
* 野外机制上，中立角色按ChrRaces.dbc第三列绑定的FactionTemplate.dbc中敌意设定决定npc和阵营的敌对状态，目前只测试了对联盟部落双方友好、与野怪敌对的设定。
* 现在不能参与野外塔楼的争夺，也不会弹出任何提示和进度条。冬拥湖可以在有战袍的情况下正常参与，补充了完整的排队、提示和移出机制。
* 核心C++代码中阵营相关的潜在数组越界风险进行了修复。

以上功能均已经过测试。

---

## 存在问题

1. 中立种族的ChrRaces.dbc第十四列Alliance为2（也就是中立）时，创建选项会自动被3.35a客户端隐藏。证实可以通过UI修改或反汇编Wow.exe修复前有两种规避方式：客户端ChrRaces.dbc给中立种族分配0或1的阵营标识，服务端ChrRaces.dbc正常配置2中立阵营。提前建立好角色，然后对dbc进行修改。

2. PvP相关UI会缺省显示为部落。FactionTemplate.dbc第二列IdFaction（不影响中立阵营）设置0时能卡掉包括战场排位按钮图标在内的全部阵营标识，但是战场内鼠标扫过击杀的敌方玩家客户端会闪退，所以无论是在Faction.dbc中自建新的有声望条的阵营，还是使用原版银色盟约等玩家不可选的npc联盟阵营都会导致ui问题。需要等待新的界面修复插件ui。

3. 进入中立玩家十字军试炼团本的联盟和角色可能如允许跨阵营组队的团本一样看不到对立阵营装备的拾取，中立角色可以同时看到两边的装备。


---

## 使用方法
克隆仓库到核心源码根目录下的modules目录，给核心打patch，编译核心。

### **Patch：**
将克隆下来的mod-team-neutral文件夹下的team-neutral-core.patch文件移动到源码根目录，打开终端，运行如下命令。
```
git apply team-neutral-core.patch
```
### **编译：**
在azerothcore-wotlk源码根目录运行标准编译命令即可。
```
rm -rf build && mkdir build && cd build && \
cmake ../ -DCMAKE_INSTALL_PREFIX=$HOME/azeroth-server/ -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++ -DWITH_WARNINGS=1 -DTOOLS_BUILD=all -DSCRIPTS=static -DMODULES=static -DNOPCH=1 && \
make -j $(nproc) && make install
```
---
## 修改教程

分为dbc文件，mysql数据库，两部分。前者负责种族和阵营对外关系的底本，决定是否能和平相处，后者主要参与对阵营限定物品如任务、坐骑、装备的解锁。
考虑到与其他模块的兼容性，如果服务端的dbc文件是enUS的，那么最好保持。
[自动化工具传送门](https://github.com/PriorDesign/tools-neutral-race-for-azerothcore)，涵盖模块对三个dbc文件的全部修改需求，手动修改的话请继续阅读。

**注意！中立种族mod一定要已经编译通过、可用了再进行修改！**

### **dbc文件：**

请参考目前最完善的自定义种族制作教程，大体了解基本文件结构和每行每列作用后再进行操作。  
Hextv：[传送门](https://github.com/Hextv/Adding-a-New-Race-Step-by-Step-Tutorial-3.3.5)

主要涉及ChrRaces.dbc，FactionTemplate.dbc，Faction.dbc还有SkillLineAbility.dbc如果你需要同时学会通用语和兽人语的话。

**ChrRaces.dbc：**  

决定了该种族在底层引擎中的阵营归属、默认生物模板以及客户端建号界面的归类位置。需要修改的有两项，第三列FactionID，第 14 列的“alliance”。
第三列FactionID是派系模板id，决定了游戏内实际的敌对关系和友好范围。第 14 列的“alliance”是暴雪判定阵营的真实入口，0代表联盟、1代表部落、2代表中立，打了team-neutral-core.patch后服务端将依据这个数值而非传统的通用语、兽人语的1和7进行判定。
比如想定义一个对双方都友好的中立种族就在第三列的FactionID填一个在FactionTemplate.dbc中未被占用的新派系模板id,第十四列填2设定中立阵营。

**FactionTemplate.dbc：**  

储存着所有阵营的敌对关系模板。要实现中立种族需要新建自定义阵营模板（如 ID = 2500），用于定义中立角色在世界中的双边主城友好与野外怪物敌对规则。  
对联盟部落全部友善，只对野外怪物敌对可以直接使用这一列数据，导入时记得关闭MyDbcEditor的隐藏列功能。
```
`[2500, 1094, 72, 1, 6, 8, 0, 0, 0, 0, 469, 67, 0, 0]`
```
新增id=2500，第二列1094指向银色盟约，可以改成任何原版Faction.dbc中的阵营，或者自己于Faction.dbc中建立独属于新种族自己的主城声望，不影响实际敌对/友好关系。  
需要说明的是，第二列可以设定为不绑定任何派系的‘0’，在服务端中使用没问题，客户端dbc中使用时有可稳定复现的崩溃，战场内将鼠标指向未释放灵魂敌方玩家的“解除徽记”动作会让游戏崩溃。  

**SkillLineAbility.dbc：**  

决定了语言的可用性，否则即使.learn添加了通用语668/兽人语669技能看相关语言文本也还是乱码。  
这部分需要修改的只有一项，调整各技能的第四列RaceMask种族掩码，加上自定义种族的Bitmask即可。

### **数据库：**

操作前请先行备份数据库！
更深层次的阵营限定已经在核心patch中放行了，数据库中通过种族进行限定的内容可以按下列示意sql语句进行批量放行。解锁联盟内容将690替换成1101即可。
自定义种族的Bitmask掩码=2的（自定义种族的id-1）次幂，比如id=12的自定义种族其bitmask为2048。

解锁部落阵营的限定任务
```sql
UPDATE acore_world.quest_template
SET `AllowableRaces` = `AllowableRaces` |《自定义种族的Bitmask掩码》
WHERE `AllowableRaces` > 0 AND (`AllowableRaces` & 690) > 0;
```

解锁解锁部落阵营的物品阵营限定
```sql
UPDATE acore_world.item_template
SET `AllowableRace` = `AllowableRace` | 《自定义种族的Bitmask掩码》
WHERE `AllowableRace` > 0 AND (`AllowableRace` & 690) > 0;
```
