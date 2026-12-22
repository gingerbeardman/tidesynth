/* TideSynth - SoundFont2 synthesizer - https://github.com/gingerbeardman/tidesynth
                                     no warranty implied; use at your own risk

   A modified fork of TinySoundFont v0.9 by Bernhard Schelling (https://github.com/schellingb/TinySoundFont), itself based
   on SFZero by Steve Folta: not the original, and not supported by its author. README.md lists what is changed; in the
   code, look for the comments marked "TideSynth".

   Do this:
      #define TIDESYNTH_IMPLEMENTATION
   before you include this file in *one* C or C++ file to create the implementation.
   // i.e. it should look like this:
   #include ...
   #include ...
   #define TIDESYNTH_IMPLEMENTATION
   #include "tidesynth.h"

   [OPTIONAL] #define TIDESYNTH_NO_STDIO to remove stdio dependency
   [OPTIONAL] #define TIDESYNTH_MALLOC, TIDESYNTH_REALLOC, and TIDESYNTH_FREE to avoid stdlib.h
   [OPTIONAL] #define TIDESYNTH_MEMCPY, TIDESYNTH_MEMSET to avoid string.h
   [OPTIONAL] #define TIDESYNTH_POW, TIDESYNTH_POWF, TIDESYNTH_EXPF, TIDESYNTH_LOG, TIDESYNTH_TAN, TIDESYNTH_LOG10, TIDESYNTH_SQRTF to avoid math.h

   NOT YET IMPLEMENTED
     - ChorusEffectsSend
     - Modulators from controllers other than the mod wheel, and any controller's effect on a note already sounding

   LICENSE (MIT)

   TinySoundFont, Copyright (C) 2017-2025 Bernhard Schelling
   Based on SFZero, Copyright (C) 2012 Steve Folta (https://github.com/stevefolta/SFZero)

   Permission is hereby granted, free of charge, to any person obtaining a copy of this
   software and associated documentation files (the "Software"), to deal in the Software
   without restriction, including without limitation the rights to use, copy, modify, merge,
   publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons
   to whom the Software is furnished to do so, subject to the following conditions:

   The above copyright notice and this permission notice shall be included in all
   copies or substantial portions of the Software.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
   INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
   PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
   LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
   TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
   USE OR OTHER DEALINGS IN THE SOFTWARE.

*/

#ifndef TIDESYNTH_INCLUDE_TIDESYNTH_INL
#define TIDESYNTH_INCLUDE_TIDESYNTH_INL

#ifdef __cplusplus
extern "C" {
#  define CPP_DEFAULT0 = 0
#else
#  define CPP_DEFAULT0
#endif

//define this if you want the API functions to be static
#ifdef TIDESYNTH_STATIC
#define TIDESYNTHDEF static
#else
#define TIDESYNTHDEF extern
#endif

// The load functions will return a pointer to a struct tidesynth which all functions
// thereafter take as the first parameter.
// On error the tidesynth_load* functions will return NULL most likely due to invalid
// data (or if the file did not exist in tidesynth_load_filename).
typedef struct tidesynth tidesynth;

#ifndef TIDESYNTH_NO_STDIO
// Directly load a SoundFont from a .sf2 file path
TIDESYNTHDEF tidesynth* tidesynth_load_filename(const char* filename);
#endif

// Load a SoundFont from a block of memory
TIDESYNTHDEF tidesynth* tidesynth_load_memory(const void* buffer, int size);

// Stream structure for the generic loading
struct tidesynth_stream
{
	// Custom data given to the functions as the first parameter
	void* data;

	// Function pointer will be called to read 'size' bytes into ptr (returns number of read bytes)
	int (*read)(void* data, void* ptr, unsigned int size);

	// Function pointer will be called to skip ahead over 'count' bytes (returns 1 on success, 0 on error)
	int (*skip)(void* data, unsigned int count);
};

// Generic SoundFont loading method using the stream structure above
TIDESYNTHDEF tidesynth* tidesynth_load(struct tidesynth_stream* stream);

// Copy a tidesynth instance from an existing one, use tidesynth_close to close it as well.
// All copied tidesynth instances and their original instance are linked, and share the underlying soundfont.
// This allows loading a soundfont only once, but using it for multiple independent playbacks.
// (This function isn't thread-safe without locking.)
TIDESYNTHDEF tidesynth* tidesynth_copy(tidesynth* f);

// Free the memory related to this tidesynth instance
TIDESYNTHDEF void tidesynth_close(tidesynth* f);

// Stop all playing notes immediately and reset all channel parameters
TIDESYNTHDEF void tidesynth_reset(tidesynth* f);

// Returns the preset index from a bank and preset number, or -1 if it does not exist in the loaded SoundFont
TIDESYNTHDEF int tidesynth_get_presetindex(const tidesynth* f, int bank, int preset_number);

// Returns the number of presets in the loaded SoundFont
TIDESYNTHDEF int tidesynth_get_presetcount(const tidesynth* f);

// Returns the name of a preset index >= 0 and < tidesynth_get_presetcount()
TIDESYNTHDEF const char* tidesynth_get_presetname(const tidesynth* f, int preset_index);

// Returns the name of a preset by bank and preset number
TIDESYNTHDEF const char* tidesynth_bank_get_presetname(const tidesynth* f, int bank, int preset_number);

// Supported output modes by the render methods
enum TideSynthOutputMode
{
	// Two channels with single left/right samples one after another
	TIDESYNTH_STEREO_INTERLEAVED,
	// Two channels with all samples for the left channel first then right
	TIDESYNTH_STEREO_UNWEAVED,
	// A single channel (stereo instruments are mixed into center)
	TIDESYNTH_MONO
};

// Thread safety:
//
// 1. Rendering / voices:
//
// Your audio output which calls the tidesynth_render* functions will most likely
// run on a different thread than where the playback tidesynth_note* functions
// are called. In which case some sort of concurrency control like a
// mutex needs to be used so they are not called at the same time.
// Alternatively, you can pre-allocate a maximum number of voices that can
// play simultaneously by calling tidesynth_set_max_voices after loading.
// That way memory re-allocation will not happen during tidesynth_note_on and
// TideSynth should become mostly thread safe.
// There is a theoretical chance that ending notes would negatively influence
// a voice that is rendering at the time but it is hard to say.
// Also be aware, this has not been tested much.
//
// 2. Channels:
//
// Calls to tidesynth_channel_set_... functions may allocate new channels
// if no channel with that number was previously used. Make sure to
// create all channels at the beginning as required if you call tidesynth_render*
// from a different thread.

// Setup the parameters for the voice render methods
//   outputmode: if mono or stereo and how stereo channel data is ordered
//   samplerate: the number of samples per second (output frequency)
//   global_gain_db: volume gain in decibels (>0 means higher, <0 means lower)
TIDESYNTHDEF void tidesynth_set_output(tidesynth* f, enum TideSynthOutputMode outputmode, int samplerate, float global_gain_db CPP_DEFAULT0);

// Set the global gain as a volume factor
//   global_gain: the desired volume where 1.0 is 100%
TIDESYNTHDEF void tidesynth_set_volume(tidesynth* f, float global_gain);

// Set the maximum number of voices to play simultaneously
// Depending on the soundfond, one note can cause many new voices to be started,
// so don't keep this number too low or otherwise sounds may not play.
//   max_voices: maximum number to pre-allocate and set the limit to
//   (tidesynth_set_max_voices returns 0 if allocation failed, otherwise 1)
TIDESYNTHDEF int tidesynth_set_max_voices(tidesynth* f, int max_voices);

// Start playing a note
//   preset_index: preset index >= 0 and < tidesynth_get_presetcount()
//   key: note value between 0 and 127 (60 being middle C)
//   vel: velocity as a float between 0.0 (equal to note off) and 1.0 (full)
//   bank: instrument bank number (alternative to preset_index)
//   preset_number: preset number (alternative to preset_index)
//   (tidesynth_note_on returns 0 if the allocation of a new voice failed, otherwise 1)
//   (tidesynth_bank_note_on returns 0 if preset does not exist or allocation failed, otherwise 1)
TIDESYNTHDEF int tidesynth_note_on(tidesynth* f, int preset_index, int key, float vel);
TIDESYNTHDEF int tidesynth_bank_note_on(tidesynth* f, int bank, int preset_number, int key, float vel);

// Stop playing a note
//   (bank_note_off returns 0 if preset does not exist, otherwise 1)
TIDESYNTHDEF void tidesynth_note_off(tidesynth* f, int preset_index, int key);
TIDESYNTHDEF int  tidesynth_bank_note_off(tidesynth* f, int bank, int preset_number, int key);

// Stop playing all notes (end with sustain and release)
TIDESYNTHDEF void tidesynth_note_off_all(tidesynth* f);

// Returns the number of active voices
TIDESYNTHDEF int tidesynth_active_voice_count(tidesynth* f);

// Render output samples into a buffer
// You can either render as signed 16-bit values (tidesynth_render_short) or
// as 32-bit float values (tidesynth_render_float)
//   buffer: target buffer of size samples * output_channels * sizeof(type)
//   samples: number of samples to render
//   flag_mixing: if 0 clear the buffer first, otherwise mix into existing data
TIDESYNTHDEF void tidesynth_render_short(tidesynth* f, short* buffer, int samples, int flag_mixing CPP_DEFAULT0);
TIDESYNTHDEF void tidesynth_render_float(tidesynth* f, float* buffer, int samples, int flag_mixing CPP_DEFAULT0);

// The reverb: a room, fed by each instrument as much as the SoundFont and controller 91 ask. On from the start.
//   flag_active: 0 for none (no memory, no time), otherwise on
//   room_size: 0.0 to 1.0, how long it rings: 1.1 to 16 seconds (default 0.5, 2.6 seconds)
//   damping: 0.0 to 1.0, how much sooner the treble dies away (default 0.3)
//   width: 0.0 (mono) to 1.0 (default 0.8)
//   level: 1.0 for as loud as the send (default 0.7)
//   (tidesynth_set_reverb returns 0 if the allocation of its delay lines failed, otherwise 1. Neither is safe to call
//   while another thread renders. Call them after tidesynth_set_output: at another sample rate the lines are made again)
TIDESYNTHDEF int tidesynth_set_reverb(tidesynth* f, int flag_active);
TIDESYNTHDEF void tidesynth_set_reverb_params(tidesynth* f, float room_size, float damping, float width, float level);

// To run a reverb of your own instead, give the renders from now on a buffer for its send: mono, as many samples as each render's, which the voices
// add to, each by its instrument's own ReverbEffectsSend and controller 91 (the caller clears it, and runs the reverb; the one
// here rests meanwhile). NULL: none
TIDESYNTHDEF void tidesynth_set_send(tidesynth* f, float* buffer);

// Higher level channel based functions, set up channel parameters
//   channel: channel number
//   preset_index: preset index >= 0 and < tidesynth_get_presetcount()
//   preset_number: preset number (alternative to preset_index)
//   flag_mididrums: 0 for normal channels, otherwise apply MIDI drum channel rules
//   bank: instrument bank number (alternative to preset_index)
//   pan: stereo panning value from 0.0 (left) to 1.0 (right) (default 0.5 center)
//   volume: linear volume scale factor (default 1.0 full)
//   pitch_wheel: pitch wheel position 0 to 16383 (default 8192 unpitched)
//   pitch_range: range of the pitch wheel in semitones (default 2.0, total +/- 2 semitones)
//   tuning: tuning of all playing voices in semitones (default 0.0, standard (A440) tuning)
//   flag_sustain: 0 to end notes that were held sustained and disable holding sustain otherwise enable it
//   (tidesynth_set_preset_number and set_bank_preset return 0 if preset does not exist, otherwise 1)
//   (tidesynth_channel_set_... return 0 if a new channel needed allocation and that failed, otherwise 1)
TIDESYNTHDEF int tidesynth_channel_set_presetindex(tidesynth* f, int channel, int preset_index);
TIDESYNTHDEF int tidesynth_channel_set_presetnumber(tidesynth* f, int channel, int preset_number, int flag_mididrums CPP_DEFAULT0);
TIDESYNTHDEF int tidesynth_channel_set_bank(tidesynth* f, int channel, int bank);
TIDESYNTHDEF int tidesynth_channel_set_bank_preset(tidesynth* f, int channel, int bank, int preset_number);
TIDESYNTHDEF int tidesynth_channel_set_pan(tidesynth* f, int channel, float pan);
TIDESYNTHDEF int tidesynth_channel_set_volume(tidesynth* f, int channel, float volume);
TIDESYNTHDEF int tidesynth_channel_set_pitchwheel(tidesynth* f, int channel, int pitch_wheel);
TIDESYNTHDEF int tidesynth_channel_set_pitchrange(tidesynth* f, int channel, float pitch_range);
TIDESYNTHDEF int tidesynth_channel_set_tuning(tidesynth* f, int channel, float tuning);
TIDESYNTHDEF int tidesynth_channel_set_sustain(tidesynth* f, int channel, int flag_sustain);

// Start or stop playing notes on a channel (needs channel preset to be set)
//   channel: channel number
//   key: note value between 0 and 127 (60 being middle C)
//   vel: velocity as a float between 0.0 (equal to note off) and 1.0 (full)
//   (tidesynth_channel_note_on returns 0 on allocation failure of new voice, otherwise 1)
TIDESYNTHDEF int tidesynth_channel_note_on(tidesynth* f, int channel, int key, float vel);
TIDESYNTHDEF void tidesynth_channel_note_off(tidesynth* f, int channel, int key);
TIDESYNTHDEF void tidesynth_channel_note_off_all(tidesynth* f, int channel); //end with sustain and release
TIDESYNTHDEF void tidesynth_channel_sounds_off_all(tidesynth* f, int channel); //end immediately

// Apply a MIDI control change to the channel (not all controllers are supported!)
//    (tidesynth_channel_midi_control returns 0 on allocation failure of new channel, otherwise 1)
TIDESYNTHDEF int tidesynth_channel_midi_control(tidesynth* f, int channel, int controller, int control_value);

// Get current values set on the channels
TIDESYNTHDEF int tidesynth_channel_get_preset_index(tidesynth* f, int channel);
TIDESYNTHDEF int tidesynth_channel_get_preset_bank(tidesynth* f, int channel);
TIDESYNTHDEF int tidesynth_channel_get_preset_number(tidesynth* f, int channel);
TIDESYNTHDEF float tidesynth_channel_get_pan(tidesynth* f, int channel);
TIDESYNTHDEF float tidesynth_channel_get_volume(tidesynth* f, int channel);
TIDESYNTHDEF int tidesynth_channel_get_pitchwheel(tidesynth* f, int channel);
TIDESYNTHDEF float tidesynth_channel_get_pitchrange(tidesynth* f, int channel);
TIDESYNTHDEF float tidesynth_channel_get_tuning(tidesynth* f, int channel);

#ifdef __cplusplus
#  undef CPP_DEFAULT0
}
#endif

// end header
// ---------------------------------------------------------------------------------------------------------
#endif //TIDESYNTH_INCLUDE_TIDESYNTH_INL

#ifdef TIDESYNTH_IMPLEMENTATION
#undef TIDESYNTH_IMPLEMENTATION

// The lower this block size is the more accurate the effects are.
// Increasing the value significantly lowers the CPU usage of the voice rendering.
// If LFO affects the low-pass filter it can be hearable even as low as 8.
#ifndef TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK
#define TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK 64
#endif

// When using tidesynth_render_short, to do the conversion a buffer of a fixed size is
// allocated on the stack. On low memory platforms this could be made smaller.
// Increasing this above 512 should not have a significant impact on performance.
// The value should be a multiple of TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK.
#ifndef TIDESYNTH_RENDER_SHORTBUFFERBLOCK
#define TIDESYNTH_RENDER_SHORTBUFFERBLOCK 512
#endif

// Controller 91 until a song sets it: General MIDI's and GS's 40
#define TIDESYNTH_REVERB_DEPTH 40

// Grace release time for quick voice off (avoid clicking noise)
#define TIDESYNTH_FASTRELEASETIME 0.01f

#if !defined(TIDESYNTH_MALLOC) || !defined(TIDESYNTH_FREE) || !defined(TIDESYNTH_REALLOC)
#  include <stdlib.h>
#  define TIDESYNTH_MALLOC  malloc
#  define TIDESYNTH_FREE    free
#  define TIDESYNTH_REALLOC realloc
#endif

#if !defined(TIDESYNTH_MEMCPY) || !defined(TIDESYNTH_MEMSET)
#  include <string.h>
#  define TIDESYNTH_MEMCPY  memcpy
#  define TIDESYNTH_MEMSET  memset
#endif

#if !defined(TIDESYNTH_POW) || !defined(TIDESYNTH_POWF) || !defined(TIDESYNTH_EXPF) || !defined(TIDESYNTH_LOG) || !defined(TIDESYNTH_TAN) || !defined(TIDESYNTH_LOG10) || !defined(TIDESYNTH_SQRTF)
#  include <math.h>
#  if !defined(__cplusplus) && !defined(NAN) && !defined(powf) && !defined(expf) && !defined(sqrtf)
#    define powf (float)pow // deal with old math.h
#    define expf (float)exp // files that come without
#    define sqrtf (float)sqrt // powf, expf and sqrtf
#  endif
#  define TIDESYNTH_POW     pow
#  define TIDESYNTH_POWF    powf
#  define TIDESYNTH_EXPF    expf
#  define TIDESYNTH_LOG     log
#  define TIDESYNTH_TAN     tan
#  define TIDESYNTH_LOG10   log10
#  define TIDESYNTH_SQRTF   sqrtf
#endif

#ifndef TIDESYNTH_NO_STDIO
#  include <stdio.h>
#endif

#define TIDESYNTH_TRUE 1
#define TIDESYNTH_FALSE 0
#define TIDESYNTH_BOOL unsigned char
#define TIDESYNTH_PI 3.14159265358979323846264338327950288
#define TIDESYNTH_NULL 0

