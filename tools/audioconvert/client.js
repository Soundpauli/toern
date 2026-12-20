import { FFmpeg } from "./classes.js";

let loading;
let nextJob = 0;

function getFfmpeg() {
  if (!loading) {
    const ffmpeg = new FFmpeg();
    loading = ffmpeg.load({
      classWorkerURL: new URL("./worker.js", import.meta.url).href,
      coreURL: new URL("./ffmpeg-core.js", import.meta.url).href,
      wasmURL: new URL("./ffmpeg-core.wasm", import.meta.url).href,
    }).then(() => ffmpeg).catch(error => {
      ffmpeg.terminate();
      loading = null;
      throw error;
    });
  }
  return loading;
}

export async function transcodeAudio(file) {
  const ffmpeg = await getFfmpeg();
  const id = nextJob++;
  const extension = file.name.split(".").pop().toLowerCase();
  const input = `input-${id}.${extension}`;
  const output = `output-${id}.wav`;
  await ffmpeg.writeFile(input, new Uint8Array(await file.arrayBuffer()));
  try {
    const result = await ffmpeg.exec([
      "-i", input, "-map", "0:a:0", "-map_metadata", "-1",
      "-ac", "1", "-ar", "44100", "-c:a", "pcm_s16le",
      "-fflags", "+bitexact", "-f", "wav", output,
    ]);
    if (result !== 0) throw new Error("Could not decode audio: " + file.name);
    const bytes = await ffmpeg.readFile(output);
    return new File([bytes], file.name.replace(/\.[^.]+$/, ".wav"), { type: "audio/wav" });
  } finally {
    await Promise.allSettled([ffmpeg.deleteFile(input), ffmpeg.deleteFile(output)]);
  }
}
