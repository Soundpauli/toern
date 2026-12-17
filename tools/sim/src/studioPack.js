import JSZip from "jszip";
import { STUDIO, studioCells, studioFilters } from "./firmware/studio.js";
import { encodePatternFile } from "./firmware/patternFile.js";

export async function studioPack(readSample) {
  const zip = new JSZip();
  zip.file("README.txt", `TŒRN   /   S1–S5

Back up your card first. Merge kits and patterns into the card root.
Use free slots 11–15. Do not overwrite your own folders or merge existing
pattern banks. If those slots are taken, use a spare card with TŒRN installed.
Load a numbered pattern in DAT with sound settings on. Then open KIT,
select the matching number with encoder 4 and press encoder 1 to load.
Swap kits after loading a pattern to hear a different arrangement of sounds.

KIT / DAT
${STUDIO.map((d,i)=>`${d.slot}   S${i+1}   ${d.name}   /   ${d.genre}   /   ${d.bpm} BPM`).join("\n")}

1 Kick   2 Snare/clap   3 Closed hat   4 Open hat   5 Percussion
6 Bass (C2)   7 Keys (C4)   8 Chord / pad (C root)
Original synthesis. 44.1 kHz mono 16-bit PCM. Eight bars per pattern.
`);
  for (const demo of STUDIO) {
    const { slot, bpm } = demo;
    zip.file(`patterns/${slot}/${slot}.txt`, encodePatternFile(studioCells(demo),
      {bpm, filt:studioFilters(demo), packSlot:slot, patternFile:slot}));
    for (let ch=1; ch<=8; ch++) {
      const path = `kits/${slot}/${ch}.wav`;
      zip.file(path, readSample(path));
    }
  }
  return zip.generateAsync({type:"uint8array"});
}