#ifdef __cplusplus
extern "C" {
#endif

typedef char tidesynth_fourcc[4];
typedef signed char tidesynth_s8;
typedef unsigned char tidesynth_u8;
typedef unsigned short tidesynth_u16;
typedef signed short tidesynth_s16;
typedef unsigned int tidesynth_u32;
typedef char tidesynth_char20[20];

#define TIDESYNTH_FourCCEquals(value1, value2) (value1[0] == value2[0] && value1[1] == value2[1] && value1[2] == value2[2] && value1[3] == value2[3])

struct tidesynth
{
	struct tidesynth_preset* presets;
	short* fontSamples; // 16-bit PCM as stored in the SF2 (local patch: was float, 2x the memory)
	struct tidesynth_voice* voices;
	struct tidesynth_channels* channels;

	int presetNum;
	int voiceNum;
	int maxVoiceNum;
	unsigned int voicePlayIndex;

	enum TideSynthOutputMode outputmode;
	float outSampleRate;
	float globalGainDB;
	int* refCount;
	float* send;                // the next render's reverb send, mono (tidesynth_set_send), or none
	struct tidesynth_mod* mods; // every region's modulators, one after another (region->modFirst, modNum)
	int modNum, modMax;
	struct tidesynth_reverb* reverb; // its delay lines, made when first needed
	float reverbRoom, reverbDamp, reverbWidth, reverbLevel;
	char reverbOff;
};

#ifndef TIDESYNTH_NO_STDIO
static int tidesynth_stream_stdio_read(FILE* f, void* ptr, unsigned int size) { return (int)fread(ptr, 1, size, f); }
static int tidesynth_stream_stdio_skip(FILE* f, unsigned int count) { return !fseek(f, count, SEEK_CUR); }
TIDESYNTHDEF tidesynth* tidesynth_load_filename(const char* filename)
{
	tidesynth* res;
	struct tidesynth_stream stream = { TIDESYNTH_NULL, (int(*)(void*,void*,unsigned int))&tidesynth_stream_stdio_read, (int(*)(void*,unsigned int))&tidesynth_stream_stdio_skip };
	#if __STDC_WANT_SECURE_LIB__
	FILE* f = TIDESYNTH_NULL; fopen_s(&f, filename, "rb");
	#else
	FILE* f = fopen(filename, "rb");
	#endif
	if (!f)
	{
		//if (e) *e = TIDESYNTH_FILENOTFOUND;
		return TIDESYNTH_NULL;
	}
	stream.data = f;
	res = tidesynth_load(&stream);
	fclose(f);
	return res;
}
#endif

struct tidesynth_stream_memory { const char* buffer; unsigned int total, pos; };
static int tidesynth_stream_memory_read(struct tidesynth_stream_memory* m, void* ptr, unsigned int size) { if (size > m->total - m->pos) size = m->total - m->pos; TIDESYNTH_MEMCPY(ptr, m->buffer+m->pos, size); m->pos += size; return size; }
static int tidesynth_stream_memory_skip(struct tidesynth_stream_memory* m, unsigned int count) { if (m->pos + count > m->total) return 0; m->pos += count; return 1; }
TIDESYNTHDEF tidesynth* tidesynth_load_memory(const void* buffer, int size)
{
	struct tidesynth_stream stream = { TIDESYNTH_NULL, (int(*)(void*,void*,unsigned int))&tidesynth_stream_memory_read, (int(*)(void*,unsigned int))&tidesynth_stream_memory_skip };
	struct tidesynth_stream_memory f = { 0, 0, 0 };
	f.buffer = (const char*)buffer;
	f.total = size;
	stream.data = &f;
	return tidesynth_load(&stream);
}

enum { TIDESYNTH_LOOPMODE_NONE, TIDESYNTH_LOOPMODE_CONTINUOUS, TIDESYNTH_LOOPMODE_SUSTAIN };

enum { TIDESYNTH_SEGMENT_NONE, TIDESYNTH_SEGMENT_DELAY, TIDESYNTH_SEGMENT_ATTACK, TIDESYNTH_SEGMENT_HOLD, TIDESYNTH_SEGMENT_DECAY, TIDESYNTH_SEGMENT_SUSTAIN, TIDESYNTH_SEGMENT_RELEASE, TIDESYNTH_SEGMENT_DONE };

struct tidesynth_hydra
{
	struct tidesynth_hydra_phdr *phdrs; struct tidesynth_hydra_pbag *pbags; struct tidesynth_hydra_pmod *pmods;
	struct tidesynth_hydra_pgen *pgens; struct tidesynth_hydra_inst *insts; struct tidesynth_hydra_ibag *ibags;
	struct tidesynth_hydra_imod *imods; struct tidesynth_hydra_igen *igens; struct tidesynth_hydra_shdr *shdrs;
	int phdrNum, pbagNum, pmodNum, pgenNum, instNum, ibagNum, imodNum, igenNum, shdrNum;
};

union tidesynth_hydra_genamount { struct { tidesynth_u8 lo, hi; } range; tidesynth_s16 shortAmount; tidesynth_u16 wordAmount; };
struct tidesynth_hydra_phdr { tidesynth_char20 presetName; tidesynth_u16 preset, bank, presetBagNdx; tidesynth_u32 library, genre, morphology; };
struct tidesynth_hydra_pbag { tidesynth_u16 genNdx, modNdx; };
struct tidesynth_hydra_pmod { tidesynth_u16 modSrcOper, modDestOper; tidesynth_s16 modAmount; tidesynth_u16 modAmtSrcOper, modTransOper; };
struct tidesynth_hydra_pgen { tidesynth_u16 genOper; union tidesynth_hydra_genamount genAmount; };
struct tidesynth_hydra_inst { tidesynth_char20 instName; tidesynth_u16 instBagNdx; };
struct tidesynth_hydra_ibag { tidesynth_u16 instGenNdx, instModNdx; };
struct tidesynth_hydra_imod { tidesynth_u16 modSrcOper, modDestOper; tidesynth_s16 modAmount; tidesynth_u16 modAmtSrcOper, modTransOper; };
struct tidesynth_hydra_igen { tidesynth_u16 genOper; union tidesynth_hydra_genamount genAmount; };
struct tidesynth_hydra_shdr { tidesynth_char20 sampleName; tidesynth_u32 start, end, startLoop, endLoop, sampleRate; tidesynth_u8 originalPitch; tidesynth_s8 pitchCorrection; tidesynth_u16 sampleLink, sampleType; };

/* Big-endian hosts (the Wii): SF2 fields are little-endian, swap them after reading. */
#if defined(__BIG_ENDIAN__) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define TIDESYNTH_BIG_ENDIAN 1
static void tidesynth_swap_field(void* p, int size) { unsigned char* b = (unsigned char*)p, t; if (size == 2) { t = b[0]; b[0] = b[1]; b[1] = t; } else if (size == 4) { t = b[0]; b[0] = b[3]; b[3] = t; t = b[1]; b[1] = b[2]; b[2] = t; } }
#define TIDESYNTHR(FIELD) { stream->read(stream->data, &i->FIELD, sizeof(i->FIELD)); tidesynth_swap_field(&i->FIELD, (int)sizeof(i->FIELD)); }
#define TIDESYNTH_RLO(a) ((a).range.hi)
#define TIDESYNTH_RHI(a) ((a).range.lo)
#else
#define TIDESYNTHR(FIELD) stream->read(stream->data, &i->FIELD, sizeof(i->FIELD));
#define TIDESYNTH_RLO(a) ((a).range.lo)
#define TIDESYNTH_RHI(a) ((a).range.hi)
#endif
static void tidesynth_hydra_read_phdr(struct tidesynth_hydra_phdr* i, struct tidesynth_stream* stream) { TIDESYNTHR(presetName) TIDESYNTHR(preset) TIDESYNTHR(bank) TIDESYNTHR(presetBagNdx) TIDESYNTHR(library) TIDESYNTHR(genre) TIDESYNTHR(morphology) }
static void tidesynth_hydra_read_pbag(struct tidesynth_hydra_pbag* i, struct tidesynth_stream* stream) { TIDESYNTHR(genNdx) TIDESYNTHR(modNdx) }
static void tidesynth_hydra_read_pmod(struct tidesynth_hydra_pmod* i, struct tidesynth_stream* stream) { TIDESYNTHR(modSrcOper) TIDESYNTHR(modDestOper) TIDESYNTHR(modAmount) TIDESYNTHR(modAmtSrcOper) TIDESYNTHR(modTransOper) }
static void tidesynth_hydra_read_pgen(struct tidesynth_hydra_pgen* i, struct tidesynth_stream* stream) { TIDESYNTHR(genOper) TIDESYNTHR(genAmount) }
static void tidesynth_hydra_read_inst(struct tidesynth_hydra_inst* i, struct tidesynth_stream* stream) { TIDESYNTHR(instName) TIDESYNTHR(instBagNdx) }
static void tidesynth_hydra_read_ibag(struct tidesynth_hydra_ibag* i, struct tidesynth_stream* stream) { TIDESYNTHR(instGenNdx) TIDESYNTHR(instModNdx) }
static void tidesynth_hydra_read_imod(struct tidesynth_hydra_imod* i, struct tidesynth_stream* stream) { TIDESYNTHR(modSrcOper) TIDESYNTHR(modDestOper) TIDESYNTHR(modAmount) TIDESYNTHR(modAmtSrcOper) TIDESYNTHR(modTransOper) }
static void tidesynth_hydra_read_igen(struct tidesynth_hydra_igen* i, struct tidesynth_stream* stream) { TIDESYNTHR(genOper) TIDESYNTHR(genAmount) }
static void tidesynth_hydra_read_shdr(struct tidesynth_hydra_shdr* i, struct tidesynth_stream* stream) { TIDESYNTHR(sampleName) TIDESYNTHR(start) TIDESYNTHR(end) TIDESYNTHR(startLoop) TIDESYNTHR(endLoop) TIDESYNTHR(sampleRate) TIDESYNTHR(originalPitch) TIDESYNTHR(pitchCorrection) TIDESYNTHR(sampleLink) TIDESYNTHR(sampleType) }
#undef TIDESYNTHR

struct tidesynth_riffchunk { tidesynth_fourcc id; tidesynth_u32 size; };
struct tidesynth_envelope { float delay, attack, hold, decay, sustain, release, keynumToHold, keynumToDecay; };
struct tidesynth_voice_envelope { unsigned char segment, segmentIsExponential : 1, isAmpEnv : 1; short midiVelocity; float level, slope; int samplesUntilNextSegment; struct tidesynth_envelope parameters; };
struct tidesynth_voice_lowpass { double QInv, a0, a1, b1, b2, z1, z2; TIDESYNTH_BOOL active; float fres; char fresSet; };   // (fres, fresSet: the cutoff the dynamic filter was last set for, tidesynth_voice_render)
struct tidesynth_voice_lfo { int samplesUntil; float level, delta; };

// TideSynth (2026-12-21): a modulator (the specification's 8.2): amount x source x amount source, added to a generator
struct tidesynth_mod { tidesynth_u16 src, dst, amtSrc, transform; float amount; };

struct tidesynth_region
{
	int loop_mode;
	unsigned int sample_rate;
	unsigned char lokey, hikey, lovel, hivel;
	unsigned int group, offset, end, loop_start, loop_end;
	int transpose, tune, pitch_keycenter, pitch_keytrack;
	float attenuation, pan;
	struct tidesynth_envelope ampenv, modenv;
	int initialFilterQ, initialFilterFc;
	int modEnvToPitch, modEnvToFilterFc, modLfoToFilterFc, modLfoToVolume;
	float delayModLFO;
	int freqModLFO, modLfoToPitch;
	float delayVibLFO;
	int freqVibLFO, vibLfoToPitch;
	float reverbSend; // tenths of a percent
	int modFirst, modNum; // its modulators in tidesynth's mods
};

struct tidesynth_preset
{
	tidesynth_char20 presetName;
	tidesynth_u16 preset, bank;
	struct tidesynth_region* regions;
	int regionNum;
};

struct tidesynth_voice
{
	int playingPreset, playingKey, playingChannel, heldSustain;
	struct tidesynth_region* region;
	double pitchInputTimecents, pitchOutputFactor;
	double sourceSamplePosition;
	float  noteGainDB, panFactorLeft, panFactorRight;
	unsigned int playIndex, loopStart, loopEnd;
	struct tidesynth_voice_envelope ampenv, modenv;
	struct tidesynth_voice_lowpass lowpass;
	struct tidesynth_voice_lfo modlfo, viblfo;
	// (TideSynth: the voice's own last pitch ratio and gain, and what they were worked out from: tidesynth_voice_render)
	double keptPitchFor, keptPitch; float keptGainFor, keptGain; char keptSet;
	// (TideSynth: the region as this note's modulators leave it, tidesynth_voice_modulate: region points at it when they
	// change anything, so the rendering reads one set of generators either way)
	struct tidesynth_region own; char regionIsOwn;
	float send; // its share into the reverb's send, 0 to 1
};

struct tidesynth_channel
{
	unsigned short presetIndex, bank, pitchWheel, midiPan, midiVolume, midiExpression, midiRPN, midiData : 14, sustain : 1;
	float panOffset, gainDB, pitchRange, tuning;
	unsigned char modWheel, reverbDepth; // controllers 1 and 91, for the notes that start from now on
};

struct tidesynth_channels
{
	void (*setupVoice)(tidesynth* f, struct tidesynth_voice* voice);
	int channelNum, activeChannel;
	struct tidesynth_channel channels[1];
};

static double tidesynth_timecents2Secsd(double timecents) { return TIDESYNTH_POW(2.0, timecents / 1200.0); }
static float tidesynth_timecents2Secsf(float timecents) { return TIDESYNTH_POWF(2.0f, timecents / 1200.0f); }
static float tidesynth_cents2Hertz(float cents) { return 8.176f * TIDESYNTH_POWF(2.0f, cents / 1200.0f); }
static float tidesynth_decibelsToGain(float db) { return (db > -100.f ? TIDESYNTH_POWF(10.0f, db * 0.05f) : 0); }
static float tidesynth_gainToDecibels(float gain) { return (gain <= .00001f ? -100.f : (float)(20.0 * TIDESYNTH_LOG10(gain))); }
#ifndef TIDESYNTH_NO_POW_CACHE
// TideSynth (2026-12-03): the powers every voice asks for again each block with the same argument (an exponential
// envelope's slope over the block's samples, a note's pitch ratio, its gain) kept from the last time: pow and powf
// are a thousand or two of the Wii's cycles each, some 20 000 calls a second of music. The same function of the same
// argument: the same bits. (The audio thread alone renders.)
static float tidesynth_powf_block(float slope, int numSamples)
{
	static struct { unsigned key; int n; float val; } c[64];
	union { float f; unsigned u; } k; unsigned i;
	k.f = slope; i = (k.u * 2654435761u) >> 26;
	if (c[i].n != numSamples || c[i].key != k.u) { c[i].val = TIDESYNTH_POWF(slope, (float)numSamples); c[i].key = k.u; c[i].n = numSamples; }
	return c[i].val;
}
static double tidesynth_timecents2Secsd_kept(double timecents)
{
	static struct { unsigned hi, lo; int set; double val; } c[64];
	union { double d; unsigned u[2]; } k; unsigned i;
	k.d = timecents; i = ((k.u[0] ^ k.u[1] * 40503u) * 2654435761u) >> 26;
	if (!c[i].set || c[i].hi != k.u[0] || c[i].lo != k.u[1]) { c[i].val = tidesynth_timecents2Secsd(timecents); c[i].hi = k.u[0]; c[i].lo = k.u[1]; c[i].set = 1; }
	return c[i].val;
}
static float tidesynth_decibelsToGain_kept(float db)
{
	static struct { unsigned key; int set; float val; } c[64];
	union { float f; unsigned u; } k; unsigned i;
	k.f = db; i = (k.u * 2654435761u) >> 26;
	if (!c[i].set || c[i].key != k.u) { c[i].val = tidesynth_decibelsToGain(db); c[i].key = k.u; c[i].set = 1; }
	return c[i].val;
}
#else
#define tidesynth_powf_block(slope, n) TIDESYNTH_POWF((slope), (float)(n))
#define tidesynth_timecents2Secsd_kept tidesynth_timecents2Secsd
#define tidesynth_decibelsToGain_kept tidesynth_decibelsToGain
#endif

#ifndef TIDESYNTH_NO_FAST_MATH
// TideSynth (2026-12-03, the second round): what is still worked out for every 64-sample block of a voice, without
// the C library. An envelope's exponential step over a block that is not a whole one (every MIDI event ends one, so the
// kept power above missed twice a call), a swept filter's coefficients (a powf for the cutoff and a tan), a vibrato's
// pitch ratio (a double pow) and a tremolo's gain (a powf): 12 to 13 thousand calls a second of music, a thousand or
// two of the Wii's cycles each, a few dozen each here.
//  - tidesynth_exp2: 2^x in doubles from a table of 2^(j/256) and four terms of the series for what is left (|r| under
//    0.0014: the series' error under 2e-13 of the result, where powf's own is 6e-8).
//  - tidesynth_tan_fast: tan x for 0 <= x < pi/2 as sin over cos by their series to x^13 on [0, pi/4], and for the rest
//    cos over sin of pi/2 - x: under 1e-13 of the result.
//  - tidesynth_powi_block: slope^n by squaring, in doubles (within a half unit of a float's last place).
// The notes' own set-ups (a note's start, an envelope's next segment) keep the library's functions: a few hundred a
// second. tidesynth_fast_math 0 (a test's): the library for all of it, as before.
static int tidesynth_fast_math = 1;
static double tidesynth_exp2_frac[256], tidesynth_exp2_int[128];   // 2^(j/256); 2^(e - 64)
static int tidesynth_exp2_ready;
static void tidesynth_exp2_init(void)
{
	int i;
	for (i = 0; i < 256; i++) tidesynth_exp2_frac[i] = TIDESYNTH_POW(2.0, i / 256.0);
	tidesynth_exp2_int[64] = 1.0;
	for (i = 65; i < 128; i++) tidesynth_exp2_int[i] = tidesynth_exp2_int[i - 1] * 2.0;
	for (i = 63; i >= 0; i--) tidesynth_exp2_int[i] = tidesynth_exp2_int[i + 1] * 0.5;
	tidesynth_exp2_ready = 1;
}
static double tidesynth_exp2(double x)
{
	double t, r;
	int n, e;
	if (!tidesynth_exp2_ready) tidesynth_exp2_init();
	if (!(x > -60.0 && x < 60.0)) return TIDESYNTH_POW(2.0, x);
	t = x * 256.0;
	n = (int)(t + (t >= 0 ? 0.5 : -0.5));
	r = (t - n) * (0.69314718055994530942 / 256.0);
	e = (n + 16384) >> 8;                       // (floor of n / 256, + 64)
	return tidesynth_exp2_frac[n & 255] * tidesynth_exp2_int[e] * (1.0 + r * (1.0 + r * (0.5 + r * (1.0 / 6.0 + r * (1.0 / 24.0)))));
}
static double tidesynth_tan_fast(double x)
{
	int flip = x > 0.78539816339744830962;
	double y = flip ? 1.57079632679489661923 - x : x, y2 = y * y;
	double sn = y * (1.0 + y2 * (-1.0 / 6 + y2 * (1.0 / 120 + y2 * (-1.0 / 5040 + y2 * (1.0 / 362880 + y2 * (-1.0 / 39916800 + y2 * (1.0 / 6227020800.0)))))));
	double cs = 1.0 + y2 * (-0.5 + y2 * (1.0 / 24 + y2 * (-1.0 / 720 + y2 * (1.0 / 40320 + y2 * (-1.0 / 3628800 + y2 * (1.0 / 479001600 + y2 * (-1.0 / 87178291200.0)))))));
	return flip ? cs / sn : sn / cs;
}
static float tidesynth_powi_block(float slope, int n)
{
	double b = slope, r = 1.0;
	for (;;) { if (n & 1) r *= b; n >>= 1; if (!n) break; b *= b; }
	return (float)r;
}
#endif

static TIDESYNTH_BOOL tidesynth_riffchunk_read(struct tidesynth_riffchunk* parent, struct tidesynth_riffchunk* chunk, struct tidesynth_stream* stream)
{
	TIDESYNTH_BOOL IsRiff, IsList;
	if (parent && sizeof(tidesynth_fourcc) + sizeof(tidesynth_u32) > parent->size) return TIDESYNTH_FALSE;
	if (!stream->read(stream->data, &chunk->id, sizeof(tidesynth_fourcc)) || *chunk->id <= ' ' || *chunk->id >= 'z') return TIDESYNTH_FALSE;
	if (!stream->read(stream->data, &chunk->size, sizeof(tidesynth_u32))) return TIDESYNTH_FALSE;
#ifdef TIDESYNTH_BIG_ENDIAN
	tidesynth_swap_field(&chunk->size, 4);
#endif
	if (parent && sizeof(tidesynth_fourcc) + sizeof(tidesynth_u32) + chunk->size > parent->size) return TIDESYNTH_FALSE;
	if (parent) parent->size -= sizeof(tidesynth_fourcc) + sizeof(tidesynth_u32) + chunk->size;
	IsRiff = TIDESYNTH_FourCCEquals(chunk->id, "RIFF"), IsList = TIDESYNTH_FourCCEquals(chunk->id, "LIST");
	if (IsRiff && parent) return TIDESYNTH_FALSE; //not allowed
	if (!IsRiff && !IsList) return TIDESYNTH_TRUE; //custom type without sub type
	if (!stream->read(stream->data, &chunk->id, sizeof(tidesynth_fourcc)) || *chunk->id <= ' ' || *chunk->id >= 'z') return TIDESYNTH_FALSE;
	chunk->size -= sizeof(tidesynth_fourcc);
	return TIDESYNTH_TRUE;
}

static void tidesynth_region_clear(struct tidesynth_region* i, TIDESYNTH_BOOL for_relative)
{
	TIDESYNTH_MEMSET(i, 0, sizeof(struct tidesynth_region));
	i->hikey = i->hivel = 127;
	i->pitch_keycenter = 60; // C4
	if (for_relative) return;

	i->pitch_keytrack = 100;

	i->pitch_keycenter = -1;

	// SF2 defaults in timecents.
	i->ampenv.delay = i->ampenv.attack = i->ampenv.hold = i->ampenv.decay = i->ampenv.release = -12000.0f;
	i->modenv.delay = i->modenv.attack = i->modenv.hold = i->modenv.decay = i->modenv.release = -12000.0f;

	i->initialFilterFc = 13500;

	i->delayModLFO = -12000.0f;
	i->delayVibLFO = -12000.0f;
}

static void tidesynth_region_operator(struct tidesynth_region* region, tidesynth_u16 genOper, union tidesynth_hydra_genamount* amount, struct tidesynth_region* merge_region)
{
	enum
	{
		_GEN_TYPE_MASK       = 0x0F,
		GEN_FLOAT            = 0x01,
		GEN_INT              = 0x02,
		GEN_UINT_ADD         = 0x03,
		GEN_UINT_ADD15       = 0x04,
		GEN_KEYRANGE         = 0x05,
		GEN_VELRANGE         = 0x06,
		GEN_LOOPMODE         = 0x07,
		GEN_GROUP            = 0x08,
		GEN_KEYCENTER        = 0x09,

		_GEN_LIMIT_MASK      = 0xF0,
		GEN_INT_LIMIT12K     = 0x10, //min -12000, max 12000
		GEN_INT_LIMITFC      = 0x20, //min 1500, max 13500, once a note's modulators are in (tidesynth_voice_modulate)
		GEN_INT_LIMITQ       = 0x30, //min 0, max 960
		GEN_INT_LIMIT960     = 0x40, //min -960, max 960
		GEN_INT_LIMIT16K4500 = 0x50, //min -16000, max 4500
		GEN_FLOAT_LIMIT12K5K = 0x60, //min -12000, max 5000
		GEN_FLOAT_LIMIT12K8K = 0x70, //min -12000, max 8000
		GEN_FLOAT_LIMIT1200  = 0x80, //min -1200, max 1200
		GEN_FLOAT_LIMITPAN   = 0x90, //* .001f, min -.5f, max .5f,
		GEN_FLOAT_LIMITATTN  = 0xA0, //* .04f, min 0, max 144.0 with the modulators'
		GEN_FLOAT_MAX1000    = 0xB0, //min 0, max 1000
		GEN_FLOAT_MAX1440    = 0xC0, //min 0, max 1440

		_GEN_MAX = 59
	};
	#define _TIDESYNTHREGIONOFFSET(TYPE, FIELD) (unsigned char)(((TYPE*)&((struct tidesynth_region*)0)->FIELD) - (TYPE*)0)
	#define _TIDESYNTHREGIONENVOFFSET(TYPE, ENV, FIELD) (unsigned char)(((TYPE*)&((&(((struct tidesynth_region*)0)->ENV))->FIELD)) - (TYPE*)0)
	static const struct { unsigned char mode, offset; } genMetas[_GEN_MAX] =
	{
		{ GEN_UINT_ADD                     , _TIDESYNTHREGIONOFFSET(unsigned int, offset               ) }, // 0 StartAddrsOffset
		{ GEN_UINT_ADD                     , _TIDESYNTHREGIONOFFSET(unsigned int, end                  ) }, // 1 EndAddrsOffset
		{ GEN_UINT_ADD                     , _TIDESYNTHREGIONOFFSET(unsigned int, loop_start           ) }, // 2 StartloopAddrsOffset
		{ GEN_UINT_ADD                     , _TIDESYNTHREGIONOFFSET(unsigned int, loop_end             ) }, // 3 EndloopAddrsOffset
		{ GEN_UINT_ADD15                   , _TIDESYNTHREGIONOFFSET(unsigned int, offset               ) }, // 4 StartAddrsCoarseOffset
		{ GEN_INT   | GEN_INT_LIMIT12K     , _TIDESYNTHREGIONOFFSET(         int, modLfoToPitch        ) }, // 5 ModLfoToPitch
		{ GEN_INT   | GEN_INT_LIMIT12K     , _TIDESYNTHREGIONOFFSET(         int, vibLfoToPitch        ) }, // 6 VibLfoToPitch
		{ GEN_INT   | GEN_INT_LIMIT12K     , _TIDESYNTHREGIONOFFSET(         int, modEnvToPitch        ) }, // 7 ModEnvToPitch
		{ GEN_INT   | GEN_INT_LIMITFC      , _TIDESYNTHREGIONOFFSET(         int, initialFilterFc      ) }, // 8 InitialFilterFc
		{ GEN_INT   | GEN_INT_LIMITQ       , _TIDESYNTHREGIONOFFSET(         int, initialFilterQ       ) }, // 9 InitialFilterQ
		{ GEN_INT   | GEN_INT_LIMIT12K     , _TIDESYNTHREGIONOFFSET(         int, modLfoToFilterFc     ) }, //10 ModLfoToFilterFc
		{ GEN_INT   | GEN_INT_LIMIT12K     , _TIDESYNTHREGIONOFFSET(         int, modEnvToFilterFc     ) }, //11 ModEnvToFilterFc
		{ GEN_UINT_ADD15                   , _TIDESYNTHREGIONOFFSET(unsigned int, end                  ) }, //12 EndAddrsCoarseOffset
		{ GEN_INT   | GEN_INT_LIMIT960     , _TIDESYNTHREGIONOFFSET(         int, modLfoToVolume       ) }, //13 ModLfoToVolume
		{ 0                                , (0                                                  ) }, //   Unused
		{ 0                                , (0                                                  ) }, //15 ChorusEffectsSend (unsupported)
		{ GEN_FLOAT | GEN_FLOAT_MAX1000    , _TIDESYNTHREGIONOFFSET(       float, reverbSend           ) }, //16 ReverbEffectsSend
		{ GEN_FLOAT | GEN_FLOAT_LIMITPAN   , _TIDESYNTHREGIONOFFSET(       float, pan                  ) }, //17 Pan
		{ 0                                , (0                                                  ) }, //   Unused
		{ 0                                , (0                                                  ) }, //   Unused
		{ 0                                , (0                                                  ) }, //   Unused
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONOFFSET(       float, delayModLFO          ) }, //21 DelayModLFO
		{ GEN_INT   | GEN_INT_LIMIT16K4500 , _TIDESYNTHREGIONOFFSET(         int, freqModLFO           ) }, //22 FreqModLFO
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONOFFSET(       float, delayVibLFO          ) }, //23 DelayVibLFO
		{ GEN_INT   | GEN_INT_LIMIT16K4500 , _TIDESYNTHREGIONOFFSET(         int, freqVibLFO           ) }, //24 FreqVibLFO
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONENVOFFSET(    float, modenv, delay        ) }, //25 DelayModEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, modenv, attack       ) }, //26 AttackModEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONENVOFFSET(    float, modenv, hold         ) }, //27 HoldModEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, modenv, decay        ) }, //28 DecayModEnv
		{ GEN_FLOAT | GEN_FLOAT_MAX1000    , _TIDESYNTHREGIONENVOFFSET(    float, modenv, sustain      ) }, //29 SustainModEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, modenv, release      ) }, //30 ReleaseModEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT1200  , _TIDESYNTHREGIONENVOFFSET(    float, modenv, keynumToHold ) }, //31 KeynumToModEnvHold
		{ GEN_FLOAT | GEN_FLOAT_LIMIT1200  , _TIDESYNTHREGIONENVOFFSET(    float, modenv, keynumToDecay) }, //32 KeynumToModEnvDecay
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, delay        ) }, //33 DelayVolEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, attack       ) }, //34 AttackVolEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K5K , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, hold         ) }, //35 HoldVolEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, decay        ) }, //36 DecayVolEnv
		{ GEN_FLOAT | GEN_FLOAT_MAX1440    , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, sustain      ) }, //37 SustainVolEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT12K8K , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, release      ) }, //38 ReleaseVolEnv
		{ GEN_FLOAT | GEN_FLOAT_LIMIT1200  , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, keynumToHold ) }, //39 KeynumToVolEnvHold
		{ GEN_FLOAT | GEN_FLOAT_LIMIT1200  , _TIDESYNTHREGIONENVOFFSET(    float, ampenv, keynumToDecay) }, //40 KeynumToVolEnvDecay
		{ 0                                , (0                                                  ) }, //   Instrument (special)
		{ 0                                , (0                                                  ) }, //   Reserved
		{ GEN_KEYRANGE                     , (0                                                  ) }, //43 KeyRange
		{ GEN_VELRANGE                     , (0                                                  ) }, //44 VelRange
		{ GEN_UINT_ADD15                   , _TIDESYNTHREGIONOFFSET(unsigned int, loop_start           ) }, //45 StartloopAddrsCoarseOffset
		{ 0                                , (0                                                  ) }, //46 Keynum (special)
		{ 0                                , (0                                                  ) }, //47 Velocity (special)
		{ GEN_FLOAT | GEN_FLOAT_LIMITATTN  , _TIDESYNTHREGIONOFFSET(       float, attenuation          ) }, //48 InitialAttenuation
		{ 0                                , (0                                                  ) }, //   Reserved
		{ GEN_UINT_ADD15                   , _TIDESYNTHREGIONOFFSET(unsigned int, loop_end             ) }, //50 EndloopAddrsCoarseOffset
		{ GEN_INT                          , _TIDESYNTHREGIONOFFSET(         int, transpose            ) }, //51 CoarseTune
		{ GEN_INT                          , _TIDESYNTHREGIONOFFSET(         int, tune                 ) }, //52 FineTune
		{ 0                                , (0                                                  ) }, //   SampleID (special)
		{ GEN_LOOPMODE                     , _TIDESYNTHREGIONOFFSET(         int, loop_mode            ) }, //54 SampleModes
		{ 0                                , (0                                                  ) }, //   Reserved
		{ GEN_INT                          , _TIDESYNTHREGIONOFFSET(         int, pitch_keytrack       ) }, //56 ScaleTuning
		{ GEN_GROUP                        , _TIDESYNTHREGIONOFFSET(unsigned int, group                ) }, //57 ExclusiveClass
		{ GEN_KEYCENTER                    , _TIDESYNTHREGIONOFFSET(         int, pitch_keycenter      ) }, //58 OverridingRootKey
	};
	#undef _TIDESYNTHREGIONOFFSET
	#undef _TIDESYNTHREGIONENVOFFSET
	if (amount)
	{
		int offset;
		if (genOper >= _GEN_MAX) return;
		offset = genMetas[genOper].offset;
		switch (genMetas[genOper].mode & _GEN_TYPE_MASK)
		{
			case GEN_FLOAT:      ((       float*)region)[offset]  = amount->shortAmount;     return;
			case GEN_INT:        ((         int*)region)[offset]  = amount->shortAmount;     return;
			case GEN_UINT_ADD:   ((unsigned int*)region)[offset] += amount->shortAmount;     return;
			case GEN_UINT_ADD15: ((unsigned int*)region)[offset] += amount->shortAmount * 32768; return;
			case GEN_KEYRANGE:   region->lokey = TIDESYNTH_RLO(*amount); region->hikey = TIDESYNTH_RHI(*amount); return;
			case GEN_VELRANGE:   region->lovel = TIDESYNTH_RLO(*amount); region->hivel = TIDESYNTH_RHI(*amount); return;
			case GEN_LOOPMODE:   region->loop_mode       = ((amount->wordAmount&3) == 3 ? TIDESYNTH_LOOPMODE_SUSTAIN : ((amount->wordAmount&3) == 1 ? TIDESYNTH_LOOPMODE_CONTINUOUS : TIDESYNTH_LOOPMODE_NONE)); return;
			case GEN_GROUP:      region->group           = amount->wordAmount;  return;
			case GEN_KEYCENTER:  region->pitch_keycenter = amount->shortAmount; return;
		}
	}
	else //merge regions and clamp values
	{
		for (genOper = 0; genOper != _GEN_MAX; genOper++)
		{
			int offset = genMetas[genOper].offset;
			switch (genMetas[genOper].mode & _GEN_TYPE_MASK)
			{
				case GEN_FLOAT:
				{
					float *val = &((float*)region)[offset], vfactor, vmin, vmax;
					*val += ((float*)merge_region)[offset];
					switch (genMetas[genOper].mode & _GEN_LIMIT_MASK)
					{
						case GEN_FLOAT_LIMIT12K5K: vfactor =   1.0f; vmin = -12000.0f; vmax = 5000.0f; break;
						case GEN_FLOAT_LIMIT12K8K: vfactor =   1.0f; vmin = -12000.0f; vmax = 8000.0f; break;
						case GEN_FLOAT_LIMIT1200:  vfactor =   1.0f; vmin =  -1200.0f; vmax = 1200.0f; break;
						case GEN_FLOAT_LIMITPAN:   vfactor = 0.001f; vmin =     -0.5f; vmax =    0.5f; break;
						// (TideSynth: a font's initialAttenuation in centibels is heard at 0.4 of itself, 0.04 dB each: the
						// E-mu cards' way, which fonts are balanced for and FluidSynth follows. It was 0.01)
						case GEN_FLOAT_LIMITATTN:  vfactor =  0.04f; vmin =   -144.0f; vmax =  144.0f; break; // (kept to 0 to 144 with the note's modulators)
						case GEN_FLOAT_MAX1000:    vfactor =   1.0f; vmin =      0.0f; vmax = 1000.0f; break;
						case GEN_FLOAT_MAX1440:    vfactor =   1.0f; vmin =      0.0f; vmax = 1440.0f; break;
						default: continue;
					}
					*val *= vfactor;
					if      (*val < vmin) *val = vmin;
					else if (*val > vmax) *val = vmax;
					continue;
				}
				case GEN_INT:
				{
					int *val = &((int*)region)[offset], vmin, vmax;
					*val += ((int*)merge_region)[offset];
					switch (genMetas[genOper].mode & _GEN_LIMIT_MASK)
					{
						case GEN_INT_LIMIT12K:     vmin = -12000; vmax = 12000; break;
						case GEN_INT_LIMITFC:      vmin = -32000; vmax = 32000; break; // (a preset may open a filter past 13500 for its modulators to close: GeneralUser GS's brass)
						case GEN_INT_LIMITQ:       vmin =      0; vmax =   960; break;
						case GEN_INT_LIMIT960:     vmin =   -960; vmax =   960; break;
						case GEN_INT_LIMIT16K4500: vmin = -16000; vmax =  4500; break;
						default: continue;
					}
					if      (*val < vmin) *val = vmin;
					else if (*val > vmax) *val = vmax;
					continue;
				}
				case GEN_UINT_ADD:
				{
					((unsigned int*)region)[offset] += ((unsigned int*)merge_region)[offset];
					continue;
				}
			}
		}
	}
}

