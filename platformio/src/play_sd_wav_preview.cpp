/* Audio Library for Teensy 3.X
 * Copyright (c) 2014, Paul Stoffregen, paul@pjrc.com
 *
 * Development of this audio library was funded by PJRC.COM, LLC by sales of
 * Teensy and Audio Adaptor boards.  Please support PJRC's efforts to develop
 * open source software by purchasing Teensy or other PJRC products.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice, development funding notice, and this permission
 * notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include <Arduino.h>
#include <string.h>
#include "play_sd_wav_preview.h"
#include "toern_release.h"
#include "spi_interrupt.h"

// SET_WAV whole-file audition fills the matrix from the samples already read
// for playback, so browsing does not wait on a second SD pass. Other players
// leave these weak defaults in place.
extern "C" bool toernPreviewPeaksWanted() __attribute__((weak));
extern "C" void toernPreviewPeaksBegin(uint32_t frames) __attribute__((weak));
extern "C" void toernPreviewPeakSample(int16_t sample) __attribute__((weak));
extern "C" bool toernPreviewPeaksWanted() { return false; }
extern "C" void toernPreviewPeaksBegin(uint32_t) {}
extern "C" void toernPreviewPeakSample(int16_t) {}


#define STATE_DIRECT_8BIT_MONO		0  // playing mono at native sample rate
#define STATE_DIRECT_8BIT_STEREO	1  // playing stereo at native sample rate
#define STATE_DIRECT_16BIT_MONO		2  // playing mono at native sample rate
#define STATE_DIRECT_16BIT_STEREO	3  // playing stereo at native sample rate
#define STATE_CONVERT_8BIT_MONO		4  // playing mono, converting sample rate
#define STATE_CONVERT_8BIT_STEREO	5  // playing stereo, converting sample rate
#define STATE_CONVERT_16BIT_MONO	6  // playing mono, converting sample rate
#define STATE_CONVERT_16BIT_STEREO	7  // playing stereo, converting sample rate
#define STATE_PARSE1			8  // looking for 20 byte ID header
#define STATE_PARSE2			9  // looking for 16 byte format header
#define STATE_PARSE3			10 // looking for 8 byte data header
#define STATE_PARSE4			11 // ignoring unknown chunk after "fmt "
#define STATE_PARSE5			12 // ignoring unknown chunk before "fmt "
#define STATE_PAUSED			13
#define STATE_STOP			14

void AudioPlaySdWavPreview::begin(void)
{
	state = STATE_STOP;
	state_play = STATE_STOP;
	data_length = 0;
	if (block_left) {
		release(block_left);
		block_left = NULL;
	}
	if (block_right) {
		release(block_right);
		block_right = NULL;
	}
}


// The card lookup and the file close run with the mix still playing. Holding the
// audio interrupt off across either one drops a block of Main as well as the
// preview, which is the click heard on the left when 2-CH is M+P. The player is
// stopped first, so its interrupt does not touch the card during the lookup.
// Only the hand-over, a pointer swap, is guarded.
bool AudioPlaySdWavPreview::play(const char *filename, bool native16Only)
{
	stop();
	total_length = bytes2millis = 0;
	native16_only = native16Only;
	File opened = SD.open(filename);
	if (!opened) return false;
	bool irq = false;
	if (NVIC_IS_ENABLED(IRQ_SOFTWARE)) {
		NVIC_DISABLE_IRQ(IRQ_SOFTWARE);
		irq = true;
	}
#if defined(HAS_KINETIS_SDHC)
	if (!(SIM_SCGC3 & SIM_SCGC3_SDHC)) AudioStartUsingSPI();
#else
	AudioStartUsingSPI();
#endif
	wavfile = static_cast<File&&>(opened);
	pcmRing = nullptr;
	buffer_length = 0;
	buffer_offset = 0;
	state_play = STATE_STOP;
	data_length = 20;
	header_offset = 0;
	state = STATE_PARSE1;
	if (irq) NVIC_ENABLE_IRQ(IRQ_SOFTWARE);
	return true;
}

// RAM cuts and complete files share the same outputs, preview fader and fade.
// The caller owns the sample memory until stop() or natural completion.
void AudioPlaySdWavPreview::playPcm(const int16_t *samples, uint32_t frames)
{
	stop();
	if (!samples || !frames) return;
	const bool irq = NVIC_IS_ENABLED(IRQ_SOFTWARE);
	if (irq) NVIC_DISABLE_IRQ(IRQ_SOFTWARE);
	pcm = samples;
	pcmRing = nullptr;
	total_length = data_length = frames * 2;
	bytes2millis = uint32_t(4294967296000.0 / AUDIO_SAMPLE_RATE_EXACT) >> 1;
	state_play = state = STATE_DIRECT_16BIT_MONO;
	if (irq) NVIC_ENABLE_IRQ(IRQ_SOFTWARE);
}

void AudioPlaySdWavPreview::playPcmLive(const int16_t *ring, uint32_t capacityFrames,
                                        volatile uint32_t *writtenFrames, volatile uint32_t *playedFrames,
                                        volatile bool *eof)
{
	stop();
	if (!ring || !capacityFrames || !writtenFrames || !playedFrames || !eof) return;
	const bool irq = NVIC_IS_ENABLED(IRQ_SOFTWARE);
	if (irq) NVIC_DISABLE_IRQ(IRQ_SOFTWARE);
	pcm = nullptr;
	pcmRing = ring;
	pcmRingCapacity = capacityFrames;
	pcmWritten = writtenFrames;
	pcmPlayedOut = playedFrames;
	pcmEof = eof;
	pcmPlayedFrames = 0;
	*playedFrames = 0;
	total_length = data_length = 0;
	bytes2millis = uint32_t(4294967296000.0 / AUDIO_SAMPLE_RATE_EXACT) >> 1;
	state_play = state = STATE_DIRECT_16BIT_MONO;
	if (irq) NVIC_ENABLE_IRQ(IRQ_SOFTWARE);
}

void AudioPlaySdWavPreview::stop(void)
{
	bool irq = false;
	if (NVIC_IS_ENABLED(IRQ_SOFTWARE)) {
		NVIC_DISABLE_IRQ(IRQ_SOFTWARE);
		irq = true;
	}
	const bool active = state != STATE_STOP;
  if (active) releaseFrom = lastOutput;
  lastOutput = 0;
	const bool fromRam = pcm != nullptr || pcmRing != nullptr;
	pcm = nullptr;
	pcmRing = nullptr;
	pcmWritten = nullptr;
	pcmPlayedOut = nullptr;
	pcmEof = nullptr;
	if (active) {
		audio_block_t *b1 = block_left;
		block_left = NULL;
		audio_block_t *b2 = block_right;
		block_right = NULL;
		state = STATE_STOP;
		if (b1) release(b1);
		if (b2) release(b2);
	}
	if (irq) NVIC_ENABLE_IRQ(IRQ_SOFTWARE);
	if (!active || fromRam) return;
	wavfile.close();
#if defined(HAS_KINETIS_SDHC)
	if (!(SIM_SCGC3 & SIM_SCGC3_SDHC)) AudioStopUsingSPI();
#else
	AudioStopUsingSPI();
#endif
}

void AudioPlaySdWavPreview::togglePlayPause(void) {
	// take no action if wave header is not parsed OR
	// state is explicitly STATE_STOP
	if(state_play >= 8 || state == STATE_STOP) return;

	// toggle back and forth between state_play and STATE_PAUSED
	if(state == state_play) {
		state = STATE_PAUSED;
	}
	else if(state == STATE_PAUSED) {
		state = state_play;
	}
}

void AudioPlaySdWavPreview::update(void)
{
	int32_t n;
	bool monoAtEnd = false;

	// only update if we're playing and not paused
	if (state == STATE_STOP || state == STATE_PAUSED) {
    if (releaseFrom) {
      audio_block_t *tail = allocate();
      if (tail) {
        renderReleaseBlock(tail->data, releaseFrom);
        transmit(tail, 0);
        release(tail);
      }
      releaseFrom = 0;
    }
    return;
  }

	// allocate the audio blocks to transmit
	block_left = allocate();
	if (block_left == NULL) return;
	if (pcmRing) {
		const uint32_t written = pcmWritten ? *pcmWritten : 0;
		const bool eof = pcmEof && *pcmEof;
		for (uint32_t i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
			int16_t sample = 0;
			if (pcmPlayedFrames < written) {
				sample = pcmRing[pcmPlayedFrames % pcmRingCapacity];
				++pcmPlayedFrames;
			}
			block_left->data[i] = sample;
		}
		if (pcmPlayedOut) *pcmPlayedOut = pcmPlayedFrames;
		sendLeft(block_left);
		transmit(block_left, 1);
		release(block_left);
		block_left = NULL;
		if (eof && pcmPlayedFrames >= written) {
			pcmRing = nullptr;
			state_play = state = STATE_STOP;
		}
		return;
	}
	if (pcm) {
		const uint32_t bytes = data_length < sizeof(block_left->data) ? data_length : sizeof(block_left->data);
		memcpy(block_left->data, pcm, bytes);
		memset(block_left->data + bytes / 2, 0, sizeof(block_left->data) - bytes);
		data_length -= bytes;
		pcm += bytes / 2;
		sendLeft(block_left);
		transmit(block_left, 1);
		release(block_left);
		block_left = NULL;
		if (!data_length) {
			pcm = nullptr;
			state_play = state = STATE_STOP;
		}
		return;
	}
	if (state < 8 && (state & 1) == 1) {
		// if we're playing stereo, allocate another
		// block for the right channel output
		block_right = allocate();
		if (block_right == NULL) {
			release(block_left);
			return;
		}
	} else {
		// if we're playing mono or just parsing
		// the WAV file header, no right-side block
		block_right = NULL;
	}
	block_offset = 0;

	//Serial.println("update");

	// is there buffered data?
	n = buffer_length - buffer_offset;
	if (n > 0) {
		// we have buffered data
		if (consume(n)) return; // it was enough to transmit audio
	}

	// we only get to this point when buffer[512] is empty
	if (state != STATE_STOP && wavfile.available()) {
		// we can read more data from the file...
		readagain:
		const int bytes = wavfile.read(buffer, 512);
		if (bytes <= 0) goto end;
		buffer_length = bytes;
		buffer_offset = 0;
		bool parsing = (state >= 8);
		bool txok = consume(buffer_length);
		if (txok) {
			if (state != STATE_STOP) return;
		} else {
			if (state != STATE_STOP) {
				if (parsing && state < 8) goto readagain;
				else goto cleanup;
			}
		}
	}
end:	// end of file reached or other reason to stop
	monoAtEnd = state_play == STATE_DIRECT_16BIT_MONO;
	wavfile.close();
#if defined(HAS_KINETIS_SDHC)
	if (!(SIM_SCGC3 & SIM_SCGC3_SDHC)) AudioStopUsingSPI();
#else
	AudioStopUsingSPI();
#endif
	state_play = STATE_STOP;
	state = STATE_STOP;
cleanup:
	if (block_left) {
		if (block_offset > 0) {
			for (uint32_t i=block_offset; i < AUDIO_BLOCK_SAMPLES; i++) {
				block_left->data[i] = 0;
			}
			sendLeft(block_left);
			if (monoAtEnd || (state < 8 && (state & 1) == 0)) {
				transmit(block_left, 1);
			}
		}
		release(block_left);
		block_left = NULL;
	}
	if (block_right) {
		if (block_offset > 0) {
			for (uint32_t i=block_offset; i < AUDIO_BLOCK_SAMPLES; i++) {
				block_right->data[i] = 0;
			}
			transmit(block_right, 1);
		}
		release(block_right);
		block_right = NULL;
	}
}


// https://ccrma.stanford.edu/courses/422/projects/WaveFormat/

// Consume already buffered data.  Returns true if audio transmitted.
bool AudioPlaySdWavPreview::consume(uint32_t size)
{
	uint32_t len;
	uint8_t lsb, msb;
	const uint8_t *p;

	p = buffer + buffer_offset;
start:
	if (size == 0) return false;
#if 0
	Serial.print("AudioPlaySdWavPreview consume, ");
	Serial.print("size = ");
	Serial.print(size);
	Serial.print(", buffer_offset = ");
	Serial.print(buffer_offset);
	Serial.print(", data_length = ");
	Serial.print(data_length);
	Serial.print(", space = ");
	Serial.print((AUDIO_BLOCK_SAMPLES - block_offset) * 2);
	Serial.print(", state = ");
	Serial.println(state);
#endif
	switch (state) {
	  // parse wav file header, is this really a .wav file?
	  case STATE_PARSE1:
		len = data_length;
		if (size < len) len = size;
		memcpy((uint8_t *)header + header_offset, p, len);
		header_offset += len;
		buffer_offset += len;
		data_length -= len;
		if (data_length > 0) return false;
		// parse the header...
		if (header[0] == 0x46464952 && header[2] == 0x45564157) {
			//Serial.println("is wav file");
			if (header[3] == 0x20746D66) {
				// "fmt " header
				if (header[4] < 16) {
					// WAV "fmt " info must be at least 16 bytes
					break;
				}
				if (header[4] > sizeof(header)) {
					// if such .wav files exist, increasing the
					// size of header[] should accomodate them...
					//Serial.println("WAVEFORMATEXTENSIBLE too long");
					break;
				}
				//Serial.println("header ok");
				header_offset = 0;
				state = STATE_PARSE2;
			} else {
				// first chuck is something other than "fmt "
				//Serial.print("skipping \"");
				//Serial.printf("\" (%08X), ", __builtin_bswap32(header[3]));
				//Serial.print(header[4]);
				//Serial.println(" bytes");
				header_offset = 12;
				state = STATE_PARSE5;
			}
			p += len;
			size -= len;
			data_length = header[4];
			goto start;
		}
		//Serial.println("unknown WAV header");
		break;

	  // check & extract key audio parameters
	  case STATE_PARSE2:
		len = data_length;
		if (size < len) len = size;
		memcpy((uint8_t *)header + header_offset, p, len);
		header_offset += len;
		buffer_offset += len;
		data_length -= len;
		if (data_length > 0) return false;
		if (parse_format()) {
			//Serial.println("audio format ok");
			p += len;
			size -= len;
			data_length = 8;
			header_offset = 0;
			state = STATE_PARSE3;
			goto start;
		}
		//Serial.println("unknown audio format");
		break;

	  // find the data chunk
	  case STATE_PARSE3: // 10
		len = data_length;
		if (size < len) len = size;
		memcpy((uint8_t *)header + header_offset, p, len);
		header_offset += len;
		buffer_offset += len;
		data_length -= len;
		if (data_length > 0) return false;
		//Serial.print("chunk id = ");
		//Serial.print(header[0], HEX);
		//Serial.print(", length = ");
		//Serial.println(header[1]);
		p += len;
		size -= len;
		data_length = header[1];
		if (header[0] == 0x61746164) {
			//Serial.print("wav: found data chunk, len=");
			//Serial.println(data_length);
			// TODO: verify offset in file is an even number
			// as required by WAV format.  abort if odd.  Code
			// below will depend upon this and fail if not even.
			leftover_bytes = 0;
			state = state_play;
			if (state & 1) {
				// if we're going to start stereo
				// better allocate another output block
				block_right = allocate();
				if (!block_right) return false;
			}
			total_length = data_length;
			const uint32_t data_start = wavfile.position() - buffer_length + buffer_offset;
			if (state_play == STATE_DIRECT_16BIT_MONO || state_play == STATE_DIRECT_16BIT_STEREO) {
				const uint32_t frameBytes = (state_play & 1) ? 4 : 2;
				if (!data_length || data_length % frameBytes || data_start > wavfile.size() ||
				    data_length > wavfile.size() - data_start) break;
				if (toernPreviewPeaksWanted()) toernPreviewPeaksBegin(total_length / frameBytes);
			}
		} else {
			state = STATE_PARSE4;
		}
		goto start;

	  // ignore any extra unknown chunks (title & artist info)
	  case STATE_PARSE4: // 11
		if (size < data_length) {
			data_length -= size;
			buffer_offset += size;
			return false;
		}
		p += data_length;
		size -= data_length;
		buffer_offset += data_length;
		data_length = 8;
		header_offset = 0;
		state = STATE_PARSE3;
		//Serial.println("consumed unknown chunk");
		goto start;

	  // skip past "junk" data before "fmt " header
	  case STATE_PARSE5:
		len = data_length;
		if (size < len) len = size;
		buffer_offset += len;
		data_length -= len;
		if (data_length > 0) return false;
		p += len;
		size -= len;
		data_length = 8;
		state = STATE_PARSE1;
		goto start;

	  // playing mono at native sample rate
	  case STATE_DIRECT_8BIT_MONO:
		return false;

	  // playing stereo at native sample rate
	  case STATE_DIRECT_8BIT_STEREO:
		return false;

	  // playing mono at native sample rate
	  case STATE_DIRECT_16BIT_MONO:
		if (size > data_length) size = data_length;
		data_length -= size;
		while (1) {
			lsb = *p++;
			msb = *p++;
			size -= 2;
			block_left->data[block_offset++] = (msb << 8) | lsb;
			if (toernPreviewPeaksWanted()) toernPreviewPeakSample(block_left->data[block_offset - 1]);
			if (block_offset >= AUDIO_BLOCK_SAMPLES) {
				sendLeft(block_left);
				transmit(block_left, 1);
				release(block_left);
				block_left = NULL;
				data_length += size;
				buffer_offset = p - buffer;
				if (block_right) release(block_right);
				if (data_length == 0) state = STATE_STOP;
				return true;
			}
			if (size == 0) {
				if (data_length == 0) break;
				return false;
			}
		}
		//Serial.println("end of file reached");
		// end of file reached
		if (block_offset > 0) {
			// TODO: fill remainder of last block with zero and transmit
		}
		state = STATE_STOP;
		return false;

	  // playing stereo at native sample rate
	  case STATE_DIRECT_16BIT_STEREO:
		if (size > data_length) size = data_length;
		data_length -= size;
		if (leftover_bytes) {
			block_left->data[block_offset] = header[0];
//PAH fix problem with left+right channels being swapped
			leftover_bytes = 0;
			goto right16;
		}
		while (1) {
			lsb = *p++;
			msb = *p++;
			size -= 2;
			if (size == 0) {
				if (data_length == 0) break;
				header[0] = (msb << 8) | lsb;
				leftover_bytes = 2;
				return false;
			}
			block_left->data[block_offset] = (msb << 8) | lsb;
			right16:
			lsb = *p++;
			msb = *p++;
			size -= 2;
			block_right->data[block_offset++] = (msb << 8) | lsb;
			if (toernPreviewPeaksWanted()) {
				const int left = block_left->data[block_offset - 1];
				const int right = block_right->data[block_offset - 1];
				const int leftMag = left < 0 ? -left : left;
				const int rightMag = right < 0 ? -right : right;
				toernPreviewPeakSample(leftMag >= rightMag ? (int16_t)left : (int16_t)right);
			}
			if (block_offset >= AUDIO_BLOCK_SAMPLES) {
				sendLeft(block_left);
				release(block_left);
				block_left = NULL;
				transmit(block_right, 1);
				release(block_right);
				block_right = NULL;
				data_length += size;
				buffer_offset = p - buffer;
				if (data_length == 0) state = STATE_STOP;
				return true;
			}
			if (size == 0) {
				if (data_length == 0) break;
				leftover_bytes = 0;
				return false;
			}
		}
		// end of file reached
		if (block_offset > 0) {
			// TODO: fill remainder of last block with zero and transmit
		}
		state = STATE_STOP;
		return false;

	  // playing mono, converting sample rate
	  case STATE_CONVERT_8BIT_MONO :
		return false;

	  // playing stereo, converting sample rate
	  case STATE_CONVERT_8BIT_STEREO:
		return false;

	  // playing mono, converting sample rate
	  case STATE_CONVERT_16BIT_MONO:
		return false;

	  // playing stereo, converting sample rate
	  case STATE_CONVERT_16BIT_STEREO:
		return false;

	  // ignore any extra data after playing
	  // or anything following any error
	  case STATE_STOP:
		return false;

	  // this is not supposed to happen!
	  //default:
		//Serial.println("AudioPlaySdWavPreview, unknown state");
	}
	state_play = STATE_STOP;
	state = STATE_STOP;
	return false;
}


/*
00000000  52494646 66EA6903 57415645 666D7420  RIFFf.i.WAVEfmt 
00000010  10000000 01000200 44AC0000 10B10200  ........D.......
00000020  04001000 4C495354 3A000000 494E464F  ....LIST:...INFO
00000030  494E414D 14000000 49205761 6E742054  INAM....I Want T
00000040  6F20436F 6D65204F 76657200 49415254  o Come Over.IART
00000050  12000000 4D656C69 73736120 45746865  ....Melissa Ethe
00000060  72696467 65006461 746100EA 69030100  ridge.data..i...
00000070  FEFF0300 FCFF0400 FDFF0200 0000FEFF  ................
00000080  0300FDFF 0200FFFF 00000100 FEFF0300  ................
00000090  FDFF0300 FDFF0200 FFFF0100 0000FFFF  ................
*/





