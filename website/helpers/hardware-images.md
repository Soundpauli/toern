Hardware detail images are rendered from `board-explorer/assets/toern-models.zip`
(the desktop assembly). Run `python3 website/helpers/render-hardware.py`, open
http://127.0.0.1:3815/helpers/render-hardware.html and click **Render current model**.
The local server writes fifteen WebP files and their source/image SHA-256 hashes
to `assets/img/hardware-model-images.json`.

The header images add nominal 2.54 mm black plastic spacers around the exported
pin rows. Other component geometry comes directly from the assembly. Existing
photographs remain for Teensy, PSRAM, microSD and the microphone.
