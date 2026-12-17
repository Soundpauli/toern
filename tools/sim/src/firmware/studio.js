import { emptyFilt } from "./const.js";

// Sidebar performances are fixed scores. NEW still uses the firmware genre generator.
// All five kits share the same lanes. Each tuple is [sixteenth, semitones, velocity].
export const STUDIO = [
  { slot:11, name:"Voltage", genre:"House", bpm:126, score:prism },
  { slot:12, name:"Velvet", genre:"Hip-hop", bpm:91, score:velvet },
  { slot:13, name:"Slipstream", genre:"Drum & Bass", bpm:174, score:slipstream },
  { slot:14, name:"Prism", genre:"Techno", bpm:136, score:voltage },
  { slot:15, name:"Tide", genre:"Ambient", bpm:76, score:tide },
];

// Keep the low end monophonic. Give longer voices room beyond the one-second gate.
export function studioFilters(demo) {
  const filters = Array.from({length:9}, (_,ch) => emptyFilt(ch));
  filters[6].trig = 0;
  filters[7].r = 8;
  filters[8].r = 10;
  filters[8].rel = 12;
  if (demo.score === voltage) filters[5].dlay = 24;
  if (demo.score === tide) {
    Object.assign(filters[7], {dlay:30, r:21, rel:20});
    Object.assign(filters[8], {r:27, rel:32});
  }
  return filters;
}

export function studioCells(demo) {
  const cells = Array(256*16).fill(null);
  for (let b=0; b<8; b++) {
    function lane(channel, events) {
      for (const [step, pitch = 0, velocity = 90] of events) {
        const index = (b*16+step-1)*16 + channel;
        if (step < 1 || step > 16 || cells[index]) throw new Error("Overlapping studio score");
        cells[index] = {channel, velocity, probability:100, condition:1, midiPitch:60+pitch};
      }
    }
    function drums(...lines) {
      lines.forEach((line, i) => {
        if (line.length !== 16) throw new Error("Expected sixteen steps");
        const levels = {X:119, x:97, o:76, '+':59, '-':39};
        lane(i+1, [...line].flatMap((mark,j) => mark === '.' ? [] : [[j+1,0,levels[mark]]]));
      });
    }
    demo.score(b, drums, lane);
  }
  return cells;
}

function voltage(b, drums, lane) {
  const turn = b%4 === 3, cut = b === 6;
  drums(cut ? "X...........X..." : turn ? "X...X...X.....x." : "X...X...X...X...",
    turn ? "....x......-x.+o" : "....x.......x...",
    cut ? "..o...o...o...o." : "o-..+..-o.+.o..+",
    turn ? "..o...o...x....." : "..o...o...o...x.",
    b%2 ? "...+..o..+....o." : ".+....o....+....");
  lane(6, cut ? [[3,-5,107],[11,-5]] : [[3,-5,105],[6,-5,79],[8,-5,98],[11,-5,106],[14,turn?-2:-5],[16,b%2?-7:2,75]]);
  lane(7, b%2 ? [[2,5],[5,7,69],[10,-5],[13,2,76],[16,5,64]] : [[4,7],[7,10,75],[10,7],[15,2,83]]);
  lane(8, cut ? [[1,-5,110],[9,0]] : turn ? [[7,-5],[11,0,73]] : [[b%2?12:2,-5,80]]);
}

function velvet(b, drums, lane) {
  const end = b%4 === 3;
  drums(["X.....x...X....o","X..o.....X....x.","X......x..X.....","X.....x..o....X."][b%4],
    end ? "....X.....-.X..+" : "....X.......X...",
    end ? "o.+.o.++o.+.o+ox" : "o.+.o..+o.+.o.-.",
    b%2 ? ".......o........" : "..............+.",
    end ? "...+.......o.o.." : "......+....o....");
  // Fm9 – Ebmaj7 (Gm9/Eb) – Dbmaj7 (Fm9/Db) – Cm9
  const root = [-7,-9,-11,-12][b%4], chord = [5,7,5,0][b%4];
  lane(6, [[1,root,105],[b%2?10:8,root+12,78],[end?15:11,root,98]]);
  lane(8, [[b%2?2:1,chord,108],[b%2?12:10,chord,70]]);
  lane(7, [
    [[4,12],[7,8,78],[12,7],[15,5,65]],
    [[3,10],[8,7],[11,3,69]],
    [[4,12],[7,8],[10,5,69],[14,3,81]],
    [[2,7],[6,3,75],[11,0],[b===7?16:14,b===7?3:-2,72]],
  ][b%4]);
}

function slipstream(b, drums, lane) {
  const roll = b%4 === 3, half = b === 6;
  drums(half ? "X.....o........." : ["X.........X.....","X..x......X....o","X......x..X.....","X.....x..X....o."][b%4],
    half ? "........X....-.." : roll ? "....X..+...oX.ox" : "....X..-.-..X...",
    roll ? "x.+.o.+.x.+.o+oo" : "x.o+o.+.x.o.o.+-",
    b%2 ? "..o...........o." : "......o....+....",
    b%2 ? ".+......o..+...." : "...o....+......+");
  const r = [-3,-3,-5,-7,-3,-8,-5,-7][b];
  lane(6, half ? [[1,r,112],[10,r]] : [[2,r,114],[6,r,96],[9,r+12,71],[11,r,109],[15,roll?-5:r+7,81]]);
  lane(7, b%2 ? [[1,12],[4,9],[7,4,74],[12,7],[16,9,66]] : [[3,4],[8,7,75],[14,9]]);
  lane(8, [[b%2?6:1, [9,9,7,9,9,9,7,9][b]-12,98]]);
}

function prism(b, drums, lane) {
  const turn = b%4 === 3;
  drums(turn ? "X...X...X...X..o" : "X...X...X...X...",
    turn ? "....X......+X..+" : "....X.......X...",
    "o..+o..-o+.+o..+", "..x...o...x...o.",
    b%2 ? "...o..+....o..+." : ".+.....o.+......");
  const bass = [-4,-4,-6,-6][b%4], chord = [8,8,6,6][b%4]-12;
  lane(6, [[3,bass,102],[6,bass+12,79],[8,bass,102],[11,bass,93],[14,bass+7,81],[16,turn?-6:bass,72]]);
  lane(8, b%2 ? [[2,chord,88],[7,chord,109],[12,chord,85]] : [[4,chord,110],[10,chord,91],[15,chord,73]]);
  lane(7, b%2 ? [[5,11,82],[8,8],[11,6,78],[14,3,84]] : [[2,3,71],[7,6],[12,8,89]]);
}

function tide(b, drums, lane) {
  const sparse = b === 0 || b === 7;
  drums(sparse ? "o..............." : "x.........+.....",
    sparse ? "................" : "........+.......",
    b%2 ? "..-...+......-.." : "......-.......+.",
    sparse ? "................" : "............-...",
    b%2 ? "....-..........-" : ".........-......");
  const root = [-6,-6,-10,-10,-11,-8,-6,-8][b];
  const chord = [-6,-6,-6,-6,-11,-8,-6,-8][b];
  lane(6, [[2,root,81],[b%2?12:10,root+7,69]]);
  lane(8, [[1,chord,116],[7,chord,89],[13,chord,78]]);
  lane(7, [
    [[3,6,97],[9,13,81],[15,8,65]], [[5,9],[12,4,78]],
    [[2,1],[8,6],[14,8,75]], [[4,9],[11,13,72]],
    [[3,4],[9,1,77],[14,9]], [[5,7],[12,11,75]],
    [[2,6],[7,13,79],[12,8]], [[4,4,84],[10,-1,69]],
  ][b]);
}