// SD library on Teensy3 at 96 MHz
//  256 byte chunks, speed is 443272 bytes/sec
//  512 byte chunks, speed is 468023 bytes/sec

#define B2M_44100 (uint32_t)((double)4294967296000.0 / AUDIO_SAMPLE_RATE_EXACT) // 97352592
#define B2M_22050 (uint32_t)((double)4294967296000.0 / AUDIO_SAMPLE_RATE_EXACT * 2.0)
#define B2M_11025 (uint32_t)((double)4294967296000.0 / AUDIO_SAMPLE_RATE_EXACT * 4.0)

bool AudioPlaySdWavPreview::parse_format(void)
{
	uint8_t num = 0;
	uint16_t format;
	uint16_t channels;
	uint32_t rate, b2m;
	uint16_t bits;

	format = header[0];
	//Serial.print("  format = ");
	//Serial.println(format);
	if (format != 1) return false;

	rate = header[1];
	//Serial.print("  rate = ");
	//Serial.println(rate);
	if (rate == 44100) {
		b2m = B2M_44100;
	} else if (rate == 22050) {
		b2m = B2M_22050;
		num |= 4;
	} else if (rate == 11025) {
		b2m = B2M_11025;
		num |= 4;
	} else {
		return false;
	}

	channels = header[0] >> 16;
	//Serial.print("  channels = ");
	//Serial.println(channels);
	if (channels == 1) {
	} else if (channels == 2) {
		b2m >>= 1;
		num |= 1;
	} else {
		return false;
	}

	bits = header[3] >> 16;
	//Serial.print("  bits = ");
	//Serial.println(bits);
	if (bits == 8) {
	} else if (bits == 16) {
		b2m >>= 1;
		num |= 2;
	} else {
		return false;
	}

	if (native16_only && num != 2 && num != 3) return false;
	bytes2millis = b2m;
	//Serial.print("  bytes2millis = ");
	//Serial.println(b2m);

	// we're not checking the byte rate and block align fields
	// if they're not the expected values, all we could do is
	// return false.  Do any real wav files have unexpected
	// values in these other fields?
	state_play = num;
	return true;
}