static void tidesynth_region_envtosecs(struct tidesynth_envelope* p, TIDESYNTH_BOOL sustainIsGain)
{
	// EG times need to be converted from timecents to seconds.
	// Pin very short EG segments.  Timecents don't get to zero, and our EG is
	// happier with zero values.
	p->delay   = (p->delay   < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(p->delay));
	p->attack  = (p->attack  < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(p->attack));
	p->release = (p->release < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(p->release));

	// If we have dynamic hold or decay times depending on key number we need
	// to keep the values in timecents so we can calculate it during startNote
	if (!p->keynumToHold)  p->hold  = (p->hold  < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(p->hold));
	if (!p->keynumToDecay) p->decay = (p->decay < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(p->decay));

	if (p->sustain < 0.0f) p->sustain = 0.0f;
	else if (sustainIsGain) p->sustain = tidesynth_decibelsToGain(-p->sustain / 10.0f);
	else p->sustain = 1.0f - (p->sustain / 1000.0f);
}

// ---- TideSynth (2026-12-21): modulators ----
// A font says how its instruments answer the player with modulators: GeneralUser GS opens a slap bass's filter with the
// velocity, and gives each instrument its own velocity curve. They are gathered for each region when the font loads and
// worked out once, when a note starts: every one in the font that is not an effect's send has the velocity or the key as
// its source, which a note never changes. Nothing is added to the rendering of a sample or a block.
//  - The defaults (8.4) a font may replace: velocity to attenuation and to the filter, the mod wheel to the vibrato (its
//    place at the note's start), controller 91 to the reverb's send. The volume, pan, expression and pitch bend ones are the channel's own code here.
//  - An instrument's zone replaces its global zone's or a default with the same source, destination and amount source; a
//    preset's (its zone over its global zone) is added on top (9.5).
enum { TIDESYNTH_MOD_VELATT = 0x0502, TIDESYNTH_MOD_VELFC = 0x0102, TIDESYNTH_MOD_WHEEL = 0x0081, TIDESYNTH_MOD_REVERB = 0x00DB, TIDESYNTH_MOD_ZONEMAX = 64 };
struct tidesynth_modlist { struct tidesynth_mod m[TIDESYNTH_MOD_ZONEMAX]; int n; };

static void tidesynth_modlist_set(struct tidesynth_modlist* l, tidesynth_u16 src, tidesynth_u16 dst, tidesynth_s16 amount, tidesynth_u16 amtSrc, tidesynth_u16 transform)
{
	int i;
	for (i = 0; i < l->n; i++)
		if (l->m[i].src == src && l->m[i].dst == dst && l->m[i].amtSrc == amtSrc && l->m[i].transform == transform) break;
	if (i == TIDESYNTH_MOD_ZONEMAX) return;
	if (i == l->n) l->n++;
	l->m[i].src = src; l->m[i].dst = dst; l->m[i].amtSrc = amtSrc; l->m[i].transform = transform; l->m[i].amount = amount;
}

// the generators a modulator can move here (the rest of the font's are left out as it loads)
static float* tidesynth_mod_target(struct tidesynth_region* r, int dst, float* asFloat, int** asInt)
{
	*asInt = TIDESYNTH_NULL;
	switch (dst)
	{
		case  0: *asInt = (int*)&r->offset;     break; // (tidesynth_voice_modulate keeps it inside the sample)
		case  5: *asInt = &r->modLfoToPitch;    break;
		case  6: *asInt = &r->vibLfoToPitch;    break;
		case  7: *asInt = &r->modEnvToPitch;    break;
		case  8: *asInt = &r->initialFilterFc;  break;
		case  9: *asInt = &r->initialFilterQ;   break;
		case 10: *asInt = &r->modLfoToFilterFc; break;
		case 11: *asInt = &r->modEnvToFilterFc; break;
		case 13: *asInt = &r->modLfoToVolume;   break;
		case 52: *asInt = &r->tune;             break;
		case 26: return &r->modenv.attack;
		case 27: return &r->modenv.hold;
		case 28: return &r->modenv.decay;
		case 30: return &r->modenv.release;
		case 34: return &r->ampenv.attack;
		case 35: return &r->ampenv.hold;
		case 36: return &r->ampenv.decay;
		case 38: return &r->ampenv.release;
		case 16: case 48: return asFloat; // (the reverb's send, the attenuation: the note's own)
	}
	return TIDESYNTH_NULL;
}

static int tidesynth_region_addmods(tidesynth* f, struct tidesynth_region* region, const struct tidesynth_modlist* l)
{
	int i; float att; int* asInt;
	for (i = 0; i < l->n; i++)
	{
		const struct tidesynth_mod* m = &l->m[i];
		int cc = (m->src & 0x80 ? m->src & 0x7F : -1);
		if (!m->amount || (cc >= 0 && cc != 1 && cc != 91) || (cc < 0 && (m->src & 0x7F) != 2 && (m->src & 0x7F) != 3)) continue;
		if (!tidesynth_mod_target(region, m->dst, &att, &asInt) && !asInt) continue;
		if (f->modNum == f->modMax)
		{
			struct tidesynth_mod* more = (struct tidesynth_mod*)TIDESYNTH_REALLOC(f->mods, (f->modMax + 256) * sizeof(struct tidesynth_mod));
			if (!more) return 0;
			f->mods = more; f->modMax += 256;
		}
		f->mods[f->modNum++] = *m;
		region->modNum++;
	}
	return 1;
}

// a source's value, 0 to 1 (or -1 to 1), by its flags: bit 8 turned round, bit 9 both ways, bits 10 up the curve (8.2)
static float tidesynth_mod_source(tidesynth_u16 op, int key, int vel, const struct tidesynth_channel* c)
{
	float x, s = 1.0f;
	int index = op & 0x7F, type = op >> 10;
	if (op & 0x80) x = (index == 1 ? (c ? c->modWheel : 0) : index == 91 ? (c ? c->reverbDepth : TIDESYNTH_REVERB_DEPTH) : 0) / 127.0f;
	else if (index == 0) return 1.0f;
	else if (index == 2) x = vel / 127.0f;
	else if (index == 3) x = key / 127.0f;
	else return 0.0f;
	if (op & 0x100) x = 1.0f - x;
	if (type == 3) return (x >= 0.5f ? 1.0f : (op & 0x200 ? -1.0f : 0.0f));
	if (op & 0x200) { x = 2.0f * x - 1.0f; if (x < 0) { x = -x; s = -1.0f; } }
	if (type == 1) x = (x >= 1.0f ? 1.0f : -(5.0f / 12.0f) * (float)TIDESYNTH_LOG10(1.0f - x));       // concave: 96 dB of squared level
	else if (type == 2) x = (x <= 0.0f ? 0.0f : 1.0f + (5.0f / 12.0f) * (float)TIDESYNTH_LOG10(x));   // convex
	return s * (x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x);
}

static float tidesynth_modulate_seconds(float seconds, float timecents)
{
	timecents += (seconds > 0 ? (float)(1200.0 * 3.32192809488736234787 * TIDESYNTH_LOG10(seconds)) : -12000.0f);
	return (timecents < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(timecents > 8000.0f ? 8000.0f : timecents));
}

// the note's modulators into the voice: its region changed where they change it; the note's attenuation, the region's with theirs, dB
static float tidesynth_voice_modulate(tidesynth* f, struct tidesynth_voice* v, struct tidesynth_region* region, int key, int vel, const struct tidesynth_channel* c)
{
	struct tidesynth_mod *m = f->mods + region->modFirst, *mEnd = m + region->modNum;
	float attenuation = 0, send = region->reverbSend;
	v->region = region;
	v->regionIsOwn = 0;
	for (; m != mEnd; m++)
	{
		float amount, *asFloat; int* asInt;
		amount = m->amount * tidesynth_mod_source(m->src, key, vel, c);
		if (amount) amount *= tidesynth_mod_source(m->amtSrc, key, vel, c);
		if (!amount) continue;
		if (m->transform == 2 && amount < 0) amount = -amount;
		if (m->dst == 48) { attenuation += amount; continue; }
		if (m->dst == 16) { send += amount; continue; }
		if (!v->regionIsOwn) { v->own = *region; v->region = &v->own; v->regionIsOwn = 1; }
		asFloat = tidesynth_mod_target(&v->own, m->dst, TIDESYNTH_NULL, &asInt);
		if (m->dst == 0) { double o = (double)v->own.offset + amount; v->own.offset = (o < 0 ? 0 : o > v->own.end ? v->own.end : (unsigned int)o); }
		else if (asInt) *asInt += (int)(amount + (amount < 0 ? -0.5f : 0.5f));
		else if ((asFloat == &v->own.ampenv.hold && v->own.ampenv.keynumToHold) || (asFloat == &v->own.ampenv.decay && v->own.ampenv.keynumToDecay)
			|| (asFloat == &v->own.modenv.hold && v->own.modenv.keynumToHold) || (asFloat == &v->own.modenv.decay && v->own.modenv.keynumToDecay)) *asFloat += amount; // (still in timecents)
		else *asFloat = tidesynth_modulate_seconds(*asFloat, amount);
	}
	if (!v->regionIsOwn && (region->initialFilterFc < 1500 || region->initialFilterFc > 13500)) { v->own = *region; v->region = &v->own; v->regionIsOwn = 1; }
	if (v->regionIsOwn)
	{
		if (v->own.initialFilterFc < 1500) v->own.initialFilterFc = 1500; else if (v->own.initialFilterFc > 13500) v->own.initialFilterFc = 13500;
		if (v->own.initialFilterQ < 0) v->own.initialFilterQ = 0; else if (v->own.initialFilterQ > 960) v->own.initialFilterQ = 960;
		if (v->own.modEnvToFilterFc < -12000) v->own.modEnvToFilterFc = -12000; else if (v->own.modEnvToFilterFc > 12000) v->own.modEnvToFilterFc = 12000;
	}
	v->send = (send < 0.0f ? 0.0f : send > 1000.0f ? 1.0f : send * 0.001f);
	attenuation = region->attenuation + attenuation * 0.1f; // (a modulator's centibels are whole ones, not the generator's 0.4)
	return (attenuation < 0.0f ? 0.0f : attenuation > 144.0f ? 144.0f : attenuation);
}

