# SPDX-License-Identifier: MPL-2.0
"""menu_test.py HOST_EXE OUTDIR: works through the home screen, a game, the save states and the piano, and saves pictures
to OUTDIR/{menus,play,piano}.png. The three parts run at the same time."""
import glob, os, subprocess, sys
exe, out = sys.argv[1:]
here = os.path.dirname(os.path.abspath(__file__))
KEY = dict(U="8", D="4", L="1", R="10", A="4000000", B="1000000", S="100", E="20",
           HOME="0:1", SEL="0:2", PLAY="0:4", SAVE="0:8", REC="0:10", DOWN="0:20", UP="0:40", ARP="0:80")
class Script:
    def __init__(self, name): self.name, self.t, self.ev, self.letter = name, 50, [], 0
    def k(self, *names):
        for n in names: self.ev += [f"{self.t}:{KEY[n]}", f"{self.t+4}:0:0"]; self.t += 9
        return self
    def turn(self, n): self.ev.append(f"{self.t}:turn={n}"); self.t += 25; return self
    def shot(self, wait=12): self.t += wait; self.ev.append(f"{self.t}:shot"); self.t += 4; return self
    def hold(self, keys, n): self.ev += [f"{self.t}:{keys}", f"{self.t+n}:0:0"]; self.t += n + 2; return self
    def off(self): self.ev.append(f"{self.t}:off"); self.t += 30; return self
    def code(self, s):
        for c in s:
            n = "APZLGITYEOXUKSVN".index(c)
            while self.letter != n: self.k("R"); self.letter = (self.letter + 1) % 16
            self.k("A")
        return self
    def start(self):
        d = f"{out}/{self.name}"; os.makedirs(d, exist_ok=True)
        for f in glob.glob(d + "/s*.565"): os.remove(f)
        self.p = subprocess.Popen([exe, d, str(self.t / 60 + 1), "44", "5", *self.ev], stdout=subprocess.PIPE, text=True)
    def end(self):
        text = self.p.communicate()[0].strip(); print(self.name + ":", text.replace("\n", " | "), "exit", self.p.returncode)
        subprocess.run([sys.executable, here + "/../tools/lcdsheet.py", f"{out}/{self.name}.png", "5", "1", *sorted(glob.glob(f"{out}/{self.name}/s*.565"))], check=True)
        return self.p.returncode or "underruns 0," not in text and self.name == "menus" or "bad opcode -1" not in text

m = Script("menus")
m.shot().turn(5).shot().k("A").shot()                                     # Game Genie
m.k("A", "D", "D", "A").shot().k("U", "U", "U", "U", "U").shot().k("A")     # two cheats on; wraps round to code 1
m.code("SXIO").shot().k("S").shot(); m.t += 125                            # too short
m.code("PO").shot().k("S").shot().k("B")                                   # a good one
m.turn(-3).k("A").k("R", "R", "R", "D").shot().k("B", "U", "A").shot(30)     # stages, then the wheel of games
m.turn(1).shot(30).turn(3).shot(30).k("A", "D", "D", "A").shot().k("B")     # Goes Underground has fewer stages
m.turn(1).k("A").turn(5).shot(20).turn(4).shot(20).k("A").shot(20)          # characters
m.turn(-2).k("A").shot().k("A").shot(6)                                     # no save there
p = Script("play")
p.turn(3).k("A").turn(9).k("A").turn(2).k("A", "D", "D", "A").k("A").shot(260)     # Goomba, stage 1-3
p.hold("10", 60).k("SAVE").shot(20).hold("1000010", 60).hold("5000010", 25).shot(1).k("REC").shot(5)
p.k("UP").shot(5).hold("10", 40).k("SAVE"); p.t += 20
p.k("HOME").shot(20).turn(5).k("A").shot().k("D", "D", "SAVE"); p.t += 20                # slots 1 and 2 full, now 3 as well
p.shot().off().shot().turn(4).k("A", "D").shot().k("A").shot(30)                         # power off and on, load slot 2
p.hold("1000010", 40).shot(1).k("HOME").turn(5).k("A").shot().k("B").turn(2).shot(20)
n = Script("piano")
n.k("A"); n.t += 200
n.k("S"); n.t += 240
n.hold("10", 30).shot(1).k("HOME"); n.t += 60
n.k("ARP").shot(2); n.t += 60
def chord(keys, n_): n.ev += [f"{n.t}:{keys}", f"{n.t+8}:shot", f"{n.t+n_}:0:0"]; n.t += n_ + 6
n.shot(); chord("80", 20); chord("880", 20); chord("4000881", 30); n.turn(1); chord("80880", 40); n.k("PLAY").shot().turn(1).k("PLAY").shot().k("HOME").shot(20)
n.k("HOME").shot(30)
for s in (m, p, n): s.start()
sys.exit(any([s.end() for s in (m, p, n)]))
