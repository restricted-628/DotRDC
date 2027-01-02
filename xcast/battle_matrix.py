"""Local Xcast battle gate. No test startup or profiling in regular builds.

python3 -B xcast/battle_matrix.py plan > /tmp/battles.csv
python3 -B xcast/battle_matrix.py prepare 4 0 /tmp/case
The second argument is a physical model, not a card. Copy the generated
source tree over a disposable project clone and build Release there.
python3 -B xcast/battle_matrix.py report 4 0 /tmp/guest.log
For a specific matchup pass --defender-card to both commands. For example,
Blue-Eyes vs Red-Eyes in Crush uses prepare 9 0 /tmp/crush --defender-card 7
and report 9 0 /tmp/crush.log --defender-card 7. Force the 3D arena only,
leaving board terrain and duel rules unchanged. Keep custom logs separate.
Save one guest log per default case in a directory for this build, e.g. 4-0.log.
python3 -B xcast/battle_matrix.py coverage /tmp/logs > /tmp/results.csv
Reports include timing by battle phase when the log supplies it.
Coverage exits 1 until every case passes. Use a fresh log directory per build.
"""
import argparse
import csv
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]


def roster():
    sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
    from prepare_duel_actors import Iso, ELF, digest, image_reader
    disc = json.loads((ROOT / "xcast/local.json").read_text())["disc"]
    with open(disc, "rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        if digest(elf) != ELF or iso.find("DATA/MONSTER.MRG")[1] != 683 << 20:
            raise ValueError("Unexpected source disc")
        cards = struct.unpack("<854H", image_reader(elf)(0x2cd8a0, 1708))
    if sorted(cards) != list(range(854)):
        raise ValueError("Unexpected model mapping")
    return [cards.index(i) for i in range(683)]


def pair(cards, physical, defender_card=None):
    attacker = cards[physical]
    if defender_card is not None:
        if defender_card not in cards:
            raise ValueError("Defender has no battle model")
        return attacker, defender_card
    return attacker, 156 if attacker != 156 else 0


# Measure complete flip intervals on the game thread. No per-frame console I/O.
# Keep the entire active battle including the attack and defeat animation.
PROBE = r"""
    if(SzGame_GetMode(0)==1) {
        static unsigned prev, start, last_vbl, frames, missed, peak, active, below29;
        static struct { unsigned count, us, late, peak; } phases[256];
        extern int battleLoadedStage;
        const unsigned step = duelState.b[0xd38];
        if(step == 5 && battleLoadedStage == TEST_STAGE) {
            unsigned now = (unsigned)timer_us_gettime64();
            unsigned vbl = dotr_game_refresh_count();
            if(!active) { start=now; active=1; }
            else {
                unsigned dt=now-prev;
                if(dt > 1000000u/29u) ++below29;
                if(dt>peak) peak=dt;
                const unsigned phase=duelState.b[0xd39];
                ++phases[phase].count;
                phases[phase].us+=dt;
                if(dt>phases[phase].peak) phases[phase].peak=dt;
                if(vbl-last_vbl>2) {
                    ++missed;
                    ++phases[phase].late;
                }
                ++frames;
            }
            prev=now;
            last_vbl=vbl;
        } else if(active && step==6) {
            printf("BattleGate stage=%d model=%d frames=%u us=%u late=%u max=%u\n",
                   TEST_STAGE,TEST_MODEL,frames,prev-start,missed,peak);
            printf("BattleBudget below29=%u\n",below29);
            for(unsigned i=0;i<256;++i)
                if(phases[i].count)
                    printf("BattlePhase id=%u frames=%u us=%u late=%u max=%u\n",
                           i,phases[i].count,phases[i].us,phases[i].late,phases[i].peak);
            active=0;
        }
    }
"""


def prepare(stage, physical, target, cards, defender_card=None):
    attacker, defender = pair(cards, physical, defender_card)
    target.mkdir(parents=True, exist_ok=False)
    def edit(name, *edits):
        text = (ROOT / name).read_text()
        for old, new in edits:
            if text.count(old) != 1:
                raise ValueError(f"Unrecognized test anchor {name} {old[:35]}")
            text = text.replace(old, new)
        out = target / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text('#define DOTR_BOOT_LESSON 1\nextern int printf(const char *, ...);\n'+text)
    edit('src/core/main.c',
         ('    SzGame_SetFrameSpeed(dotr_native_game_flip());',
          '    SzGame_SetFrameSpeed(dotr_native_game_flip());' +
          PROBE.replace('TEST_STAGE',str(stage)).replace('TEST_MODEL',str(physical))),('#include "common.h"','#include "common.h"\n#include "dreamcast/practice_mode.h"\n#include "dreamcast/game_clock.h"\n#include <arch/timer.h>'),
('    Taku_Camp_Go_Practice_Duel(0);',r'''    SzGame_SetMenuNum(1,1);
    SzGame_SetMenuNum(2,0);
    SzGame_SetMenuNum(3,1100);
    SzGame_SetMenuNum(4,1001);
    SzGame_SetMenuNum(28,3);
    SzGame_SetMenuNum(29,3);
    SzData_SetupFromConstDeck(0,41);
    SzData_SetupFromConstDeck(1,18);
    SzData_SetOption(0,1,1);
    extern void dotr_game_push_duel(int); dotr_game_push_duel(0);'''),('        SzGame_ModeAct();',r'''        SzGame_ModeAct();
        if(SzGame_GetMode(0)==1) {
           static unsigned frame,last=999,previous=999;
           unsigned step=duelState.s.step,arena=duelState.b[0xd38],phase=duelState.b[0xd39];
           static int added;
           if(step==0x0e && !added){
               added=1;
               SzDuel_AddUnit(0,3,5,ATTACK_ID,0);
               SzDuel_AddUnit(1,3,4,DEFEND_ID,0);
               for(int side=0;side<2;side++) SzDuel_SetUnitStatus(side,1,4,1);
               printf("Arena board actors=%d,%d option=%d tutorial=%d\n",SzDuel_GetUnitCardNo(0,1),SzDuel_GetUnitCardNo(1,1),SzData_GetOption(0,1),TaTuto_IsTuto(0));
           }
           if(step!=last || previous!=arena*256+phase || !(frame%60)){
             printf("Arena tick=%u step=%x stage=%u phase=%u owner=%d lp=%d,%d cursor=%d,%d\n",frame,step,arena,phase,SzDuel_GetTurnOwner(),SzDuel_GetLP(0),SzDuel_GetLP(1),duelState.b[0x33d],duelState.b[0x33e]);
             last=step; previous=arena*256+phase;
           }
           frame++;
        }'''.replace('ATTACK_ID',str(attacker)).replace('DEFEND_ID',str(defender))))
    edit('src/game/szgame.c',('if ((practice_from == 11 && keep == 0)', 'if ((practice_from == -3 && keep == 0) || (practice_from == 11 && keep == 0)'),('if (practice_from == -3 && board_request == DOTR_SETUP_FIRST_PRACTICE)', 'if (practice_from == -3 && board_request == DOTR_SETUP_DUEL)'))
    edit('src/system/szpad.c',('#include "szpad_maple.inc"',r'''#include "dreamcast/pad.h"
#include "dreamcast/maple_controls.h"
static int trial_pad(int i,struct dotr_pad_sample *s){
    static unsigned visits,done;
    int valid=dotr_pad_sample(i,s);
    if(valid && i==0 && SzGame_GetMode(0)==1){
        int step=duelState.s.step,z=duelState.b[0x33e];
        if(duelState.b[0xd38])done=1;
        if(!done && (visits++%24)<2){
           if(step==0x18) s->buttons|=z>5 ? DOTR_KEY_UP : DOTR_KEY_A;
           else if(step==0x1d) s->buttons|=z>4 ? DOTR_KEY_UP : DOTR_KEY_A;
           else if(step<0x18 || step==0x1b) s->buttons|=DOTR_KEY_A;
        }
    }
    return valid;
}
#define dotr_pad_sample(i,s) trial_pad((i),(s))
#include "szpad_maple.inc"'''))
    edit('src/duel/szduel_act.c', ('field = func_001E22B0(me[0x33D], me[0x33E]);',
                                  f'field = {stage};'))


def report(stage, physical, log, cards, defender_card=None):
    a, b = pair(cards, physical, defender_card)
    board = f"Arena board actors={a},{b} option=1 tutorial=0"
    match = re.findall(rf"BattleGate stage={stage} model={physical} frames=(\d+) us=(\d+) late=(\d+) max=(\d+)", log)
    if (log.count("Arena board actors=") != 1 or log.count(board) != 1 or
            log.count("BattleGate ") != 1 or len(match) != 1 or
            log.index(board) > log.index("BattleGate ") or
            not re.search(r"step=18 stage=0 phase=\d+\b", log.split("BattleGate ")[-1]) or
            re.search("panic|native scene stopped|out of PVR memory|exception", log, re.I)):
        raise ValueError("Incomplete battle, wrong participants or runtime failure")
    frames, elapsed, late, peak = map(int, match[0])
    if not (frames and peak and peak <= elapsed <= frames * peak and late <= frames):
        raise ValueError("Invalid timing counters")
    # Distinguish the nominal NTSC two-refresh cadence from a literal 30.0 Hz.
    result = dict(stage=stage, physical=physical, attacker=a, defender=b, frames=frames,
                  average_fps=round(1_000_000 * frames / elapsed, 3),
                  missed_intervals=late, worst_us=peak,
                  meets_30fps=not late and frames * 1_000_000 >= 30 * elapsed)

    # Count individual slow intervals independently of refresh alignment.
    if "BattleBudget " in log:
        budgets = re.findall(r"BattleBudget below29=(\d+)\b", log)
        if len(budgets) != 1 or log.count("BattleBudget ") != 1:
            raise ValueError("Invalid battle budget")
        slow = int(budgets[0])
        limit = 1_000_000 // 29
        if (slow > frames or bool(slow) != (peak > limit) or
                elapsed > slow * peak + (frames - slow) * limit or
                (slow and elapsed < peak + (slow - 1) * (limit + 1))):
            raise ValueError("Inconsistent battle budget")
        result["frames_below_29fps"] = slow

    # Older logs contain only the full encounter. Reject partial phase data
    # so an interrupted log can never hide a slow portion of the attack.
    if "BattlePhase " in log:
        rows = re.findall(r"BattlePhase id=(\d+) frames=(\d+) us=(\d+) late=(\d+) max=(\d+)", log)
        phases = {}
        for row in rows:
            phase, count, us, missed, worst = map(int, row)
            if (phase >= 256 or phase in phases or not count or not worst or
                    not worst <= us <= worst * count or missed > count):
                raise ValueError("Invalid battle phase")
            phases[phase] = dict(phase=phase, frames=count, elapsed_us=us,
                                 average_fps=round(1_000_000 * count / us, 3),
                                 missed_intervals=missed, worst_us=worst)
        if (len(phases) != log.count("BattlePhase ") or
                sum(r["frames"] for r in phases.values()) != frames or
                sum(r["elapsed_us"] for r in phases.values()) != elapsed or
                sum(r["missed_intervals"] for r in phases.values()) != late or
                max(r["worst_us"] for r in phases.values()) != peak):
            raise ValueError("Battle phase totals disagree with encounter")
        result["phases"] = list(phases.values())
    return result


def coverage(directory, cards, output):
    """Build a complete checklist, retaining failures and missing cases."""
    if not directory.is_dir():
        raise ValueError(f"Expected guest log directory {directory}")
    writer = csv.DictWriter(output, fieldnames=[
        "stage", "physical", "attacker", "defender", "status", "frames",
        "average_fps", "missed_intervals", "frames_below_29fps", "worst_us", "meets_30fps", "error"
    ])
    writer.writeheader()
    counts = dict(untested=0, incomplete=0, slow=0, passed=0)
    for stage in range(10):
        for physical in range(len(cards)):
            attacker, defender = pair(cards, physical)
            row = dict(stage=stage, physical=physical, attacker=attacker,
                       defender=defender, status="untested")
            path = directory / f"{stage}-{physical}.log"
            if path.is_file():
                try:
                    timing = report(stage, physical, path.read_text(errors="replace"), cards)
                except ValueError as exc:
                    row.update(status="incomplete", error=str(exc))
                else:
                    timing.pop("phases", None)
                    row.update(timing, status="passed" if timing["meets_30fps"] else "slow")
            counts[row["status"]] += 1
            writer.writerow(row)
    return counts


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    sub = cli.add_subparsers(dest="action", required=True)
    sub.add_parser("plan")
    sub.add_parser("coverage").add_argument("path", type=Path)
    for cmd in ["prepare", "report"]:
        parser = sub.add_parser(cmd)
        parser.add_argument("stage", type=int, choices=range(10))
        parser.add_argument("physical", type=int, choices=range(683), metavar="MODEL")
        parser.add_argument("path", type=Path)
        parser.add_argument("--defender-card", type=int, metavar="CARD",
                            help="defending card ID, independent of the attacker's physical model ID")
    args = cli.parse_args()
    cards = roster()
    if args.action == "plan":
        print("stage,physical,attacker,defender")
        for stage in range(10):
            for model in range(683):
                print(stage, model, *pair(cards, model), sep=",")
    elif args.action == "coverage":
        totals = coverage(args.path, cards, sys.stdout)
        print(json.dumps(totals), file=sys.stderr)
        sys.exit(0 if totals["passed"] == 6830 else 1)
    elif args.action == "prepare":
        prepare(args.stage, args.physical, args.path, cards, args.defender_card)
    else:
        print(json.dumps(report(args.stage, args.physical, args.path.read_text(errors="replace"), cards, args.defender_card)))