static int tidesynth_load_presets(tidesynth* res, struct tidesynth_hydra *hydra, unsigned int fontSampleCount)
{
	enum { GenInstrument = 41, GenKeyRange = 43, GenVelRange = 44, GenSampleID = 53 };
	// Read each preset.
	struct tidesynth_hydra_phdr *pphdr, *pphdrMax;
	res->presetNum = hydra->phdrNum - 1;
	res->presets = (struct tidesynth_preset*)TIDESYNTH_MALLOC(res->presetNum * sizeof(struct tidesynth_preset));
	if (!res->presets) return 0;
	else { int i; for (i = 0; i != res->presetNum; i++) res->presets[i].regions = TIDESYNTH_NULL; }
	for (pphdr = hydra->phdrs, pphdrMax = pphdr + hydra->phdrNum - 1; pphdr != pphdrMax; pphdr++)
	{
		int sortedIndex = 0, region_index = 0;
		struct tidesynth_hydra_phdr *otherphdr;
		struct tidesynth_preset* preset;
		struct tidesynth_hydra_pbag *ppbag, *ppbagEnd;
		struct tidesynth_region globalRegion;
		struct tidesynth_modlist globalMods, presetMods, instMods, zoneMods;
		globalMods.n = 0;
		for (otherphdr = hydra->phdrs; otherphdr != pphdrMax; otherphdr++)
		{
			if (otherphdr == pphdr || otherphdr->bank > pphdr->bank) continue;
			else if (otherphdr->bank < pphdr->bank) sortedIndex++;
			else if (otherphdr->preset > pphdr->preset) continue;
			else if (otherphdr->preset < pphdr->preset) sortedIndex++;
			else if (otherphdr < pphdr) sortedIndex++;
		}

		preset = &res->presets[sortedIndex];
		TIDESYNTH_MEMCPY(preset->presetName, pphdr->presetName, sizeof(preset->presetName));
		preset->presetName[sizeof(preset->presetName)-1] = '\0'; //should be zero terminated in source file but make sure
		preset->bank = pphdr->bank;
		preset->preset = pphdr->preset;
		preset->regionNum = 0;

		//count regions covered by this preset
		for (ppbag = hydra->pbags + pphdr->presetBagNdx, ppbagEnd = hydra->pbags + pphdr[1].presetBagNdx; ppbag != ppbagEnd; ppbag++)
		{
			unsigned char plokey = 0, phikey = 127, plovel = 0, phivel = 127;
			struct tidesynth_hydra_pgen *ppgen, *ppgenEnd; struct tidesynth_hydra_inst *pinst; struct tidesynth_hydra_ibag *pibag, *pibagEnd; struct tidesynth_hydra_igen *pigen, *pigenEnd;
			for (ppgen = hydra->pgens + ppbag->genNdx, ppgenEnd = hydra->pgens + ppbag[1].genNdx; ppgen != ppgenEnd; ppgen++)
			{
				if (ppgen->genOper == GenKeyRange) { plokey = TIDESYNTH_RLO(ppgen->genAmount); phikey = TIDESYNTH_RHI(ppgen->genAmount); continue; }
				if (ppgen->genOper == GenVelRange) { plovel = TIDESYNTH_RLO(ppgen->genAmount); phivel = TIDESYNTH_RHI(ppgen->genAmount); continue; }
				if (ppgen->genOper != GenInstrument) continue;
				if (ppgen->genAmount.wordAmount >= hydra->instNum) continue;
				pinst = hydra->insts + ppgen->genAmount.wordAmount;
				for (pibag = hydra->ibags + pinst->instBagNdx, pibagEnd = hydra->ibags + pinst[1].instBagNdx; pibag != pibagEnd; pibag++)
				{
					unsigned char ilokey = 0, ihikey = 127, ilovel = 0, ihivel = 127;
					for (pigen = hydra->igens + pibag->instGenNdx, pigenEnd = hydra->igens + pibag[1].instGenNdx; pigen != pigenEnd; pigen++)
					{
						if (pigen->genOper == GenKeyRange) { ilokey = TIDESYNTH_RLO(pigen->genAmount); ihikey = TIDESYNTH_RHI(pigen->genAmount); continue; }
						if (pigen->genOper == GenVelRange) { ilovel = TIDESYNTH_RLO(pigen->genAmount); ihivel = TIDESYNTH_RHI(pigen->genAmount); continue; }
						if (pigen->genOper == GenSampleID && ihikey >= plokey && ilokey <= phikey && ihivel >= plovel && ilovel <= phivel) preset->regionNum++;
					}
				}
			}
		}

		preset->regions = (struct tidesynth_region*)TIDESYNTH_MALLOC(preset->regionNum * sizeof(struct tidesynth_region));
		if (!preset->regions)
		{
			int i; for (i = 0; i != res->presetNum; i++) TIDESYNTH_FREE(res->presets[i].regions);
			TIDESYNTH_FREE(res->presets);
			return 0;
		}
		tidesynth_region_clear(&globalRegion, TIDESYNTH_TRUE);

		// Zones.
		for (ppbag = hydra->pbags + pphdr->presetBagNdx, ppbagEnd = hydra->pbags + pphdr[1].presetBagNdx; ppbag != ppbagEnd; ppbag++)
		{
			struct tidesynth_hydra_pgen *ppgen, *ppgenEnd; struct tidesynth_hydra_inst *pinst; struct tidesynth_hydra_ibag *pibag, *pibagEnd; struct tidesynth_hydra_igen *pigen, *pigenEnd;
			struct tidesynth_region presetRegion = globalRegion;
			struct tidesynth_hydra_pmod *ppmod, *ppmodEnd;
			int hadGenInstrument = 0;
			presetMods = globalMods;
			for (ppmod = hydra->pmods + ppbag->modNdx, ppmodEnd = hydra->pmods + ppbag[1].modNdx; ppmod < ppmodEnd; ppmod++)
				tidesynth_modlist_set(&presetMods, ppmod->modSrcOper, ppmod->modDestOper, ppmod->modAmount, ppmod->modAmtSrcOper, ppmod->modTransOper);

			// Generators.
			for (ppgen = hydra->pgens + ppbag->genNdx, ppgenEnd = hydra->pgens + ppbag[1].genNdx; ppgen != ppgenEnd; ppgen++)
			{
				// Instrument.
				if (ppgen->genOper == GenInstrument)
				{
					struct tidesynth_region instRegion;
					tidesynth_u16 whichInst = ppgen->genAmount.wordAmount;
					if (whichInst >= hydra->instNum) continue;

					tidesynth_region_clear(&instRegion, TIDESYNTH_FALSE);
					instMods.n = 0;
					tidesynth_modlist_set(&instMods, TIDESYNTH_MOD_VELATT, 48, 960, 0, 0);
					tidesynth_modlist_set(&instMods, TIDESYNTH_MOD_VELFC, 8, -2400, 0, 0);
					tidesynth_modlist_set(&instMods, TIDESYNTH_MOD_WHEEL, 6, 50, 0, 0);
					tidesynth_modlist_set(&instMods, TIDESYNTH_MOD_REVERB, 16, 200, 0, 0);
					pinst = &hydra->insts[whichInst];
					for (pibag = hydra->ibags + pinst->instBagNdx, pibagEnd = hydra->ibags + pinst[1].instBagNdx; pibag != pibagEnd; pibag++)
					{
						// Generators.
						struct tidesynth_region zoneRegion = instRegion;
						struct tidesynth_hydra_imod *pimod, *pimodEnd;
						int hadSampleID = 0;
						zoneMods = instMods;
						for (pimod = hydra->imods + pibag->instModNdx, pimodEnd = hydra->imods + pibag[1].instModNdx; pimod < pimodEnd; pimod++)
							tidesynth_modlist_set(&zoneMods, pimod->modSrcOper, pimod->modDestOper, pimod->modAmount, pimod->modAmtSrcOper, pimod->modTransOper);
						for (pigen = hydra->igens + pibag->instGenNdx, pigenEnd = hydra->igens + pibag[1].instGenNdx; pigen != pigenEnd; pigen++)
						{
							if (pigen->genOper == GenSampleID)
							{
								struct tidesynth_hydra_shdr* pshdr;

								//preset region key and vel ranges are a filter for the zone regions
								if (zoneRegion.hikey < presetRegion.lokey || zoneRegion.lokey > presetRegion.hikey) continue;
								if (zoneRegion.hivel < presetRegion.lovel || zoneRegion.lovel > presetRegion.hivel) continue;
								if (presetRegion.lokey > zoneRegion.lokey) zoneRegion.lokey = presetRegion.lokey;
								if (presetRegion.hikey < zoneRegion.hikey) zoneRegion.hikey = presetRegion.hikey;
								if (presetRegion.lovel > zoneRegion.lovel) zoneRegion.lovel = presetRegion.lovel;
								if (presetRegion.hivel < zoneRegion.hivel) zoneRegion.hivel = presetRegion.hivel;

								//sum regions
								tidesynth_region_operator(&zoneRegion, 0, TIDESYNTH_NULL, &presetRegion);

								// EG times need to be converted from timecents to seconds.
								tidesynth_region_envtosecs(&zoneRegion.ampenv, TIDESYNTH_TRUE);
								tidesynth_region_envtosecs(&zoneRegion.modenv, TIDESYNTH_FALSE);

								// LFO times need to be converted from timecents to seconds.
								zoneRegion.delayModLFO = (zoneRegion.delayModLFO < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(zoneRegion.delayModLFO));
								zoneRegion.delayVibLFO = (zoneRegion.delayVibLFO < -11950.0f ? 0.0f : tidesynth_timecents2Secsf(zoneRegion.delayVibLFO));

								// Fixup sample positions
								pshdr = &hydra->shdrs[pigen->genAmount.wordAmount];
								zoneRegion.offset += pshdr->start;
								zoneRegion.end += pshdr->end;
								zoneRegion.loop_start += pshdr->startLoop;
								zoneRegion.loop_end += pshdr->endLoop;
								if (pshdr->endLoop > 0) zoneRegion.loop_end -= 1;
								if (zoneRegion.loop_end > fontSampleCount) zoneRegion.loop_end = fontSampleCount;
								if (zoneRegion.pitch_keycenter == -1) zoneRegion.pitch_keycenter = pshdr->originalPitch;
								zoneRegion.tune += pshdr->pitchCorrection;
								zoneRegion.sample_rate = pshdr->sampleRate;
								if (zoneRegion.end && zoneRegion.end < fontSampleCount) zoneRegion.end++;
								else zoneRegion.end = fontSampleCount;

								zoneRegion.modFirst = res->modNum;
								zoneRegion.modNum = 0;
								if (!tidesynth_region_addmods(res, &zoneRegion, &zoneMods) || !tidesynth_region_addmods(res, &zoneRegion, &presetMods)) return 0;

								preset->regions[region_index] = zoneRegion;
								region_index++;
								hadSampleID = 1;
							}
							else tidesynth_region_operator(&zoneRegion, pigen->genOper, &pigen->genAmount, TIDESYNTH_NULL);
						}

						// Handle instrument's global zone.
						if (pibag == hydra->ibags + pinst->instBagNdx && !hadSampleID)
						{
							instRegion = zoneRegion;
							instMods = zoneMods;
						}
					}
					hadGenInstrument = 1;
				}
				else tidesynth_region_operator(&presetRegion, ppgen->genOper, &ppgen->genAmount, TIDESYNTH_NULL);
			}

			// Handle preset's global zone.
			if (ppbag == hydra->pbags + pphdr->presetBagNdx && !hadGenInstrument)
			{
				globalRegion = presetRegion;
				globalMods = presetMods;
			}
		}
	}
	return 1;
}

#ifdef STB_VORBIS_INCLUDE_STB_VORBIS_H
static int tidesynth_decode_ogg(const tidesynth_u8 *pSmpl, const tidesynth_u8 *pSmplEnd, short** pRes, tidesynth_u32* pResNum, tidesynth_u32* pResMax, tidesynth_u32 resInitial)
{
	short *res = *pRes, *oldres; tidesynth_u32 resNum = *pResNum; tidesynth_u32 resMax = *pResMax; stb_vorbis *v;

	// Use whatever stb_vorbis API that is available (either pull or push)
	#if !defined(STB_VORBIS_NO_PULLDATA_API) && !defined(STB_VORBIS_NO_FROMMEMORY)
	v = stb_vorbis_open_memory(pSmpl, (int)(pSmplEnd - pSmpl), TIDESYNTH_NULL, TIDESYNTH_NULL);
	#else
	{ int use, err; v = stb_vorbis_open_pushdata(pSmpl, (int)(pSmplEnd - pSmpl), &use, &err, TIDESYNTH_NULL); pSmpl += use; }
	#endif
	if (v == TIDESYNTH_NULL) return 0;

	for (;;)
	{
		float** outputs; int n_samples;

		// Decode one frame of vorbis samples with whatever stb_vorbis API that is available
		#if !defined(STB_VORBIS_NO_PULLDATA_API) && !defined(STB_VORBIS_NO_FROMMEMORY)
		n_samples = stb_vorbis_get_frame_float(v, TIDESYNTH_NULL, &outputs);
		if (!n_samples) break;
		#else
		if (pSmpl >= pSmplEnd) break;
		{ int use = stb_vorbis_decode_frame_pushdata(v, pSmpl, (int)(pSmplEnd - pSmpl), TIDESYNTH_NULL, &outputs, &n_samples); pSmpl += use; }
		if (!n_samples) continue;
		#endif

		// Expand our output buffer if necessary then copy over the decoded frame samples
		resNum += n_samples;
		if (resNum > resMax)
		{
			do { resMax += (resMax ? (resMax < 1048576 ? resMax : 1048576) : resInitial); } while (resNum > resMax);
			oldres = res;
			res = (short*)TIDESYNTH_REALLOC(res, resMax * sizeof(short));
			if (!res) { TIDESYNTH_FREE(oldres); stb_vorbis_close(v); return 0; }
		}
		{ int k; for (k = 0; k < n_samples; k++) { float x = outputs[0][k] * 32767.0f; res[resNum - n_samples + k] = (short)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : x); } }
	}
	stb_vorbis_close(v);
	*pRes = res; *pResNum = resNum; *pResMax = resMax;
	return 1;
}

static int tidesynth_decode_sf3_samples(const void* rawBuffer, short** pFloatBuffer, unsigned int* pSmplCount, struct tidesynth_hydra *hydra)
{
	const tidesynth_u8* smplBuffer = (const tidesynth_u8*)rawBuffer;
	tidesynth_u32 smplLength = *pSmplCount, resNum = 0, resMax = 0, resInitial = (smplLength > 0x100000 ? (smplLength & ~0xFFFFF) : 65536);
	short *res = TIDESYNTH_NULL, *oldres;
	int i, shdrLast = hydra->shdrNum - 1, is_sf3 = 0;
	for (i = 0; i <= shdrLast; i++)
	{
		struct tidesynth_hydra_shdr *shdr = &hydra->shdrs[i];
		if (shdr->sampleType & 0x30) // compression flags (sometimes Vorbis flag)
		{
			const tidesynth_u8 *pSmpl = smplBuffer + shdr->start, *pSmplEnd = smplBuffer + shdr->end;
			if (pSmpl + 4 > pSmplEnd || !TIDESYNTH_FourCCEquals(pSmpl, "OggS"))
			{
				shdr->start = shdr->end = shdr->startLoop = shdr->endLoop = 0;
				continue;
			}

			// Fix up sample indices in shdr (end index is set after decoding)
			shdr->start = resNum;
			shdr->startLoop += resNum;
			shdr->endLoop += resNum;
			if (!tidesynth_decode_ogg(pSmpl, pSmplEnd, &res, &resNum, &resMax, resInitial)) { TIDESYNTH_FREE(res); return 0; }
			shdr->end = resNum;
			is_sf3 = 1;
		}
		else // raw PCM sample
		{
			short *out; short *in = (short*)smplBuffer + resNum, *inEnd; tidesynth_u32 oldResNum = resNum;
			if (is_sf3) // Fix up sample indices in shdr
			{
				tidesynth_u32 fix_offset = resNum - shdr->start;
				in -= fix_offset;
				shdr->start = resNum;
				shdr->end += fix_offset;
				shdr->startLoop += fix_offset;
				shdr->endLoop += fix_offset;
			}
			inEnd = in + ((shdr->end >= shdr->endLoop ? shdr->end : shdr->endLoop) - resNum);
			if (i == shdrLast || (tidesynth_u8*)inEnd > (smplBuffer + smplLength)) inEnd = (short*)(smplBuffer + smplLength);
			if (inEnd <= in) continue;

			// expand our output buffer if necessary then convert the PCM data from short to float
			resNum += (tidesynth_u32)(inEnd - in);
			if (resNum > resMax)
			{
				do { resMax += (resMax ? (resMax < 1048576 ? resMax : 1048576) : resInitial); } while (resNum > resMax);
				oldres = res;
				res = (short*)TIDESYNTH_REALLOC(res, resMax * sizeof(short));
				if (!res) { TIDESYNTH_FREE(oldres); return 0; }
			}

			for (out = res + oldResNum; in < inEnd;)
				*(out++) = *(in++);
		}
	}

	// Trim the sample buffer down then return success (unless out of memory)
	if (!(*pFloatBuffer = (short*)TIDESYNTH_REALLOC(res, resNum * sizeof(short)))) *pFloatBuffer = res;
	*pSmplCount = resNum;
	return (res ? 1 : 0);
}
#endif

static int tidesynth_load_samples(void** pRawBuffer, short** pFloatBuffer, unsigned int* pSmplCount, struct tidesynth_riffchunk *chunkSmpl, struct tidesynth_stream* stream)
{
	#ifdef STB_VORBIS_INCLUDE_STB_VORBIS_H
	// With OGG Vorbis support we cannot pre-allocate the memory for tidesynth_decode_sf3_samples
	tidesynth_u32 resNum, resMax; short* oldres;
	*pSmplCount = chunkSmpl->size;
	*pRawBuffer = (void*)TIDESYNTH_MALLOC(*pSmplCount);
	if (!*pRawBuffer || !stream->read(stream->data, *pRawBuffer, chunkSmpl->size)) return 0;
	if (chunkSmpl->id[3] != 'o') return 1;

	// Decode custom .sfo 'smpo' format where all samples are in a single ogg stream
	resNum = resMax = 0;
	if (!tidesynth_decode_ogg((tidesynth_u8*)*pRawBuffer, (tidesynth_u8*)*pRawBuffer + chunkSmpl->size, pFloatBuffer, &resNum, &resMax, 65536)) return 0;
	oldres = *pFloatBuffer;
	if (!(*pFloatBuffer = (short*)TIDESYNTH_REALLOC(*pFloatBuffer, resNum * sizeof(short)))) *pFloatBuffer = oldres;
	*pSmplCount = resNum;
	return (*pFloatBuffer ? 1 : 0);
	#else
	// Keep the samples as 16-bit PCM (swapped to host order on big-endian machines): render converts to float
	(void)pRawBuffer;
	*pSmplCount = chunkSmpl->size / (unsigned int)sizeof(short);
	*pFloatBuffer = (short*)TIDESYNTH_MALLOC(*pSmplCount * sizeof(short));
	if (!*pFloatBuffer || !stream->read(stream->data, *pFloatBuffer, *pSmplCount * (unsigned int)sizeof(short))) return 0;
#ifdef TIDESYNTH_BIG_ENDIAN
	{ unsigned short *w = (unsigned short*)*pFloatBuffer; unsigned int n; for (n = 0; n < *pSmplCount; n++) w[n] = (unsigned short)((w[n] >> 8) | (w[n] << 8)); }
#endif
	return 1;
	#endif
}

// TideSynth (2026-12-21): a volume envelope's decay or release time is the time to fall 96 dB (FluidSynth's; the
// specification says 100), so its level falls by e^-11.05 over it; TinySoundFont's 80 dB, LinuxSampler's, rang longer
#define TIDESYNTH_ENVELOPE_FALL 11.0524f
#define TIDESYNTH_INAUDIBLE 4e-5f

static int tidesynth_voice_envelope_release_samples(struct tidesynth_voice_envelope* e, float outSampleRate)
{
	return (int)((e->parameters.release <= 0 ? TIDESYNTH_FASTRELEASETIME : e->parameters.release) * outSampleRate);
}

static void tidesynth_voice_envelope_nextsegment(struct tidesynth_voice_envelope* e, short active_segment, float outSampleRate)
{
	switch (active_segment)
	{
		case TIDESYNTH_SEGMENT_NONE:
			e->samplesUntilNextSegment = (int)(e->parameters.delay * outSampleRate);
			if (e->samplesUntilNextSegment > 0)
			{
				e->segment = TIDESYNTH_SEGMENT_DELAY;
				e->segmentIsExponential = TIDESYNTH_FALSE;
				e->level = 0.0;
				e->slope = 0.0;
				return;
			}
			/* fall through */
		case TIDESYNTH_SEGMENT_DELAY:
			e->samplesUntilNextSegment = (int)(e->parameters.attack * outSampleRate);
			if (e->samplesUntilNextSegment > 0)
			{
				e->segment = TIDESYNTH_SEGMENT_ATTACK;
				e->segmentIsExponential = TIDESYNTH_FALSE;
				e->level = 0.0f;
				e->slope = 1.0f / e->samplesUntilNextSegment;
				return;
			}
			/* fall through */
		case TIDESYNTH_SEGMENT_ATTACK:
			e->samplesUntilNextSegment = (int)(e->parameters.hold * outSampleRate);
			if (e->samplesUntilNextSegment > 0)
			{
				e->segment = TIDESYNTH_SEGMENT_HOLD;
				e->segmentIsExponential = TIDESYNTH_FALSE;
				e->level = 1.0f;
				e->slope = 0.0f;
				return;
			}
			/* fall through */
		case TIDESYNTH_SEGMENT_HOLD:
			e->samplesUntilNextSegment = (int)(e->parameters.decay * outSampleRate);
			if (e->samplesUntilNextSegment > 0)
			{
				e->segment = TIDESYNTH_SEGMENT_DECAY;
				e->level = 1.0f;
				if (e->isAmpEnv)
				{
					float logSlope = -TIDESYNTH_ENVELOPE_FALL / e->samplesUntilNextSegment;
					e->slope = TIDESYNTH_EXPF(logSlope);
					e->segmentIsExponential = TIDESYNTH_TRUE;
					if (e->parameters.sustain > 0.0f)
					{
						// Again, this is following LinuxSampler's example, which is similar to
						// SF2-style decay, where "decay" specifies the time it would take to
						// get to zero, not to the sustain level.  The SFZ spec is not that
						// specific about what "decay" means, so perhaps it's really supposed
						// to specify the time to reach the sustain level.
						e->samplesUntilNextSegment = (int)(TIDESYNTH_LOG(e->parameters.sustain) / logSlope);
					}
				}
				else
				{
					e->slope = -1.0f / e->samplesUntilNextSegment;
					e->samplesUntilNextSegment = (int)(e->parameters.decay * (1.0f - e->parameters.sustain) * outSampleRate);
					e->segmentIsExponential = TIDESYNTH_FALSE;
				}
				return;
			}
			/* fall through */
		case TIDESYNTH_SEGMENT_DECAY:
			e->segment = TIDESYNTH_SEGMENT_SUSTAIN;
			e->level = e->parameters.sustain;
			e->slope = 0.0f;
			e->samplesUntilNextSegment = 0x7FFFFFFF;
			e->segmentIsExponential = TIDESYNTH_FALSE;
			return;
		case TIDESYNTH_SEGMENT_SUSTAIN:
			e->segment = TIDESYNTH_SEGMENT_RELEASE;
			e->samplesUntilNextSegment = tidesynth_voice_envelope_release_samples(e, outSampleRate);
			if (e->isAmpEnv)
			{
				float logSlope = -TIDESYNTH_ENVELOPE_FALL / e->samplesUntilNextSegment;
				e->slope = TIDESYNTH_EXPF(logSlope);
				e->segmentIsExponential = TIDESYNTH_TRUE;
			}
			else
			{
				e->slope = -e->level / e->samplesUntilNextSegment;
				e->segmentIsExponential = TIDESYNTH_FALSE;
			}
			return;
		case TIDESYNTH_SEGMENT_RELEASE:
		default:
			e->segment = TIDESYNTH_SEGMENT_DONE;
			e->segmentIsExponential = TIDESYNTH_FALSE;
			e->level = e->slope = 0.0f;
			e->samplesUntilNextSegment = 0x7FFFFFF;
	}
}