bool AudioPlaySdWavPreview::isPlaying(void)
{
	uint8_t s = *(volatile uint8_t *)&state;
	// Header parsing is part of playback. Callers that treat "not playing" as
	// "the card is free" would otherwise open the same file mid-parse.
	return s < STATE_PAUSED;
}


bool AudioPlaySdWavPreview::isPaused(void)
{
	uint8_t s = *(volatile uint8_t *)&state;
	return (s == STATE_PAUSED);
}


bool AudioPlaySdWavPreview::isStopped(void)
{
	uint8_t s = *(volatile uint8_t *)&state;
	return (s == STATE_STOP);
}


uint32_t AudioPlaySdWavPreview::positionMillis(void)
{
	uint8_t s = *(volatile uint8_t *)&state;
	if (s >= 8 && s != STATE_PAUSED) return 0;
	uint32_t tlength = *(volatile uint32_t *)&total_length;
	uint32_t dlength = *(volatile uint32_t *)&data_length;
	uint32_t offset = tlength - dlength;
	uint32_t b2m = *(volatile uint32_t *)&bytes2millis;
	return ((uint64_t)offset * b2m) >> 32;
}


uint32_t AudioPlaySdWavPreview::lengthMillis(void)
{
	uint8_t s = *(volatile uint8_t *)&state;
	if (s >= 8 && s != STATE_PAUSED) return 0;
	uint32_t tlength = *(volatile uint32_t *)&total_length;
	uint32_t b2m = *(volatile uint32_t *)&bytes2millis;
	return ((uint64_t)tlength * b2m) >> 32;
}







bool AudioPlaySdWavPreview::finished() {
	return isStopped() && total_length && data_length == 0;
}
uint32_t AudioPlaySdWavPreview::transportLengthMillis() {
	return (uint64_t(*(volatile uint32_t *)&total_length) * *(volatile uint32_t *)&bytes2millis) >> 32;
}
uint32_t AudioPlaySdWavPreview::transportPositionMillis() {
	const uint32_t total = *(volatile uint32_t *)&total_length;
	const uint32_t remaining = *(volatile uint32_t *)&data_length;
	if (remaining > total) return 0;
	return (uint64_t(total - remaining) * *(volatile uint32_t *)&bytes2millis) >> 32;
}
