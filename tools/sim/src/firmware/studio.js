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
  if (demo.score === voltage) filters[8].dlay = 26;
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
  const strip = b === 6, turnaround = b === 7;
  drums(turnaround ? "X...X...X......." : "X...X...X...X...",
    strip ? "................" : "....o.......x...",
    "o..-..+.o..-..+.",
    strip ? "......+.......+." : "..o...o...x...o.",
    b%2 ? ".......+......-." : "...+.......-....");
  // A low F pedal leaves the kick transient clear. Accents shift over the same pitch.
  lane(6, strip ? [[3,-7,84],[11,-7,84]] :
    [[3,-7,95],[7,-7,79],[11,-7,98],[15,-7,turnaround?55:82]]);
  lane(7, b%2 ? [[1,-7,85],[7,-7,62],[11,-7,77]] :
    [[1,-7,86],[7,-7,69],[13,-7,78]]);
  if ([1,3,5,7].includes(b)) lane(8, [[turnaround?9:15,-7,turnaround?93:64]]);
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
  const answer = b%2 === 1, drop = b === 6, fill = b === 7;
  drums(drop ? "X..............." : answer ? "X......o.X......" : "X.........X.....",
    drop ? "........X......." : fill ? "....X..-..+.X.ox" :
    answer ? "....X.....-.X..." : "....X..-....X...",
    drop ? "..+.......+....." : answer ? "o.+-x.o.o..+x.o-" : "x.o.o.+-x.o.o.+.",
    answer ? "..............o." : "......+.........",
    fill ? ".........o.-...o" : answer ? "...-.......+...." : ".........-......");
  // F sub, answered by Ab and Eb. Leave the last beat clear for the chopped snare.
  if (drop) lane(6, [[1,-7,115],[11,0,85]]);
  else if (answer) lane(6, [[2,-4,104],[6,-4,78],[10,-9,111],...(fill?[]:[[15,-9,83]])]);
  else lane(6, [[1,-7,116],[7,5,85],[11,-7,113],[14,0,80]]);
  if (answer) lane(7, [[1,3,87],[7,0,66],[fill?11:13,-2,76]]);
  else if (!drop) lane(7, [[1,5,94],[9,0,67]]);
  if ([0,3,6].includes(b)) lane(8, [[b===3?9:1,b===3?-9:-7,drop?103:78]]);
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