static void tidesynth_voice_envelope_setup(struct tidesynth_voice_envelope* e, struct tidesynth_envelope* new_parameters, int midiNoteNumber, short midiVelocity, TIDESYNTH_BOOL isAmpEnv, float outSampleRate)
{
	e->parameters = *new_parameters;
	if (e->parameters.keynumToHold)
	{
		e->parameters.hold += e->parameters.keynumToHold * (60.0f - midiNoteNumber);
		e->parameters.hold = (e->parameters.hold < -10000.0f ? 0.0f : tidesynth_timecents2Secsf(e->parameters.hold));
	}
	if (e->parameters.keynumToDecay)
	{
		e->parameters.decay += e->parameters.keynumToDecay * (60.0f - midiNoteNumber);
		e->parameters.decay = (e->parameters.decay < -10000.0f ? 0.0f : tidesynth_timecents2Secsf(e->parameters.decay));
	}
	e->midiVelocity = midiVelocity;
	e->isAmpEnv = isAmpEnv;
	tidesynth_voice_envelope_nextsegment(e, TIDESYNTH_SEGMENT_NONE, outSampleRate);
}

static void tidesynth_voice_envelope_process(struct tidesynth_voice_envelope* e, int numSamples, float outSampleRate)
{
	if (e->slope)
	{
#ifndef TIDESYNTH_NO_FAST_MATH
		if (e->segmentIsExponential && tidesynth_fast_math && numSamples > 0) e->level *= tidesynth_powi_block(e->slope, numSamples);
		else
#endif
		if (e->segmentIsExponential) e->level *= tidesynth_powf_block(e->slope, numSamples);
		else e->level += (e->slope * numSamples);
	}
	if ((e->samplesUntilNextSegment -= numSamples) <= 0)
		tidesynth_voice_envelope_nextsegment(e, e->segment, outSampleRate);
}

// the modulation envelope as the pitch and the filter hear it: its attack is convex (the specification's 8.1.3,
// attackModEnv), quick off the bottom and slow to the top; the rest of it straight
static float tidesynth_voice_modenv_level(const struct tidesynth_voice_envelope* e)
{
	float x;
	if (e->segment != TIDESYNTH_SEGMENT_ATTACK) return e->level;
	x = e->level;
	x = (x <= 0.004f ? 0.0f : 1.0f + (5.0f / 12.0f) * (float)TIDESYNTH_LOG10(x));
	return (x < 0.0f ? 0.0f : x);
}

static void tidesynth_voice_lowpass_setup(struct tidesynth_voice_lowpass* e, float Fc)
{
	// Lowpass filter from http://www.earlevel.com/main/2012/11/26/biquad-c-source-code/
	double K = TIDESYNTH_TAN(TIDESYNTH_PI * Fc), KK = K * K;
	double norm = 1 / (1 + K * e->QInv + KK);
	e->a0 = KK * norm;
	e->a1 = 2 * e->a0;
	e->b1 = 2 * (KK - 1) * norm;
	e->b2 = (1 - K * e->QInv + KK) * norm;
}

static float tidesynth_voice_lowpass_process(struct tidesynth_voice_lowpass* e, double In)
{
	double Out = In * e->a0 + e->z1; e->z1 = In * e->a1 + e->z2 - e->b1 * Out; e->z2 = In * e->a0 - e->b2 * Out; return (float)Out;
}

static void tidesynth_voice_lfo_setup(struct tidesynth_voice_lfo* e, float delay, int freqCents, float outSampleRate)
{
	e->samplesUntil = (int)(delay * outSampleRate);
	e->delta = (4.0f * tidesynth_cents2Hertz((float)freqCents) / outSampleRate);
	e->level = 0;
}

static void tidesynth_voice_lfo_process(struct tidesynth_voice_lfo* e, int blockSamples)
{
	if (e->samplesUntil > blockSamples) { e->samplesUntil -= blockSamples; return; }
	e->level += e->delta * blockSamples;
	if      (e->level >  1.0f) { e->delta = -e->delta; e->level =  2.0f - e->level; }
	else if (e->level < -1.0f) { e->delta = -e->delta; e->level = -2.0f - e->level; }
}

static void tidesynth_voice_kill(struct tidesynth_voice* v)
{
	v->playingPreset = -1;
}

static void tidesynth_voice_end(tidesynth* f, struct tidesynth_voice* v)
{
	// if maxVoiceNum is set, assume that voice rendering and note queuing are on separate threads
	// so to minimize the chance that voice rendering would advance the segment at the same time
	// we just do it twice here and hope that it sticks
	int repeats = (f->maxVoiceNum ? 2 : 1);
	while (repeats--)
	{
		tidesynth_voice_envelope_nextsegment(&v->ampenv, TIDESYNTH_SEGMENT_SUSTAIN, f->outSampleRate);
		tidesynth_voice_envelope_nextsegment(&v->modenv, TIDESYNTH_SEGMENT_SUSTAIN, f->outSampleRate);
		if (v->region->loop_mode == TIDESYNTH_LOOPMODE_SUSTAIN)
		{
			// Continue playing, but stop looping.
			v->loopEnd = v->loopStart;
		}
	}
}

static void tidesynth_voice_endquick(tidesynth* f, struct tidesynth_voice* v)
{
	// if maxVoiceNum is set, assume that voice rendering and note queuing are on separate threads
	// so to minimize the chance that voice rendering would advance the segment at the same time
	// we just do it twice here and hope that it sticks
	int repeats = (f->maxVoiceNum ? 2 : 1);
	while (repeats--)
	{
		v->ampenv.parameters.release = 0.0f; tidesynth_voice_envelope_nextsegment(&v->ampenv, TIDESYNTH_SEGMENT_SUSTAIN, f->outSampleRate);
		v->modenv.parameters.release = 0.0f; tidesynth_voice_envelope_nextsegment(&v->modenv, TIDESYNTH_SEGMENT_SUSTAIN, f->outSampleRate);
	}
}

// a pan of -0.5 to 0.5 as a gain for each side, cos and sin of a quarter turn: as FluidSynth and BASSMIDI have it
// (TinySoundFont's square roots put what is panned part of the way too near the middle)
static void tidesynth_voice_pan(struct tidesynth_voice* v, float pan)
{
	if      (pan <= -0.5f) { v->panFactorLeft = 1.0f; v->panFactorRight = 0.0f; }
	else if (pan >=  0.5f) { v->panFactorLeft = 0.0f; v->panFactorRight = 1.0f; }
	else
	{
		double x = TIDESYNTH_TAN((0.5 + pan) * (TIDESYNTH_PI * 0.5));
		v->panFactorLeft = 1.0f / TIDESYNTH_SQRTF((float)(1.0 + x * x));
		v->panFactorRight = (float)x * v->panFactorLeft;
	}
}

static void tidesynth_voice_calcpitchratio(struct tidesynth_voice* v, float pitchShift, float outSampleRate)
{
	// (TideSynth: the scale tuning is the key's alone; the coarse and fine tuning are added as they are, as on the Sound Blaster)
	double adjustedPitch = v->region->pitch_keycenter + (v->playingKey - v->region->pitch_keycenter) * (v->region->pitch_keytrack / 100.0) + v->region->transpose + v->region->tune / 100.0;
	if (pitchShift) adjustedPitch += pitchShift;
	v->pitchInputTimecents = adjustedPitch * 100.0;
	v->pitchOutputFactor = v->region->sample_rate / (tidesynth_timecents2Secsd(v->region->pitch_keycenter * 100.0) * outSampleRate);
}

#ifndef TIDESYNTH_NO_FIXED_RESAMPLE
static int tidesynth_fixed_resample = 1;
// TideSynth (2026-12-21): four samples for each one out, not two. Between two samples a straight line dulls the top of a
// sound (1.8 dB at a quarter of the sample's rate) and leaves an image of it above, 20 dB down; four by these weights
// lose 0.3 dB there and leave the image 35 dB down. (A least-squares fit of a pure delay to a quarter of the rate, its
// weights fifth-order polynomials of the place between the samples: better than a cubic at the same cost.) Weights of
// 14 bits for 512 places: a sample is four products of 16-bit numbers and no 64-bit one. tidesynth_interpolate4 0 (a
// test's, or a port's to save the time): the straight line
#ifndef TIDESYNTH_INTERPOLATE4
#define TIDESYNTH_INTERPOLATE4 1
#endif
static int tidesynth_interpolate4 = TIDESYNTH_INTERPOLATE4;
static short tidesynth_weights[512][4];
static int tidesynth_weights_ready;
static void tidesynth_weights_init(void)
{
	static const double far4[6] = { -0.000002927, -0.226149498, -0.028974128, 0.259678758, 0.025903245, -0.030459361 }, near4[6] = { 0.000002259, 1.019326608, 0.626818898, -0.582828321, -0.139020831, 0.075705964 };
	int i, k;
	for (i = 0; i < 512; i++)
	{
		double x = (i + 0.5) / 512.0, y = 1.0 - x, w[4] = { 0, 0, 0, 0 }, sum;
		int whole = 16384;
		for (k = 5; k >= 0; k--) { w[0] = w[0] * y + far4[k]; w[1] = w[1] * y + near4[k]; w[2] = w[2] * x + near4[k]; w[3] = w[3] * x + far4[k]; }
		sum = w[0] + w[1] + w[2] + w[3];
		for (k = 0; k < 4; k++) { double q = w[k] / sum * 16384.0; tidesynth_weights[i][k] = (short)(q < 0 ? q - 0.5 : q + 0.5); whole -= tidesynth_weights[i][k]; }
		tidesynth_weights[i][x < 0.5 ? 1 : 2] = (short)(tidesynth_weights[i][x < 0.5 ? 1 : 2] + whole); // (a steady level stays exactly itself)
	}
	tidesynth_weights_ready = 1;
}
#endif
// TideSynth (2026-12-22): on the GameCube and the Wii (GEKKO), the four-sample interpolation and the mix by the CPU's
// paired singles: two 16-bit samples or weights are read from memory straight into a pair of floats, where each sample
// was four integer multiplications and a trip through memory to become a float. The same sound to a hundredth of a
// 16-bit step. Interleaved stereo only. Quantisation registers 6 and 7 are taken for it (libogc's threads keep the
// registers' second halves). TIDESYNTH_NO_PAIRED: without
#if defined(GEKKO) && !defined(TIDESYNTH_NO_PAIRED) && !defined(TIDESYNTH_NO_FIXED_RESAMPLE)
#define TIDESYNTH_PAIRED 1
static int tidesynth_paired = 1; // (0, a test's: the plain loops)
static inline void tidesynth_paired_setup(void) // 6: 16-bit over 16384, the weights; 7: 16-bit as it is
{
	__asm__ volatile("mtspr 918,%0\n\tmtspr 919,%1\n\tisync" : : "r"(0x0E070E07), "r"(0x00070007));
}
// n samples from input at pos (32.32 fixed point) on, by step
static inline void tidesynth_paired_four(float* out, const short* input, unsigned long long pos, unsigned long long step, int n)
{
	typedef struct { short s[4]; } four;
	const short *p0, *p1, *w0, *w1;
	float a, b, c, d, e, f, g, h;
	for (; n >= 2; n -= 2, out += 2)
	{
		p0 = input + (unsigned int)(pos >> 32); w0 = tidesynth_weights[(unsigned int)pos >> 23]; pos += step;
		p1 = input + (unsigned int)(pos >> 32); w1 = tidesynth_weights[(unsigned int)pos >> 23]; pos += step;
		__asm__("psq_l %0,-2(%8),0,7\n\tpsq_l %1,0(%9),0,6\n\tpsq_l %4,-2(%10),0,7\n\tpsq_l %5,0(%11),0,6\n\t"
			"ps_mul %0,%0,%1\n\tpsq_l %2,2(%8),0,7\n\tps_mul %4,%4,%5\n\tpsq_l %3,4(%9),0,6\n\tpsq_l %6,2(%10),0,7\n\tpsq_l %7,4(%11),0,6\n\t"
			"ps_madd %0,%2,%3,%0\n\tps_madd %4,%6,%7,%4\n\tps_sum0 %0,%0,%0,%0\n\tps_sum0 %4,%4,%4,%4"
			: "=&f"(a), "=&f"(b), "=&f"(c), "=&f"(d), "=&f"(e), "=&f"(f), "=&f"(g), "=&f"(h)
			: "b"(p0), "b"(w0), "b"(p1), "b"(w1), "m"(*(const four*)(p0 - 1)), "m"(*(const four*)w0), "m"(*(const four*)(p1 - 1)), "m"(*(const four*)w1));
		out[0] = a; out[1] = e;
	}
	if (n > 0)
	{
		p0 = input + (unsigned int)(pos >> 32); w0 = tidesynth_weights[(unsigned int)pos >> 23];
		__asm__("psq_l %0,-2(%4),0,7\n\tpsq_l %1,0(%5),0,6\n\tpsq_l %2,2(%4),0,7\n\tpsq_l %3,4(%5),0,6\n\tps_mul %0,%0,%1\n\tps_madd %0,%2,%3,%0\n\tps_sum0 %0,%0,%0,%0"
			: "=&f"(a), "=&f"(b), "=&f"(c), "=&f"(d) : "b"(p0), "b"(w0), "m"(*(const four*)(p0 - 1)), "m"(*(const four*)w0));
		out[0] = a;
	}
}
// n samples into the stereo mix by gains (left, right) and, with a send, into it by gainSend, in one pass
static inline void tidesynth_paired_mix(float* out, float* send, const float* vals, int n, const float* gains, float gainSend)
{
	float g, o0, o1, v0, v1, s0, s1; int pairs = n >> 1;
	if (pairs && send)
	{
		float *o = out - 2, *s = send - 1; const float* v = vals - 1;
		__asm__ volatile("mtctr %10\n\tpsq_l %0,0(%11),0,0\n"
			"1:\tlfs %3,4(%8)\n\tpsq_l %1,8(%7),0,0\n\tlfsu %4,8(%8)\n\tpsq_l %2,16(%7),0,0\n\tps_madds0 %1,%0,%3,%1\n\tlfs %5,4(%9)\n\tps_madds0 %2,%0,%4,%2\n\tlfs %6,8(%9)\n\t"
			"fmadds %5,%3,%12,%5\n\tfmadds %6,%4,%12,%6\n\tpsq_st %1,8(%7),0,0\n\tpsq_stu %2,16(%7),0,0\n\tstfs %5,4(%9)\n\tstfsu %6,8(%9)\n\tbdnz 1b"
			: "=&f"(g), "=&f"(o0), "=&f"(o1), "=&f"(v0), "=&f"(v1), "=&f"(s0), "=&f"(s1), "+&b"(o), "+&b"(v), "+&b"(s) : "r"(pairs), "b"(gains), "f"(gainSend) : "ctr", "memory");
	}
	else if (pairs)
	{
		float* o = out - 2; const float* v = vals - 1;
		__asm__ volatile("mtctr %7\n\tpsq_l %0,0(%8),0,0\n"
			"1:\tlfs %3,4(%6)\n\tpsq_l %1,8(%5),0,0\n\tlfsu %4,8(%6)\n\tpsq_l %2,16(%5),0,0\n\tps_madds0 %1,%0,%3,%1\n\tps_madds0 %2,%0,%4,%2\n\tpsq_st %1,8(%5),0,0\n\tpsq_stu %2,16(%5),0,0\n\tbdnz 1b"
			: "=&f"(g), "=&f"(o0), "=&f"(o1), "=&f"(v0), "=&f"(v1), "+&b"(o), "+&b"(v) : "r"(pairs), "b"(gains) : "ctr", "memory");
	}
	if (n & 1) { out[2 * n - 2] += vals[n - 1] * gains[0]; out[2 * n - 1] += vals[n - 1] * gains[1]; if (send) send[n - 1] += vals[n - 1] * gainSend; }
}
#endif

// rightOffset: unweaved, where the right channel starts from outputBuffer. outSend: the reverb's send, or none
static void tidesynth_voice_render(tidesynth* f, struct tidesynth_voice* v, float* outputBuffer, int numSamples, int rightOffset, float* outSend)
{
	struct tidesynth_region* region = v->region;
	const short* input = f->fontSamples;
	float* outL = outputBuffer;
	float* outR = (f->outputmode == TIDESYNTH_STEREO_UNWEAVED ? outL + rightOffset : TIDESYNTH_NULL);

	// Cache some values, to give them at least some chance of ending up in registers.
	TIDESYNTH_BOOL updateModEnv = (region->modEnvToPitch || region->modEnvToFilterFc);
	TIDESYNTH_BOOL updateModLFO = (v->modlfo.delta && (region->modLfoToPitch || region->modLfoToFilterFc || region->modLfoToVolume));
	TIDESYNTH_BOOL updateVibLFO = (v->viblfo.delta && (region->vibLfoToPitch));
	TIDESYNTH_BOOL isLooping    = (v->loopStart < v->loopEnd);
	unsigned int tmpLoopStart = v->loopStart, tmpLoopEnd = v->loopEnd;
	double tmpSampleEndDbl = (double)region->end, tmpLoopEndDbl = (double)tmpLoopEnd + 1.0;
	double tmpSourceSamplePosition = v->sourceSamplePosition;
	struct tidesynth_voice_lowpass tmpLowpass = v->lowpass;

	TIDESYNTH_BOOL dynamicLowpass = (region->modLfoToFilterFc || region->modEnvToFilterFc);
	float tmpSampleRate = f->outSampleRate, tmpInitialFilterFc, tmpModLfoToFilterFc, tmpModEnvToFilterFc;

	TIDESYNTH_BOOL dynamicPitchRatio = (region->modLfoToPitch || region->modEnvToPitch || region->vibLfoToPitch);
	double pitchRatio;
	float tmpModLfoToPitch, tmpVibLfoToPitch, tmpModEnvToPitch;

	TIDESYNTH_BOOL dynamicGain = (region->modLfoToVolume != 0);
	float noteGain = 0, tmpModLfoToVolume;

	if (dynamicLowpass) tmpInitialFilterFc = (float)region->initialFilterFc, tmpModLfoToFilterFc = (float)region->modLfoToFilterFc, tmpModEnvToFilterFc = (float)region->modEnvToFilterFc;
	else tmpInitialFilterFc = 0, tmpModLfoToFilterFc = 0, tmpModEnvToFilterFc = 0;

	if (dynamicPitchRatio) pitchRatio = 0, tmpModLfoToPitch = (float)region->modLfoToPitch, tmpVibLfoToPitch = (float)region->vibLfoToPitch, tmpModEnvToPitch = (float)region->modEnvToPitch;
	else
	{
#ifndef TIDESYNTH_NO_FAST_MATH
		// (TideSynth, the second round: kept in the voice itself. The table above, 64 places for every voice's, lost a
		// voice's value to another's with the same place and worked both out again at every call. The same pow of
		// the same argument: the same bits.)
		if (tidesynth_fast_math)
		{
			if (!(v->keptSet & 1) || v->keptPitchFor != v->pitchInputTimecents) { v->keptPitch = tidesynth_timecents2Secsd(v->pitchInputTimecents); v->keptPitchFor = v->pitchInputTimecents; v->keptSet |= 1; }
			pitchRatio = v->keptPitch * v->pitchOutputFactor;
		}
		else
#endif
		pitchRatio = tidesynth_timecents2Secsd_kept(v->pitchInputTimecents) * v->pitchOutputFactor;
		tmpModLfoToPitch = 0, tmpVibLfoToPitch = 0, tmpModEnvToPitch = 0;
	}

	if (dynamicGain) tmpModLfoToVolume = (float)region->modLfoToVolume * 0.1f;
	else
	{
#ifndef TIDESYNTH_NO_FAST_MATH
		if (tidesynth_fast_math)
		{
			if (!(v->keptSet & 2) || v->keptGainFor != v->noteGainDB) { v->keptGain = tidesynth_decibelsToGain(v->noteGainDB); v->keptGainFor = v->noteGainDB; v->keptSet |= 2; }
			noteGain = v->keptGain;
		}
		else
#endif
		noteGain = tidesynth_decibelsToGain_kept(v->noteGainDB);
		tmpModLfoToVolume = 0;
	}

#ifndef TIDESYNTH_NO_FIXED_RESAMPLE
	// (the fixed-point resampler's position and step, kept from block to block of this call)
	int fixOn = 0; unsigned int fixPos = 0, fixFrac = 0, fixStepI = 0, fixStepF = 0; double fixStepFor = -1.0;
#endif

	while (numSamples)
	{
		float gainMono, gainLeft, gainRight, gainSend, modEnv = (updateModEnv ? tidesynth_voice_modenv_level(&v->modenv) : 0.0f);
		int blockSamples = (numSamples > TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK ? TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK : numSamples);
		numSamples -= blockSamples;

		if (dynamicLowpass)
		{
			float fres = tmpInitialFilterFc + v->modlfo.level * tmpModLfoToFilterFc + modEnv * tmpModEnvToFilterFc;
#ifndef TIDESYNTH_NO_POW_CACHE
			// (TideSynth: the same cutoff as the block before, a held or sustained envelope's: the filter is already
			// set for it, to the bit; a powf, a tan and a division a block otherwise)
			if (!(tmpLowpass.fresSet && tmpLowpass.fres == fres))
#endif
			{
#ifndef TIDESYNTH_NO_FAST_MATH
			if (tidesynth_fast_math)
			{
				// (tidesynth_cents2Hertz and tidesynth_voice_lowpass_setup, with tidesynth_exp2 and tidesynth_tan_fast for their powf and tan)
				float lowpassFc = (fres <= 13500 ? (float)((double)8.176f * tidesynth_exp2((double)fres * (1.0 / 1200.0))) / tmpSampleRate : 1.0f);
				tmpLowpass.active = (lowpassFc < 0.499f);
				if (tmpLowpass.active)
				{
					double K = tidesynth_tan_fast(TIDESYNTH_PI * lowpassFc), KK = K * K;
					double norm = 1 / (1 + K * tmpLowpass.QInv + KK);
					tmpLowpass.a0 = KK * norm;
					tmpLowpass.a1 = 2 * tmpLowpass.a0;
					tmpLowpass.b1 = 2 * (KK - 1) * norm;
					tmpLowpass.b2 = (1 - K * tmpLowpass.QInv + KK) * norm;
				}
			}
			else
#endif
			{
			float lowpassFc = (fres <= 13500 ? tidesynth_cents2Hertz(fres) / tmpSampleRate : 1.0f);
			tmpLowpass.active = (lowpassFc < 0.499f);
			if (tmpLowpass.active) tidesynth_voice_lowpass_setup(&tmpLowpass, lowpassFc);
			}
			tmpLowpass.fres = fres; tmpLowpass.fresSet = 1;
			}
		}

#ifndef TIDESYNTH_NO_FAST_MATH
		if (tidesynth_fast_math)
		{
			if (dynamicPitchRatio)
				pitchRatio = tidesynth_exp2((v->pitchInputTimecents + (v->modlfo.level * tmpModLfoToPitch + v->viblfo.level * tmpVibLfoToPitch + modEnv * tmpModEnvToPitch)) * (1.0 / 1200.0)) * v->pitchOutputFactor;
			if (dynamicGain)
			{
				float db = v->noteGainDB + (v->modlfo.level * tmpModLfoToVolume);
				noteGain = (db > -100.f ? (float)tidesynth_exp2((double)(db * 0.05f) * 3.32192809488736234787) : 0);   // (10^x = 2^(x log2 10))
			}
		}
		else
		{
#endif
		if (dynamicPitchRatio)
			pitchRatio = tidesynth_timecents2Secsd(v->pitchInputTimecents + (v->modlfo.level * tmpModLfoToPitch + v->viblfo.level * tmpVibLfoToPitch + modEnv * tmpModEnvToPitch)) * v->pitchOutputFactor;

		if (dynamicGain)
			noteGain = tidesynth_decibelsToGain(v->noteGainDB + (v->modlfo.level * tmpModLfoToVolume));
#ifndef TIDESYNTH_NO_FAST_MATH
		}
#endif

		gainMono = noteGain * v->ampenv.level * (1.0f / 32767.0f); // the samples are int16

		// Update EG.
		tidesynth_voice_envelope_process(&v->ampenv, blockSamples, tmpSampleRate);
		if (updateModEnv) tidesynth_voice_envelope_process(&v->modenv, blockSamples, tmpSampleRate);

		// Update LFOs.
		if (updateModLFO) tidesynth_voice_lfo_process(&v->modlfo, blockSamples);
		if (updateVibLFO) tidesynth_voice_lfo_process(&v->viblfo, blockSamples);

		gainLeft = gainMono * v->panFactorLeft, gainRight = gainMono * v->panFactorRight, gainSend = gainMono * v->send;
#ifndef TIDESYNTH_NO_FIXED_RESAMPLE
		if (tidesynth_fixed_resample)
		// TideSynth (2026-12-03): the block's samples read and interpolated in integers, then turned to
		// floats and mixed in a second loop. The loop below it (TinySoundFont's own) converts a double to
		// an integer, that back to a float and two 16-bit samples to floats for every sample of every
		// voice: on the Wii's CPU each is a trip through memory, and the music was 2 to 3 ms of every
		// 16.7 ms frame. The position is 32.32 fixed point for the call (the double again after each block,
		// for the tests below and the next call), the interpolation exact to 2^-13 of a 16-bit step (finer
		// than the float's own rounding): the output is the same to within a unit of the last place.
		// (tidesynth_fixed_resample 0, a test's: TinySoundFont's own loop, to time one against the other)
		if (pitchRatio >= 0.0 && pitchRatio < 32768.0 && tmpSourceSamplePosition >= 0.0 && tmpSourceSamplePosition < 1073741824.0)
		{
			int q13[TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK], m = 0;
#ifdef TIDESYNTH_PAIRED
			float vals[TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK]; int paired = 0; // (those of the block already floats)
#endif
			unsigned int ipos, frac;
			if (fixOn) ipos = fixPos, frac = fixFrac;         // (the block before's: no trip through the double)
			else
			{
				ipos = (unsigned int)(int)tmpSourceSamplePosition;
				frac = (unsigned int)(long long)((tmpSourceSamplePosition - (double)(int)ipos) * 4294967296.0);
			}
			if (pitchRatio != fixStepFor)                     // (the same step as the block before's, unless the pitch is modulated)
			{
				unsigned long long step = (unsigned long long)(pitchRatio * 4294967296.0 + 0.5);
				fixStepI = (unsigned int)(step >> 32); fixStepF = (unsigned int)step; fixStepFor = pitchRatio;
			}
			const unsigned int stepI = fixStepI, stepF = fixStepF;
			unsigned int endI = region->end, loopLen = tmpLoopEnd - tmpLoopStart + 1;
			if (tidesynth_interpolate4)
			{
				// (inside, all four are there to read; at the sample's ends and a loop's, one by one)
				const unsigned int first = region->offset + 1, last = (isLooping ? tmpLoopEnd : endI) - 2, inside = (last > first ? last - first : 0);
				if (ipos - first < inside && ((unsigned long long)(stepI + 1) * blockSamples) < inside - (ipos - first))
				{
					// (nearly every block: all of it inside, nothing to ask of each sample)
					unsigned long long pos = ((unsigned long long)ipos << 32) | frac;
					const unsigned long long step = ((unsigned long long)stepI << 32) | stepF;
#ifdef TIDESYNTH_PAIRED
					if (tidesynth_paired && f->outputmode == TIDESYNTH_STEREO_INTERLEAVED) { tidesynth_paired_four(vals, input, pos, step, blockSamples); pos += step * blockSamples; paired = m = blockSamples; }
#endif
					for (; m < blockSamples; m++)
					{
						const short *w = tidesynth_weights[(unsigned int)pos >> 23], *p = input + (unsigned int)(pos >> 32);
						q13[m] = (w[0] * p[-1] + w[1] * p[0] + w[2] * p[1] + w[3] * p[2]) >> 1;
						pos += step;
					}
					ipos = (unsigned int)(pos >> 32); frac = (unsigned int)pos;
				}
				for (; m < blockSamples && ipos < endI; m++)
				{
					const short* w = tidesynth_weights[frac >> 23];
					if (ipos - first < inside)
					{
						const short* p = input + ipos;
						q13[m] = (w[0] * p[-1] + w[1] * p[0] + w[2] * p[1] + w[3] * p[2]) >> 1;
					}
					else
					{
						unsigned int i1 = ipos + 1, i2 = ipos + 2;
						if (isLooping) { if (i1 > tmpLoopEnd) i1 = tmpLoopStart; i2 = i1 + 1; if (i2 > tmpLoopEnd) i2 = tmpLoopStart; }
						else if (i1 >= endI) i1 = i2 = endI - 1;
						else if (i2 >= endI) i2 = endI - 1;
						q13[m] = (w[0] * input[ipos > region->offset ? ipos - 1 : ipos] + w[1] * input[ipos] + w[2] * input[i1] + w[3] * input[i2]) >> 1;
					}
					frac += stepF; ipos += stepI + (frac < stepF);
					if (isLooping && ipos > tmpLoopEnd) ipos -= loopLen;
				}
			}
			else if (isLooping)
			{
				for (; m < blockSamples && ipos < endI; m++)
				{
					int s0 = input[ipos], s1 = input[ipos >= tmpLoopEnd ? tmpLoopStart : ipos + 1];
					q13[m] = s0 * 8192 + (int)(((long long)((s1 - s0) * 16384) * (int)(frac >> 1)) >> 32);
					frac += stepF; ipos += stepI + (frac < stepF);
					if (ipos > tmpLoopEnd) ipos -= loopLen;
				}
			}
			else
			{
				for (; m < blockSamples && ipos < endI; m++)
				{
					int s0 = input[ipos], s1 = input[ipos + 1];
					q13[m] = s0 * 8192 + (int)(((long long)((s1 - s0) * 16384) * (int)(frac >> 1)) >> 32);
					frac += stepF; ipos += stepI + (frac < stepF);
				}
			}
			tmpSourceSamplePosition = (double)(int)ipos + (double)frac * (1.0 / 4294967296.0);
			fixOn = 1; fixPos = ipos; fixFrac = frac;
#ifdef TIDESYNTH_PAIRED
			if (tidesynth_paired && f->outputmode == TIDESYNTH_STEREO_INTERLEAVED)
			{
				const float gains[2] = { gainLeft, gainRight };
				for (int i = paired; i < m; i++) vals[i] = (float)q13[i] * (1.0f / 8192.0f);
				if (tmpLowpass.active)
				{
					const double a0 = tmpLowpass.a0, a1 = tmpLowpass.a1, b1 = tmpLowpass.b1, b2 = tmpLowpass.b2;
					double z1 = tmpLowpass.z1, z2 = tmpLowpass.z2;
					for (int i = 0; i < m; i++) { double in = vals[i], out = in * a0 + z1; z1 = in * a1 + z2 - b1 * out; z2 = in * a0 - b2 * out; vals[i] = (float)out; }
					tmpLowpass.z1 = z1; tmpLowpass.z2 = z2;
				}
				tidesynth_paired_mix(outL, outSend, vals, m, gains, gainSend);
				outL += 2 * m; if (outSend) outSend += m;
				goto BLOCK_RENDERED;
			}
#endif
			if (outSend || f->outputmode != TIDESYNTH_STEREO_INTERLEAVED)
			{
				float vals[TIDESYNTH_RENDER_EFFECTSAMPLEBLOCK];
				if (tmpLowpass.active) for (int i = 0; i < m; i++) vals[i] = tidesynth_voice_lowpass_process(&tmpLowpass, (double)q13[i] * (1.0 / 8192.0));
				else for (int i = 0; i < m; i++) vals[i] = (float)q13[i] * (1.0f / 8192.0f);
				if (f->outputmode == TIDESYNTH_STEREO_INTERLEAVED) for (int i = 0; i < m; i++) { outL[0] += vals[i] * gainLeft; outL[1] += vals[i] * gainRight; outL += 2; }
				else if (f->outputmode == TIDESYNTH_STEREO_UNWEAVED) for (int i = 0; i < m; i++) { *outL++ += vals[i] * gainLeft; *outR++ += vals[i] * gainRight; }
				else for (int i = 0; i < m; i++) *outL++ += vals[i] * gainMono;
				if (outSend) for (int i = 0; i < m; i++) *outSend++ += vals[i] * gainSend; // (the voice's share into the reverb's send)
			}
			else if (tmpLowpass.active)
			{
				for (int i = 0; i < m; i++)
				{
					float val = tidesynth_voice_lowpass_process(&tmpLowpass, (double)q13[i] * (1.0 / 8192.0));   // (the filter's state as ever)
					outL[0] += val * gainLeft; outL[1] += val * gainRight; outL += 2;
				}
			}
			else
			{
				gainLeft *= (1.0f / 8192.0f); gainRight *= (1.0f / 8192.0f);
				for (int i = 0; i < m; i++)
				{
					float val = (float)q13[i];
					outL[0] += val * gainLeft; outL[1] += val * gainRight; outL += 2;
				}
			}
			goto BLOCK_RENDERED;
		}
		fixOn = 0;      // (this block by TinySoundFont's own loop: the double is the position again)
#endif
		switch (f->outputmode)
		{
			case TIDESYNTH_STEREO_INTERLEAVED:
				while (blockSamples-- && tmpSourceSamplePosition < tmpSampleEndDbl)
				{
					unsigned int pos = (unsigned int)tmpSourceSamplePosition, nextPos = (pos >= tmpLoopEnd && isLooping ? tmpLoopStart : pos + 1);

					// Simple linear interpolation.
					float alpha = (float)(tmpSourceSamplePosition - pos), val = (input[pos] * (1.0f - alpha) + input[nextPos] * alpha);

					// Low-pass filter.
					if (tmpLowpass.active) val = tidesynth_voice_lowpass_process(&tmpLowpass, val);

					*outL++ += val * gainLeft;
					*outL++ += val * gainRight;
					if (outSend) *outSend++ += val * gainSend;

					// Next sample.
					tmpSourceSamplePosition += pitchRatio;
					if (tmpSourceSamplePosition >= tmpLoopEndDbl && isLooping) tmpSourceSamplePosition -= (tmpLoopEnd - tmpLoopStart + 1.0);
				}
				break;

			case TIDESYNTH_STEREO_UNWEAVED:
				while (blockSamples-- && tmpSourceSamplePosition < tmpSampleEndDbl)
				{
					unsigned int pos = (unsigned int)tmpSourceSamplePosition, nextPos = (pos >= tmpLoopEnd && isLooping ? tmpLoopStart : pos + 1);

					// Simple linear interpolation.
					float alpha = (float)(tmpSourceSamplePosition - pos), val = (input[pos] * (1.0f - alpha) + input[nextPos] * alpha);

					// Low-pass filter.
					if (tmpLowpass.active) val = tidesynth_voice_lowpass_process(&tmpLowpass, val);

					*outL++ += val * gainLeft;
					*outR++ += val * gainRight;
					if (outSend) *outSend++ += val * gainSend;

					// Next sample.
					tmpSourceSamplePosition += pitchRatio;
					if (tmpSourceSamplePosition >= tmpLoopEndDbl && isLooping) tmpSourceSamplePosition -= (tmpLoopEnd - tmpLoopStart + 1.0);
				}
				break;

			case TIDESYNTH_MONO:
				while (blockSamples-- && tmpSourceSamplePosition < tmpSampleEndDbl)
				{
					unsigned int pos = (unsigned int)tmpSourceSamplePosition, nextPos = (pos >= tmpLoopEnd && isLooping ? tmpLoopStart : pos + 1);

					// Simple linear interpolation.
					float alpha = (float)(tmpSourceSamplePosition - pos), val = (input[pos] * (1.0f - alpha) + input[nextPos] * alpha);

					// Low-pass filter.
					if (tmpLowpass.active) val = tidesynth_voice_lowpass_process(&tmpLowpass, val);

					*outL++ += val * gainMono;
					if (outSend) *outSend++ += val * gainSend;

					// Next sample.
					tmpSourceSamplePosition += pitchRatio;
					if (tmpSourceSamplePosition >= tmpLoopEndDbl && isLooping) tmpSourceSamplePosition -= (tmpLoopEnd - tmpLoopStart + 1.0);
				}
				break;
		}

#ifndef TIDESYNTH_NO_FIXED_RESAMPLE
		BLOCK_RENDERED:
#endif
		// (TideSynth: a note decayed or dying away under 88 dB below its peak is over: it held a voice, silent, for as long
		// as its key was down)
		if (tmpSourceSamplePosition >= tmpSampleEndDbl || v->ampenv.segment == TIDESYNTH_SEGMENT_DONE || (v->ampenv.segment >= TIDESYNTH_SEGMENT_DECAY && v->ampenv.level < TIDESYNTH_INAUDIBLE))
		{
			tidesynth_voice_kill(v);
			return;
		}
	}

	v->sourceSamplePosition = tmpSourceSamplePosition;
	if (tmpLowpass.active || dynamicLowpass) v->lowpass = tmpLowpass;
}

// ---- TideSynth (2026-12-22): the reverb ----
// Eight delay lines, each feeding all of them again through a Householder matrix (every line less a quarter of their
// sum: no multiplication by it, and nothing lost), a gain for the tail's length and a one-pole low-pass for its treble
// in each: a feedback delay network, after Jot and Chaigne (1991). Where each line is read from drifts slowly, or some
// pitches would fall between the room's resonances and get next to none. Three all-pass filters before it thicken the first
// echoes. It is mono in, stereo out: the lines are added with one set of signs for the left and another for the right.
// Two thirds of a Freeverb's work, and 73 KB at 44.1 kHz. Its length, treble, width and level at each setting
// were matched to what FluidSynth 2.6's gives, by measurement; none of its code is here.
#define TIDESYNTH_REVERB_LINES 8
#define TIDESYNTH_REVERB_DIFFUSERS 3
#define TIDESYNTH_REVERB_BLOCK 64
#define TIDESYNTH_REVERB_CHUNK 256
struct tidesynth_reverb_line { float* buf; int size, at; float gain, low, phase, drift; };
struct tidesynth_reverb
{
	struct tidesynth_reverb_line lines[TIDESYNTH_REVERB_LINES], diffusers[TIDESYNTH_REVERB_DIFFUSERS];
	float rate, damp, direct, cross; // (direct, cross: a side's own sum and the other's, for the width)
	float swing, depth;              // the lines' drift: its speed a sample, and half its reach in samples
	int tail, left;                  // samples it rings for once nothing goes in, and those left of them
	float send[TIDESYNTH_REVERB_CHUNK];
};

static void tidesynth_reverb_setup(tidesynth* f)
{
	struct tidesynth_reverb* r = f->reverb;
	double room = f->reverbRoom, seconds, damp, gain, narrow;
	int i;
	if (!r) return;
	seconds = TIDESYNTH_POW(2.718281828, 0.134 + room * (0.594 + room * 2.08));
	for (i = 0; i < TIDESYNTH_REVERB_LINES; i++) r->lines[i].gain = (float)TIDESYNTH_POW(10.0, -3.0 * r->lines[i].size / (seconds * r->rate));
	damp = (f->reverbDamp > 0 ? 0.545 * TIDESYNTH_POW(f->reverbDamp, 1.73) : 0.0);
	r->damp = (float)(damp > 0 ? TIDESYNTH_POW(damp, 44100.0 / r->rate) : 0.0);
	gain = f->reverbLevel * TIDESYNTH_POW(10.0, -0.476 - 0.18 * room); // (a longer tail a little quieter)
	narrow = 0.5 * (f->reverbWidth < 1.0f ? TIDESYNTH_POW(1.0 - f->reverbWidth, 0.6) : 0.0);
	r->direct = (float)(gain * (1.0 - narrow));
	r->cross  = (float)(gain * narrow);
	r->tail = (int)((seconds * 1.6 + 0.2) * r->rate); // (96 dB down)
}

// the delay lines for the output's rate; 0 if there is no memory for them
static int tidesynth_reverb_prepare(tidesynth* f)
{
	static const short lengths[TIDESYNTH_REVERB_LINES + TIDESYNTH_REVERB_DIFFUSERS] = { 1129, 1373, 1621, 1933, 2243, 2647, 3079, 3581, 556, 341, 142 }; // (at 44.1 kHz, no factor in common)
	struct tidesynth_reverb* r;
	int i, total = 0, size[TIDESYNTH_REVERB_LINES + TIDESYNTH_REVERB_DIFFUSERS];
	float* buf;
	if (f->reverb && f->reverb->rate == f->outSampleRate) return 1;
	TIDESYNTH_FREE(f->reverb);
	f->reverb = TIDESYNTH_NULL;
	for (i = 0; i < TIDESYNTH_REVERB_LINES + TIDESYNTH_REVERB_DIFFUSERS; i++)
	{
		size[i] = (int)(lengths[i] * f->outSampleRate / 44100.0f);
		if (size[i] < TIDESYNTH_REVERB_BLOCK * 2) size[i] = TIDESYNTH_REVERB_BLOCK * 2; // (a block is read whole, its drift too, before it is written)
		total += size[i];
	}
	r = (struct tidesynth_reverb*)TIDESYNTH_MALLOC(sizeof(struct tidesynth_reverb) + total * sizeof(float));
	if (!r) return 0;
	TIDESYNTH_MEMSET(r, 0, sizeof(struct tidesynth_reverb) + total * sizeof(float));
	buf = (float*)(r + 1);
	for (i = 0; i < TIDESYNTH_REVERB_LINES + TIDESYNTH_REVERB_DIFFUSERS; i++)
	{
		struct tidesynth_reverb_line* l = (i < TIDESYNTH_REVERB_LINES ? &r->lines[i] : &r->diffusers[i - TIDESYNTH_REVERB_LINES]);
		l->buf = buf; l->size = size[i]; buf += size[i];
	}
	r->rate = f->outSampleRate;
	r->swing = 1.0f * 4.0f / r->rate;
	r->depth = 10.0f * (r->rate < 88200.0f ? r->rate / 44100.0f : 2.0f);
	for (i = 0; i < TIDESYNTH_REVERB_LINES; i++) { r->lines[i].phase = i * 0.5f - 2.0f; r->lines[i].drift = r->depth * (1.0f + r->lines[i].phase * (2.0f - (r->lines[i].phase < 0 ? -r->lines[i].phase : r->lines[i].phase))); }
	f->reverb = r;
	tidesynth_reverb_setup(f);
	return 1;
}

// n samples of the send (r->send, up to a chunk) through it, added to the output
static void tidesynth_reverb_render(struct tidesynth_reverb* r, enum TideSynthOutputMode mode, float* outL, float* outR, int n)
{
	static const signed char signL[TIDESYNTH_REVERB_LINES] = { 1, 1, -1, -1, 1, 1, -1, -1 }, signR[TIDESYNTH_REVERB_LINES] = { 1, -1, -1, 1, 1, -1, -1, 1 };
	const float damp = r->damp, direct = r->direct, cross = r->cross, *in = r->send;
	while (n > 0)
	{
		float line[TIDESYNTH_REVERB_LINES][TIDESYNTH_REVERB_BLOCK], x[TIDESYNTH_REVERB_BLOCK], sum[TIDESYNTH_REVERB_BLOCK], left[TIDESYNTH_REVERB_BLOCK], right[TIDESYNTH_REVERB_BLOCK];
		int i, k, m = (n < TIDESYNTH_REVERB_BLOCK ? n : TIDESYNTH_REVERB_BLOCK);
		for (k = 0; k < m; k++) x[k] = in[k] + 1e-18f; // (far below hearing: it keeps a tail's end out of denormals, slow on many CPUs)
		for (i = 0; i < TIDESYNTH_REVERB_DIFFUSERS; i++)
		{
			struct tidesynth_reverb_line* l = &r->diffusers[i];
			float* buf = l->buf; int at = l->at, size = l->size;
			for (k = 0; k < m; k++) { float d = buf[at], y = x[k] + d * 0.5f; buf[at] = y; x[k] = d - y * 0.5f; if (++at == size) at = 0; }
			l->at = at;
		}
		for (k = 0; k < m; k++) sum[k] = left[k] = right[k] = 0;
		for (i = 0; i < TIDESYNTH_REVERB_LINES; i++)
		{
			struct tidesynth_reverb_line* l = &r->lines[i];
			const float* buf = l->buf; int at, size = l->size;
			float low = l->low, fresh = l->gain * (1.0f - damp), *o = line[i], from = l->drift, to, step, cur;
			// (where it is read from drifts, a straight line's worth over each block of a slow swing there and back)
			l->phase += r->swing * (1.0f + 0.13f * i) * m;
			if (l->phase >= 2.0f) l->phase -= 4.0f;
			to = r->depth * (1.0f + l->phase * (2.0f - (l->phase < 0 ? -l->phase : l->phase))); // (a parabola each way, near a sine)
			l->drift = to;
			step = (to - from) / m;
			at = l->at + (int)from; from -= (int)from;
			if (at >= size) at -= size;
			cur = buf[at];
			for (k = 0; k < m; k++)
			{
				float next;
				if (++at == size) at = 0;
				next = buf[at];
				low = (cur + (next - cur) * from) * fresh + low * damp;
				o[k] = low; sum[k] += low; cur = next; from += step;
			}
			l->low = low;
			if (signL[i] > 0) for (k = 0; k < m; k++) left[k]  += o[k]; else for (k = 0; k < m; k++) left[k]  -= o[k];
			if (signR[i] > 0) for (k = 0; k < m; k++) right[k] += o[k]; else for (k = 0; k < m; k++) right[k] -= o[k];
		}
		for (k = 0; k < m; k++) x[k] -= sum[k] * (2.0f / TIDESYNTH_REVERB_LINES);
		for (i = 0; i < TIDESYNTH_REVERB_LINES; i++)
		{
			struct tidesynth_reverb_line* l = &r->lines[i];
			float *buf = l->buf, *o = line[i]; int at = l->at, size = l->size;
			for (k = 0; k < m; k++) { buf[at] = x[k] + o[k]; if (++at == size) at = 0; }
			l->at = at;
		}
		if (mode == TIDESYNTH_STEREO_INTERLEAVED) for (k = 0; k < m; k++) { outL[0] += left[k] * direct + right[k] * cross; outL[1] += right[k] * direct + left[k] * cross; outL += 2; }
		else if (mode == TIDESYNTH_STEREO_UNWEAVED) for (k = 0; k < m; k++) { *outL++ += left[k] * direct + right[k] * cross; *outR++ += right[k] * direct + left[k] * cross; }
		else { const float mono = (direct + cross) * 0.70710678f; for (k = 0; k < m; k++) *outL++ += (left[k] + right[k]) * mono; }
		in += m; n -= m;
	}
}

TIDESYNTHDEF int tidesynth_set_reverb(tidesynth* f, int flag_active)
{
	f->reverbOff = !flag_active;
	if (flag_active) return tidesynth_reverb_prepare(f);
	TIDESYNTH_FREE(f->reverb);
	f->reverb = TIDESYNTH_NULL;
	return 1;
}

TIDESYNTHDEF void tidesynth_set_reverb_params(tidesynth* f, float room_size, float damping, float width, float level)
{
	f->reverbRoom  = (room_size < 0.0f ? 0.0f : room_size > 1.0f ? 1.0f : room_size);
	f->reverbDamp  = (damping   < 0.0f ? 0.0f : damping   > 1.0f ? 1.0f : damping);
	f->reverbWidth = (width     < 0.0f ? 0.0f : width     > 1.0f ? 1.0f : width);
	f->reverbLevel = (level     < 0.0f ? 0.0f : level);
	tidesynth_reverb_setup(f);
}

TIDESYNTHDEF tidesynth* tidesynth_load(struct tidesynth_stream* stream)
{
	tidesynth* res = TIDESYNTH_NULL;
	struct tidesynth_riffchunk chunkHead;
	struct tidesynth_riffchunk chunkList;
	struct tidesynth_hydra hydra;
	void* rawBuffer = TIDESYNTH_NULL;
	short* floatBuffer = TIDESYNTH_NULL;
	tidesynth_u32 smplCount = 0;

	if (!tidesynth_riffchunk_read(TIDESYNTH_NULL, &chunkHead, stream) || !TIDESYNTH_FourCCEquals(chunkHead.id, "sfbk"))
	{
		//if (e) *e = TIDESYNTH_INVALID_NOSF2HEADER;
		return res;
	}

	// Read hydra and locate sample data.
	TIDESYNTH_MEMSET(&hydra, 0, sizeof(hydra));
	while (tidesynth_riffchunk_read(&chunkHead, &chunkList, stream))
	{
		struct tidesynth_riffchunk chunk;
		if (TIDESYNTH_FourCCEquals(chunkList.id, "pdta"))
		{
			while (tidesynth_riffchunk_read(&chunkList, &chunk, stream))
			{
				#define HandleChunk(chunkName) (TIDESYNTH_FourCCEquals(chunk.id, #chunkName) && !(chunk.size % chunkName##SizeInFile)) \
					{ \
						int num = chunk.size / chunkName##SizeInFile, i; \
						hydra.chunkName##Num = num; \
						hydra.chunkName##s = (struct tidesynth_hydra_##chunkName*)TIDESYNTH_MALLOC(num * sizeof(struct tidesynth_hydra_##chunkName)); \
						if (!hydra.chunkName##s) goto out_of_memory; \
						for (i = 0; i < num; ++i) tidesynth_hydra_read_##chunkName(&hydra.chunkName##s[i], stream); \
					}
				enum
				{
					phdrSizeInFile = 38, pbagSizeInFile =  4, pmodSizeInFile = 10,
					pgenSizeInFile =  4, instSizeInFile = 22, ibagSizeInFile =  4,
					imodSizeInFile = 10, igenSizeInFile =  4, shdrSizeInFile = 46
				};
				if      HandleChunk(phdr) else if HandleChunk(pbag) else if HandleChunk(pmod)
				else if HandleChunk(pgen) else if HandleChunk(inst) else if HandleChunk(ibag)
				else if HandleChunk(imod) else if HandleChunk(igen) else if HandleChunk(shdr)
				else stream->skip(stream->data, chunk.size);
				#undef HandleChunk
			}
		}
		else if (TIDESYNTH_FourCCEquals(chunkList.id, "sdta"))
		{
			while (tidesynth_riffchunk_read(&chunkList, &chunk, stream))
			{
				if ((TIDESYNTH_FourCCEquals(chunk.id, "smpl")
						#ifdef STB_VORBIS_INCLUDE_STB_VORBIS_H
						|| TIDESYNTH_FourCCEquals(chunk.id, "smpo")
						#endif
					) && !rawBuffer && !floatBuffer && chunk.size >= sizeof(short))
				{
					if (!tidesynth_load_samples(&rawBuffer, &floatBuffer, &smplCount, &chunk, stream)) goto out_of_memory;
				}
				else stream->skip(stream->data, chunk.size);
			}
		}
		else stream->skip(stream->data, chunkList.size);
	}
	if (!hydra.phdrs || !hydra.pbags || !hydra.pmods || !hydra.pgens || !hydra.insts || !hydra.ibags || !hydra.imods || !hydra.igens || !hydra.shdrs)
	{
		//if (e) *e = TIDESYNTH_INVALID_INCOMPLETE;
	}
	else if (!rawBuffer && !floatBuffer)
	{
		//if (e) *e = TIDESYNTH_INVALID_NOSAMPLEDATA;
	}
	else
	{
		#ifdef STB_VORBIS_INCLUDE_STB_VORBIS_H
		if (!floatBuffer && !tidesynth_decode_sf3_samples(rawBuffer, &floatBuffer, &smplCount, &hydra)) goto out_of_memory;
		#endif
		res = (tidesynth*)TIDESYNTH_MALLOC(sizeof(tidesynth));
		if (res) TIDESYNTH_MEMSET(res, 0, sizeof(tidesynth));
		if (!res || !tidesynth_load_presets(res, &hydra, smplCount)) goto out_of_memory;
		res->reverbRoom = 0.5f; res->reverbDamp = 0.3f; res->reverbWidth = 0.8f; res->reverbLevel = 0.7f; // (what GeneralUser GS's author recommends)
		res->outSampleRate = 44100.0f;
		res->fontSamples = floatBuffer;
		floatBuffer = TIDESYNTH_NULL; // don't free below
	}
	if (0)
	{
		out_of_memory:
		TIDESYNTH_FREE(res);
		res = TIDESYNTH_NULL;
		//if (e) *e = TIDESYNTH_OUT_OF_MEMORY;
	}
	TIDESYNTH_FREE(hydra.phdrs); TIDESYNTH_FREE(hydra.pbags); TIDESYNTH_FREE(hydra.pmods);
	TIDESYNTH_FREE(hydra.pgens); TIDESYNTH_FREE(hydra.insts); TIDESYNTH_FREE(hydra.ibags);
	TIDESYNTH_FREE(hydra.imods); TIDESYNTH_FREE(hydra.igens); TIDESYNTH_FREE(hydra.shdrs);
	TIDESYNTH_FREE(rawBuffer);   TIDESYNTH_FREE(floatBuffer);
	return res;
}

TIDESYNTHDEF tidesynth* tidesynth_copy(tidesynth* f)
{
	tidesynth* res;
	if (!f) return TIDESYNTH_NULL;
	if (!f->refCount)
	{
		f->refCount = (int*)TIDESYNTH_MALLOC(sizeof(int));
		if (!f->refCount) return TIDESYNTH_NULL;
		*f->refCount = 1;
	}
	res = (tidesynth*)TIDESYNTH_MALLOC(sizeof(tidesynth));
	if (!res) return TIDESYNTH_NULL;
	TIDESYNTH_MEMCPY(res, f, sizeof(tidesynth));
	res->voices = TIDESYNTH_NULL;
	res->voiceNum = 0;
	res->channels = TIDESYNTH_NULL;
	res->send = TIDESYNTH_NULL;
	res->reverb = TIDESYNTH_NULL;
	(*res->refCount)++;
	return res;
}

TIDESYNTHDEF void tidesynth_close(tidesynth* f)
{
	if (!f) return;
	if (!f->refCount || !--(*f->refCount))
	{
		struct tidesynth_preset *preset = f->presets, *presetEnd = preset + f->presetNum;
		for (; preset != presetEnd; preset++) TIDESYNTH_FREE(preset->regions);
		TIDESYNTH_FREE(f->presets);
		TIDESYNTH_FREE(f->mods);
		TIDESYNTH_FREE(f->fontSamples);
		TIDESYNTH_FREE(f->refCount);
	}
	TIDESYNTH_FREE(f->reverb);
	TIDESYNTH_FREE(f->channels);
	TIDESYNTH_FREE(f->voices);
	TIDESYNTH_FREE(f);
}

TIDESYNTHDEF void tidesynth_reset(tidesynth* f)
{
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++)
		if (v->playingPreset != -1 && (v->ampenv.segment < TIDESYNTH_SEGMENT_RELEASE || v->ampenv.parameters.release))
			tidesynth_voice_endquick(f, v);
	if (f->channels) { TIDESYNTH_FREE(f->channels); f->channels = TIDESYNTH_NULL; }
}

TIDESYNTHDEF int tidesynth_get_presetindex(const tidesynth* f, int bank, int preset_number)
{
	const struct tidesynth_preset *presets;
	int i, iMax;
	for (presets = f->presets, i = 0, iMax = f->presetNum; i < iMax; i++)
		if (presets[i].preset == preset_number && presets[i].bank == bank)
			return i;
	return -1;
}

TIDESYNTHDEF int tidesynth_get_presetcount(const tidesynth* f)
{
	return f->presetNum;
}

TIDESYNTHDEF const char* tidesynth_get_presetname(const tidesynth* f, int preset)
{
	return (preset < 0 || preset >= f->presetNum ? TIDESYNTH_NULL : f->presets[preset].presetName);
}

TIDESYNTHDEF const char* tidesynth_bank_get_presetname(const tidesynth* f, int bank, int preset_number)
{
	return tidesynth_get_presetname(f, tidesynth_get_presetindex(f, bank, preset_number));
}

TIDESYNTHDEF void tidesynth_set_output(tidesynth* f, enum TideSynthOutputMode outputmode, int samplerate, float global_gain_db)
{
#ifndef TIDESYNTH_NO_FAST_MATH
	if (!tidesynth_exp2_ready) tidesynth_exp2_init();   // (TideSynth: tidesynth_exp2's tables, before the first block is rendered)
#endif
#ifndef TIDESYNTH_NO_FIXED_RESAMPLE
	if (!tidesynth_weights_ready) tidesynth_weights_init();
#endif
	f->outputmode = outputmode;
	f->outSampleRate = (float)(samplerate >= 1 ? samplerate : 44100.0f);
	f->globalGainDB = global_gain_db;
	if (!f->reverbOff) tidesynth_reverb_prepare(f); // (now, not in the first render)
}

TIDESYNTHDEF void tidesynth_set_volume(tidesynth* f, float global_volume)
{
	f->globalGainDB = (global_volume == 1.0f ? 0 : -tidesynth_gainToDecibels(1.0f / global_volume));
}

TIDESYNTHDEF int tidesynth_set_max_voices(tidesynth* f, int max_voices)
{
	int i = f->voiceNum;
	int newVoiceNum = (f->voiceNum > max_voices ? f->voiceNum : max_voices);
	struct tidesynth_voice *newVoices = (struct tidesynth_voice*)TIDESYNTH_REALLOC(f->voices, newVoiceNum * sizeof(struct tidesynth_voice));
	if (!newVoices) return 0;
	f->voices = newVoices;
	for (i = 0; i < f->voiceNum; i++) if (f->voices[i].regionIsOwn) f->voices[i].region = &f->voices[i].own; // (moved with their voices)
	i = f->voiceNum;
	f->voiceNum = f->maxVoiceNum = newVoiceNum;
	for (; i < max_voices; i++)
		f->voices[i].playingPreset = -1, f->voices[i].regionIsOwn = 0;
	return 1;
}

TIDESYNTHDEF int tidesynth_note_on(tidesynth* f, int preset_index, int key, float vel)
{
	short midiVelocity = (short)(vel * 127 + 0.5f); // (rounded: b / 127.0f * 127 falls short of b for some velocities)
	const struct tidesynth_channel* channel = (f->channels ? &f->channels->channels[f->channels->activeChannel] : TIDESYNTH_NULL);
	unsigned int voicePlayIndex;
	struct tidesynth_region *region, *fontRegion, *regionEnd;

	if (preset_index < 0 || preset_index >= f->presetNum) return 1;
	if (vel <= 0.0f) { tidesynth_note_off(f, preset_index, key); return 1; }

	// Play all matching regions.
	voicePlayIndex = f->voicePlayIndex++;
	for (fontRegion = f->presets[preset_index].regions, regionEnd = fontRegion + f->presets[preset_index].regionNum; fontRegion != regionEnd; fontRegion++)
	{
		struct tidesynth_voice *voice, *v, *vEnd; TIDESYNTH_BOOL doLoop; float lowpassFilterQDB, lowpassFc;
		region = fontRegion;
		if (key < region->lokey || key > region->hikey || midiVelocity < region->lovel || midiVelocity > region->hivel) continue;

		voice = TIDESYNTH_NULL, v = f->voices, vEnd = v + f->voiceNum;
		if (region->group)
		{
			for (; v != vEnd; v++)
				// (TideSynth: an exclusive class chokes within its own channel, and never the voices of the note it starts:
				// two channels with one drum kit do not cut each other's hi-hats)
				if (v->playingPreset == preset_index && v->region->group == region->group && v->playIndex != voicePlayIndex && (!f->channels || v->playingChannel == f->channels->activeChannel)) tidesynth_voice_endquick(f, v);
				else if (v->playingPreset == -1 && !voice) voice = v;
		}
		else for (; v != vEnd; v++) if (v->playingPreset == -1) { voice = v; break; }

		if (!voice)
		{
			if (f->maxVoiceNum)
			{
				// Voices have been pre-allocated and limited to a maximum, try to kill a voice off in its release envelope
				int bestKillReleaseSamplePos = -999999999;
				for (v = f->voices; v != vEnd; v++)
				{
					if (v->ampenv.segment == TIDESYNTH_SEGMENT_RELEASE)
					{
						// We're looking for the voice furthest into its release
						int releaseSamplesDone = tidesynth_voice_envelope_release_samples(&v->ampenv, f->outSampleRate) - v->ampenv.samplesUntilNextSegment;
						if (releaseSamplesDone > bestKillReleaseSamplePos)
						{
							bestKillReleaseSamplePos = releaseSamplesDone;
							voice = v;
						}
					}
				}
				// (TideSynth: none dying away: the oldest note's voice makes room, where the new note was dropped)
				if (!voice)
					for (v = f->voices; v != vEnd; v++)
						if (v->playIndex != voicePlayIndex && (!voice || v->playIndex < voice->playIndex)) voice = v;
				if (!voice)
					continue;
				tidesynth_voice_kill(voice);
			}
			else
			{
				// Allocate more voices so we don't need to kill one off.
				struct tidesynth_voice* newVoices;
				f->voiceNum += 4;
				newVoices = (struct tidesynth_voice*)TIDESYNTH_REALLOC(f->voices, f->voiceNum * sizeof(struct tidesynth_voice));
				if (!newVoices) return 0;
				f->voices = newVoices;
				voice = &f->voices[f->voiceNum - 4];
				voice[1].playingPreset = voice[2].playingPreset = voice[3].playingPreset = -1;
				for (v = newVoices; v != voice; v++) if (v->regionIsOwn) v->region = &v->own; // (moved with their voices)
				voice[0].regionIsOwn = voice[1].regionIsOwn = voice[2].regionIsOwn = voice[3].regionIsOwn = 0;
			}
		}

		voice->noteGainDB = f->globalGainDB - tidesynth_voice_modulate(f, voice, region, key, midiVelocity, channel);
		region = voice->region; // (as modulated: the font's own, or the voice's)
		voice->playingPreset = preset_index;
		voice->playingKey = key;
		voice->playIndex = voicePlayIndex;
		voice->heldSustain = 0;

		if (f->channels)
		{
			f->channels->setupVoice(f, voice);
		}
		else
		{
			tidesynth_voice_calcpitchratio(voice, 0, f->outSampleRate);
			// The SFZ spec is silent about the pan curve, but a 3dB pan law seems common. This sqrt() curve matches what Dimension LE does; Alchemy Free seems closer to sin(adjustedPan * pi/2).
			tidesynth_voice_pan(voice, region->pan);
		}

		// Offset/end.
		voice->sourceSamplePosition = region->offset;

		// Loop.
		doLoop = (region->loop_mode != TIDESYNTH_LOOPMODE_NONE && region->loop_start < region->loop_end);
		voice->loopStart = (doLoop ? region->loop_start : 0);
		voice->loopEnd = (doLoop ? region->loop_end : 0);

		// Setup envelopes.
		tidesynth_voice_envelope_setup(&voice->ampenv, &region->ampenv, key, midiVelocity, TIDESYNTH_TRUE, f->outSampleRate);
		tidesynth_voice_envelope_setup(&voice->modenv, &region->modenv, key, midiVelocity, TIDESYNTH_FALSE, f->outSampleRate);

		// Setup lowpass filter.
		lowpassFc = (region->initialFilterFc <= 13500 ? tidesynth_cents2Hertz((float)region->initialFilterFc) / f->outSampleRate : 1.0f);
		lowpassFilterQDB = region->initialFilterQ / 10.0f;
		// (TideSynth: the resonance is counted from a filter without any (Q 0.707, 3.01 dB down at the cutoff), and half of
		// it comes off the note's level, the specification's 8.1.3 for initialFilterQ: a resonant note is no louder for it)
		voice->lowpass.QInv = 1.0 / TIDESYNTH_POW(10.0, ((lowpassFilterQDB - 3.01f) / 20.0));
		voice->noteGainDB -= lowpassFilterQDB * 0.5f;
		voice->lowpass.z1 = voice->lowpass.z2 = 0;
		voice->lowpass.fresSet = 0;
		voice->keptSet = 0;
		voice->lowpass.active = (lowpassFc < 0.499f);
		if (voice->lowpass.active) tidesynth_voice_lowpass_setup(&voice->lowpass, lowpassFc);

		// Setup LFO filters.
		tidesynth_voice_lfo_setup(&voice->modlfo, region->delayModLFO, region->freqModLFO, f->outSampleRate);
		tidesynth_voice_lfo_setup(&voice->viblfo, region->delayVibLFO, region->freqVibLFO, f->outSampleRate);
	}
	return 1;
}

TIDESYNTHDEF int tidesynth_bank_note_on(tidesynth* f, int bank, int preset_number, int key, float vel)
{
	int preset_index = tidesynth_get_presetindex(f, bank, preset_number);
	if (preset_index == -1) return 0;
	return tidesynth_note_on(f, preset_index, key, vel);
}

TIDESYNTHDEF void tidesynth_note_off(tidesynth* f, int preset_index, int key)
{
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum, *vMatchFirst = TIDESYNTH_NULL, *vMatchLast = TIDESYNTH_NULL;
	for (; v != vEnd; v++)
	{
		//Find the first and last entry in the voices list with matching preset, key and look up the smallest play index
		if (v->playingPreset != preset_index || v->playingKey != key || v->ampenv.segment >= TIDESYNTH_SEGMENT_RELEASE) continue;
		else if (!vMatchFirst || v->playIndex < vMatchFirst->playIndex) vMatchFirst = vMatchLast = v;
		else if (v->playIndex == vMatchFirst->playIndex) vMatchLast = v;
	}
	if (!vMatchFirst) return;
	for (v = vMatchFirst; v <= vMatchLast; v++)
	{
		//Stop all voices with matching preset, key and the smallest play index which was enumerated above
		if (v != vMatchFirst && v != vMatchLast &&
			(v->playIndex != vMatchFirst->playIndex || v->playingPreset != preset_index || v->playingKey != key || v->ampenv.segment >= TIDESYNTH_SEGMENT_RELEASE)) continue;
		tidesynth_voice_end(f, v);
	}
}

TIDESYNTHDEF int tidesynth_bank_note_off(tidesynth* f, int bank, int preset_number, int key)
{
	int preset_index = tidesynth_get_presetindex(f, bank, preset_number);
	if (preset_index == -1) return 0;
	tidesynth_note_off(f, preset_index, key);
	return 1;
}

TIDESYNTHDEF void tidesynth_note_off_all(tidesynth* f)
{
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++) if (v->playingPreset != -1 && v->ampenv.segment < TIDESYNTH_SEGMENT_RELEASE)
		tidesynth_voice_end(f, v);
}

TIDESYNTHDEF int tidesynth_active_voice_count(tidesynth* f)
{
	int count = 0;
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++) if (v->playingPreset != -1) count++;
	return count;
}

TIDESYNTHDEF void tidesynth_render_short(tidesynth* f, short* buffer, int samples, int flag_mixing)
{
	float outputSamples[TIDESYNTH_RENDER_SHORTBUFFERBLOCK];
	int channels = (f->outputmode == TIDESYNTH_MONO ? 1 : 2), maxChannelSamples = TIDESYNTH_RENDER_SHORTBUFFERBLOCK / channels;
	while (samples > 0)
	{
		int channelSamples = (samples > maxChannelSamples ? maxChannelSamples : samples);
		short* bufferEnd = buffer + channelSamples * channels;
		float *floatSamples = outputSamples;
		tidesynth_render_float(f, floatSamples, channelSamples, TIDESYNTH_FALSE);
		samples -= channelSamples;

		if (flag_mixing)
			while (buffer != bufferEnd)
			{
				float v = *floatSamples++;
				int vi = *buffer + (v < -1.00004566f ? (int)-32768 : (v > 1.00001514f ? (int)32767 : (int)(v * 32767.5f)));
				*buffer++ = (vi < -32768 ? (short)-32768 : (vi > 32767 ? (short)32767 : (short)vi));
			}
		else
			while (buffer != bufferEnd)
			{
				float v = *floatSamples++;
				*buffer++ = (v < -1.00004566f ? (short)-32768 : (v > 1.00001514f ? (short)32767 : (short)(v * 32767.5f)));
			}
	}
}

TIDESYNTHDEF void tidesynth_set_send(tidesynth* f, float* buffer)
{
	f->send = buffer;
}

TIDESYNTHDEF void tidesynth_render_float(tidesynth* f, float* buffer, int samples, int flag_mixing)
{
	struct tidesynth_voice *v, *vEnd = f->voices + f->voiceNum;
	struct tidesynth_reverb* r = (!f->reverbOff && !f->send && tidesynth_reverb_prepare(f) ? f->reverb : TIDESYNTH_NULL);
	float* send = (r ? r->send : f->send);
	int done, n;
	if (!flag_mixing) TIDESYNTH_MEMSET(buffer, 0, (f->outputmode == TIDESYNTH_MONO ? 1 : 2) * sizeof(float) * samples);
	// (with the reverb, a chunk of every voice and then the reverb of it: a whole number of the voices' own blocks, so
	// they sound the same either way; without, all of it at once)
#ifdef TIDESYNTH_PAIRED
	tidesynth_paired_setup();
#endif
	for (done = 0; done < samples; done += n)
	{
		float* out = buffer + (f->outputmode == TIDESYNTH_STEREO_INTERLEAVED ? done * 2 : done);
		n = (r && samples - done > TIDESYNTH_REVERB_CHUNK ? TIDESYNTH_REVERB_CHUNK : samples - done);
		if (r) { TIDESYNTH_MEMSET(send, 0, n * sizeof(float)); r->left -= n; }
		for (v = f->voices; v != vEnd; v++)
			if (v->playingPreset != -1)
			{
				if (r && v->send > 0) r->left = r->tail;
				tidesynth_voice_render(f, v, out, n, samples, v->send > 0 ? send : TIDESYNTH_NULL);
			}
		if (r && r->left > 0) tidesynth_reverb_render(r, f->outputmode, out, out + samples, n);
		else if (r) r->left = 0;
	}
}

static void tidesynth_channel_setup_voice(tidesynth* f, struct tidesynth_voice* v)
{
	struct tidesynth_channel* c = &f->channels->channels[f->channels->activeChannel];
	float newpan = v->region->pan + c->panOffset;
	v->playingChannel = f->channels->activeChannel;
	v->noteGainDB += c->gainDB;
	tidesynth_voice_calcpitchratio(v, (c->pitchWheel == 8192 ? c->tuning : ((c->pitchWheel / 16383.0f * c->pitchRange * 2.0f) - c->pitchRange + c->tuning)), f->outSampleRate);
	tidesynth_voice_pan(v, newpan);
}

static struct tidesynth_channel* tidesynth_channel_init(tidesynth* f, int channel)
{
	int i;
	if (f->channels && channel < f->channels->channelNum) return &f->channels->channels[channel];
	if (!f->channels)
	{
		f->channels = (struct tidesynth_channels*)TIDESYNTH_MALLOC(sizeof(struct tidesynth_channels) + sizeof(struct tidesynth_channel) * channel);
		if (!f->channels) return TIDESYNTH_NULL;
		f->channels->setupVoice = &tidesynth_channel_setup_voice;
		f->channels->channelNum = 0;
		f->channels->activeChannel = 0;
	}
	else
	{
		struct tidesynth_channels *newChannels = (struct tidesynth_channels*)TIDESYNTH_REALLOC(f->channels, sizeof(struct tidesynth_channels) + sizeof(struct tidesynth_channel) * channel);
		if (!newChannels) return TIDESYNTH_NULL;
		f->channels = newChannels;
	}
	i = f->channels->channelNum;
	f->channels->channelNum = channel + 1;
	for (; i <= channel; i++)
	{
		struct tidesynth_channel* c = &f->channels->channels[i];
		c->presetIndex = c->bank = 0;
		c->pitchWheel = c->midiPan = 8192;
		c->midiVolume = c->midiExpression = 16383;
		c->midiRPN = 0xFFFF;
		c->midiData = c->sustain = 0;
		c->panOffset = 0.0f;
		c->gainDB = 0.0f;
		c->pitchRange = 2.0f;
		c->tuning = 0.0f;
		c->modWheel = 0;
		c->reverbDepth = TIDESYNTH_REVERB_DEPTH;
	}
	return &f->channels->channels[channel];
}

static void tidesynth_channel_applypitch(tidesynth* f, int channel, struct tidesynth_channel* c)
{
	struct tidesynth_voice *v, *vEnd;
	float pitchShift = (c->pitchWheel == 8192 ? c->tuning : ((c->pitchWheel / 16383.0f * c->pitchRange * 2.0f) - c->pitchRange + c->tuning));
	for (v = f->voices, vEnd = v + f->voiceNum; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel)
			tidesynth_voice_calcpitchratio(v, pitchShift, f->outSampleRate);
}

TIDESYNTHDEF int tidesynth_channel_set_presetindex(tidesynth* f, int channel, int preset_index)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	c->presetIndex = (unsigned short)preset_index;
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_presetnumber(tidesynth* f, int channel, int preset_number, int flag_mididrums)
{
	int preset_index;
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (flag_mididrums)
	{
		preset_index = tidesynth_get_presetindex(f, 128 | (c->bank & 0x7FFF), preset_number);
		if (preset_index == -1) preset_index = tidesynth_get_presetindex(f, 128, preset_number);
		if (preset_index == -1) preset_index = tidesynth_get_presetindex(f, 128, 0);
		if (preset_index == -1) preset_index = tidesynth_get_presetindex(f, (c->bank & 0x7FFF), preset_number);
	}
	else preset_index = tidesynth_get_presetindex(f, (c->bank & 0x7FFF), preset_number);
	if (preset_index == -1) preset_index = tidesynth_get_presetindex(f, 0, preset_number);
	if (preset_index != -1)
	{
		c->presetIndex = (unsigned short)preset_index;
		return 1;
	}
	return 0;
}

TIDESYNTHDEF int tidesynth_channel_set_bank(tidesynth* f, int channel, int bank)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	c->bank = (unsigned short)bank;
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_bank_preset(tidesynth* f, int channel, int bank, int preset_number)
{
	int preset_index;
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	preset_index = tidesynth_get_presetindex(f, bank, preset_number);
	if (preset_index == -1) return 0;
	c->presetIndex = (unsigned short)preset_index;
	c->bank = (unsigned short)bank;
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_pan(tidesynth* f, int channel, float pan)
{
	struct tidesynth_voice *v, *vEnd;
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	for (v = f->voices, vEnd = v + f->voiceNum; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel)
		{
			float newpan = v->region->pan + pan - 0.5f;
			tidesynth_voice_pan(v, newpan);
		}
	c->panOffset = pan - 0.5f;
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_volume(tidesynth* f, int channel, float volume)
{
	float gainDB = tidesynth_gainToDecibels(volume), gainDBChange;
	struct tidesynth_voice *v, *vEnd;
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (gainDB == c->gainDB) return 1;
	for (v = f->voices, vEnd = v + f->voiceNum, gainDBChange = gainDB - c->gainDB; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel)
			v->noteGainDB += gainDBChange;
	c->gainDB = gainDB;
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_pitchwheel(tidesynth* f, int channel, int pitch_wheel)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (c->pitchWheel == pitch_wheel) return 1;
	c->pitchWheel = (unsigned short)pitch_wheel;
	tidesynth_channel_applypitch(f, channel, c);
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_pitchrange(tidesynth* f, int channel, float pitch_range)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (c->pitchRange == pitch_range) return 1;
	c->pitchRange = pitch_range;
	if (c->pitchWheel != 8192) tidesynth_channel_applypitch(f, channel, c);
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_tuning(tidesynth* f, int channel, float tuning)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (c->tuning == tuning) return 1;
	c->tuning = tuning;
	tidesynth_channel_applypitch(f, channel, c);
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_set_sustain(tidesynth* f, int channel, int flag_sustain)
{
	struct tidesynth_channel *c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	if (!c->sustain == !flag_sustain) return 1;
	c->sustain = (unsigned short)(flag_sustain != 0);
	//Turning on sustain does no action now, just starts note_off behaving differently
	if (flag_sustain) return 1;
	//Turning off sustain, actually end voices that got a note_off and were set to heldSustain status
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel && v->ampenv.segment < TIDESYNTH_SEGMENT_RELEASE && v->heldSustain)
			tidesynth_voice_end(f, v);
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_note_on(tidesynth* f, int channel, int key, float vel)
{
	if (!f->channels || channel >= f->channels->channelNum) return 1;
	f->channels->activeChannel = channel;
	if (!vel)
	{
		tidesynth_channel_note_off(f, channel, key);
		return 1;
	}
	return tidesynth_note_on(f, f->channels->channels[channel].presetIndex, key, vel);
}

TIDESYNTHDEF void tidesynth_channel_note_off(tidesynth* f, int channel, int key)
{
	unsigned sustain;
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum, *vMatchFirst = TIDESYNTH_NULL, *vMatchLast = TIDESYNTH_NULL;
	for (; v != vEnd; v++)
	{
		//Find the first and last entry in the voices list with matching channel, key and look up the smallest play index
		if (v->playingPreset == -1 || v->playingChannel != channel || v->playingKey != key || v->ampenv.segment >= TIDESYNTH_SEGMENT_RELEASE || v->heldSustain) continue;
		else if (!vMatchFirst || v->playIndex < vMatchFirst->playIndex) vMatchFirst = vMatchLast = v;
		else if (v->playIndex == vMatchFirst->playIndex) vMatchLast = v;
	}
	if (!vMatchFirst) return;
	for (sustain = f->channels->channels[channel].sustain, v = vMatchFirst; v <= vMatchLast; v++)
	{
		//Stop all voices with matching channel, key and the smallest play index which was enumerated above
		if (v != vMatchFirst && v != vMatchLast &&
			(v->playIndex != vMatchFirst->playIndex || v->playingPreset == -1 || v->playingChannel != channel || v->playingKey != key || v->ampenv.segment >= TIDESYNTH_SEGMENT_RELEASE)) continue;
		//Don't turn off if sustain is active, just mark as held by sustain so we don't forget it
		if (sustain)
			v->heldSustain = 1;
		else
			tidesynth_voice_end(f, v);
	}
}

TIDESYNTHDEF void tidesynth_channel_note_off_all(tidesynth* f, int channel)
{
	//Ignore sustain channel settings, note_off_all overrides
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel && v->ampenv.segment < TIDESYNTH_SEGMENT_RELEASE)
			tidesynth_voice_end(f, v);
}

TIDESYNTHDEF void tidesynth_channel_sounds_off_all(tidesynth* f, int channel)
{
	struct tidesynth_voice *v = f->voices, *vEnd = v + f->voiceNum;
	for (; v != vEnd; v++)
		if (v->playingPreset != -1 && v->playingChannel == channel && (v->ampenv.segment < TIDESYNTH_SEGMENT_RELEASE || v->ampenv.parameters.release))
			tidesynth_voice_endquick(f, v);
}

TIDESYNTHDEF int tidesynth_channel_midi_control(tidesynth* f, int channel, int controller, int control_value)
{
	struct tidesynth_channel* c = tidesynth_channel_init(f, channel);
	if (!c) return 0;
	switch (controller)
	{
		case   7 /*VOLUME_MSB*/      : c->midiVolume     = (unsigned short)((c->midiVolume     & 0x7F  ) | (control_value << 7)); goto TCMC_SET_VOLUME;
		case  39 /*VOLUME_LSB*/      : c->midiVolume     = (unsigned short)((c->midiVolume     & 0x3F80) |  control_value);       goto TCMC_SET_VOLUME;
		case  11 /*EXPRESSION_MSB*/  : c->midiExpression = (unsigned short)((c->midiExpression & 0x7F  ) | (control_value << 7)); goto TCMC_SET_VOLUME;
		case  43 /*EXPRESSION_LSB*/  : c->midiExpression = (unsigned short)((c->midiExpression & 0x3F80) |  control_value);       goto TCMC_SET_VOLUME;
		case  10 /*PAN_MSB*/         : c->midiPan        = (unsigned short)((c->midiPan        & 0x7F  ) | (control_value << 7)); goto TCMC_SET_PAN;
		case  42 /*PAN_LSB*/         : c->midiPan        = (unsigned short)((c->midiPan        & 0x3F80) |  control_value);       goto TCMC_SET_PAN;
		case   6 /*DATA_ENTRY_MSB*/  : c->midiData       = (unsigned short)((c->midiData       & 0x7F)   | (control_value << 7)); goto TCMC_SET_DATA;
		case  38 /*DATA_ENTRY_LSB*/  : c->midiData       = (unsigned short)((c->midiData       & 0x3F80) |  control_value);       goto TCMC_SET_DATA;
		case   0 /*BANK_SELECT_MSB*/ : c->bank = (unsigned short)(0x8000 | control_value); return 1; //bank select MSB alone acts like LSB
		case  32 /*BANK_SELECT_LSB*/ : c->bank = (unsigned short)((c->bank & 0x8000 ? ((c->bank & 0x7F) << 7) : 0) | control_value); return 1;
		case 101 /*RPN_MSB*/         : c->midiRPN = (unsigned short)(((c->midiRPN == 0xFFFF ? 0 : c->midiRPN) & 0x7F  ) | (control_value << 7)); return 1;
		case 100 /*RPN_LSB*/         : c->midiRPN = (unsigned short)(((c->midiRPN == 0xFFFF ? 0 : c->midiRPN) & 0x3F80) |  control_value); return 1;
		case  98 /*NRPN_LSB*/        : c->midiRPN = 0xFFFF; return 1;
		case  99 /*NRPN_MSB*/        : c->midiRPN = 0xFFFF; return 1;
		case   1 /*MODULATION*/      : c->modWheel = (unsigned char)control_value; return 1;
		case  91 /*REVERB_DEPTH*/    : c->reverbDepth = (unsigned char)control_value; return 1;
		case  64 /*SUSTAIN*/         : tidesynth_channel_set_sustain(f, channel, (int)(control_value >= 64)); return 1;
		case 120 /*ALL_SOUND_OFF*/   : tidesynth_channel_sounds_off_all(f, channel); return 1;
		case 123 /*ALL_NOTES_OFF*/   : tidesynth_channel_note_off_all(f, channel);   return 1;
		case 121 /*ALL_CTRL_OFF*/    :
			// (TideSynth: as MIDI's RP-015 has it: the expression, the mod wheel, the pedal, the pitch wheel and the RPN
			// chosen; the volume, the pan, the bank, the bend's range and the tuning stay)
			c->midiExpression = 16383;
			c->modWheel = 0;
			c->midiRPN = 0xFFFF;
			c->midiData = 0;
			tidesynth_channel_set_sustain(f, channel, 0);
			tidesynth_channel_set_pitchwheel(f, channel, 8192);
			goto TCMC_SET_VOLUME;
	}
	return 1;
TCMC_SET_VOLUME:
	// (TideSynth: each squared, the specification's 8.4.5 and 8.4.9 and General MIDI's 40 log10; the original cubed them)
	{ float g = (c->midiVolume / 16383.0f) * (c->midiExpression / 16383.0f); tidesynth_channel_set_volume(f, channel, g * g); }
	return 1;
TCMC_SET_PAN:
	tidesynth_channel_set_pan(f, channel, c->midiPan / 16383.0f);
	return 1;
TCMC_SET_DATA:
	if      (c->midiRPN == 0) tidesynth_channel_set_pitchrange(f, channel, (c->midiData >> 7) + 0.01f * (c->midiData & 0x7F));
	else if (c->midiRPN == 1) tidesynth_channel_set_tuning(f, channel, (int)c->tuning + ((float)c->midiData - 8192.0f) / 8192.0f); //fine tune
	else if (c->midiRPN == 2 && controller == 6) tidesynth_channel_set_tuning(f, channel, ((float)control_value - 64.0f) + (c->tuning - (int)c->tuning)); //coarse tune
	return 1;
}

TIDESYNTHDEF int tidesynth_channel_get_preset_index(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->channels->channels[channel].presetIndex : 0);
}

TIDESYNTHDEF int tidesynth_channel_get_preset_bank(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? (f->channels->channels[channel].bank & 0x7FFF) : 0);
}

TIDESYNTHDEF int tidesynth_channel_get_preset_number(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->presets[f->channels->channels[channel].presetIndex].preset : 0);
}

TIDESYNTHDEF float tidesynth_channel_get_pan(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->channels->channels[channel].panOffset + 0.5f : 0.5f);
}

TIDESYNTHDEF float tidesynth_channel_get_volume(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? tidesynth_decibelsToGain(f->channels->channels[channel].gainDB) : 1.0f);
}

TIDESYNTHDEF int tidesynth_channel_get_pitchwheel(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->channels->channels[channel].pitchWheel : 8192);
}

TIDESYNTHDEF float tidesynth_channel_get_pitchrange(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->channels->channels[channel].pitchRange : 2.0f);
}

TIDESYNTHDEF float tidesynth_channel_get_tuning(tidesynth* f, int channel)
{
	return (f->channels && channel < f->channels->channelNum ? f->channels->channels[channel].tuning : 0.0f);
}

#ifdef __cplusplus
}
#endif

#endif //TIDESYNTH_IMPLEMENTATION
