#pragma once

#pragma region REFERENCES
// https://multigesture.net/articles/how-to-write-an-emulator-chip-8-interpreter/
// http://devernay.free.fr/hacks/chip8/C8TECH10.HTM
// https://tobiasvl.github.io/blog/write-a-chip-8-emulator/
// https://stackoverflow.com/questions/51004250/saving-an-array-to-file-in-c
// https://github.com/Timendus/chip8-test-suite
#pragma endregion REFERENCES

#pragma region INCLUDES
//
#include "helpers.h"
#include "masquerade_io.h"
//
#include "abstractEmulation.h"
#ifdef __RPI_PICO__
//
#include "panel/panel.h"
//
#endif // __RPI_PICO__
#pragma endregion INCLUDES

#pragma region MACROS
#define CHIP8_FPS										(60.0)
#define EMULATED_AUDIO_SAMPLING_RATE_FOR_CHIP8			(48000.0)
#define AUDIO_BUFFER_SIZE_FOR_XO_CHIP					(CEIL((EMULATED_AUDIO_SAMPLING_RATE_FOR_CHIP8 / CHIP8_FPS)))
#ifdef __RPI_PICO__
constexpr bool PICO_CHIP8_IS_STANDARD = getPicoConfigBool(787202488u);
#define CHIP8_GFX_PLANES 								(PICO_CHIP8_IS_STANDARD ? 1 : 4)
#else
#define CHIP8_GFX_PLANES 4
#endif
#pragma endregion MACROS

#pragma region CORE
class chip8_t : public abstractEmulation_t
{
#pragma region INFRASTRUCTURE_DECLARATIONS
public:

	std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> rom;
	float myFPS = CHIP8_FPS;
	FLAG isHeadless = NO;

public:

	static const uint32_t screen_height = 192;
	static const uint32_t screen_width = 256;
	static const uint32_t pixel_height = 4;
	static const uint32_t pixel_width = 4;
	static const uint32_t memory_size = 4096;
	const char* NAME = "Chip8";

#ifdef __RPI_PICO__
	static constexpr size_t PICO_MEMORY_SIZE =
		(0x200 + PICO_ROM_SIZE) <= 4096 ? 4096 :   // standard CHIP-8
		(0x200 + PICO_ROM_SIZE) <= 32768 ? 32768 :   // SCHIP territory
		65536;    // XO-CHIP
#endif

private:

	MasqConfig_t pt;

#ifndef __RPI_PICO__
	SHA1_CUSTOM sha1;
	std::string rom_sha1;
	MasqConfig_t prg;
#endif // !__RPI_PICO__

private:

	void* chip8GameEngine = nullptr;

private:

	enum class io_status
	{
		FREE = 0,
		PRESSED,
		HELD,
		RELEASED,
		TOTAL
	};

	enum class mouse
	{
		LEFT,
		RIGHT,
		MIDDLE,
		TOTAL
	};

#pragma endregion INFRASTRUCTURE_DECLARATIONS

#pragma region CHIP8_DECLARATIONS

PACK_BEGIN
private:

	typedef struct
	{
		uint16_t opcode;
		int64_t emulatedCPUCycle;
	}cpu_t;

	typedef struct
	{
		uint8_t V[SIXTEEN];
		uint16_t I;
		uint16_t pc;
		uint16_t sp;
		uint16_t stack[SIXTEEN];
		uint8_t delay_timer;
	} registers_t;
#pragma endregion CHIP8_DECLARATIONS

#pragma region EMULATION_DECLARATIONS

private:

	enum class VARIANT
	{
		CHIP8,
		CHIP8_TPD,
		CHIP8_FPD,
		CHIP8E,
		CHIP8X,
		CHIP8X_TPD,
		CHIP8X_FPD,
		CHIP10,
		CHIP48,
		MODERN_CHIP8,
		SCHIP_1P0_BETA,
		SCHIP_1P0,
		SCHIP_LEGACY,
		SCHIP_MODERN,
		XO_CHIP,
		TOTAL,
		UNKNOWN
	};

	uint8_t chip8_fontset[80] =
	{
		0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
		0x20, 0x60, 0x20, 0x20, 0x70, // 1
		0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
		0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
		0x90, 0x90, 0xF0, 0x10, 0x10, // 4
		0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
		0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
		0xF0, 0x10, 0x20, 0x40, 0x40, // 7
		0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
		0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
		0xF0, 0x90, 0xF0, 0x90, 0x90, // A
		0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
		0xF0, 0x80, 0x80, 0x80, 0xF0, // C
		0xE0, 0x90, 0x90, 0x90, 0xE0, // D
		0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
		0xF0, 0x80, 0xF0, 0x80, 0x80  // F
	};

	uint8_t chip8_vip_fontset[80] =
	{
		0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
		0x60, 0x20, 0x20, 0x20, 0x70, // 1
		0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
		0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
		0xA0, 0xA0, 0xF0, 0x20, 0x20, // 4
		0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
		0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
		0xF0, 0x10, 0x10, 0x10, 0x10, // 7
		0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
		0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
		0xF0, 0x90, 0xF0, 0x90, 0x90, // A
		0xF0, 0x50, 0x70, 0x50, 0xF0, // B
		0xF0, 0x80, 0x80, 0x80, 0xF0, // C
		0xF0, 0x50, 0x50, 0x50, 0xF0, // D
		0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
		0xF0, 0x80, 0xF0, 0x80, 0x80  // F
	};

	// Chip8X color state: one foreground color index per (row, 8 pixel wide column) zone and the selected background
	uint8_t chip8x_zone_color[32][8] = {};
	uint8_t chip8x_background = 0;

	// Chip8X palettes: 8 foreground colors and 4 background colors
	Pixel chip8x_fg_palette[8] = { Pixel(24, 24, 24), Pixel(255, 0, 0), Pixel(0, 0, 255), Pixel(255, 0, 255), Pixel(0, 255, 0), Pixel(255, 255, 0), Pixel(0, 255, 255), Pixel(255, 255, 255) };
	Pixel chip8x_bg_palette[4] = { Pixel(0, 0, 128), Pixel(0, 0, 0), Pixel(0, 128, 0), Pixel(128, 0, 0) };

	bool executeChip8x();

	uint8_t schip_fontset[100] =
	{
		0x3C, 0x7E, 0xE7, 0xC3, 0xC3, 0xC3, 0xC3, 0xE7, 0x7E, 0x3C, // big 0
		0x18, 0x38, 0x58, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, // big 1
		0x3E, 0x7F, 0xC3, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFF, 0xFF, // big 2
		0x3C, 0x7E, 0xC3, 0x03, 0x0E, 0x0E, 0x03, 0xC3, 0x7E, 0x3C, // big 3
		0x06, 0x0E, 0x1E, 0x36, 0x66, 0xC6, 0xFF, 0xFF, 0x06, 0x06, // big 4
		0xFF, 0xFF, 0xC0, 0xC0, 0xFC, 0xFE, 0x03, 0xC3, 0x7E, 0x3C, // big 5
		0x3E, 0x7C, 0xE0, 0xC0, 0xFC, 0xFE, 0xC3, 0xC3, 0x7E, 0x3C, // big 6
		0xFF, 0xFF, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x60, // big 7
		0x3C, 0x7E, 0xC3, 0xC3, 0x7E, 0x7E, 0xC3, 0xC3, 0x7E, 0x3C, // big 8
		0x3C, 0x7E, 0xC3, 0xC3, 0x7F, 0x3F, 0x03, 0x03, 0x3E, 0x7C  // big 9
	};

	struct VARIANT_CONFIG
	{
		VARIANT variant;
		uint32_t instPerFrame;
		uint8_t frameRate;
	};

	static constexpr VARIANT_CONFIG VARIANT_CONFIGS[] =
	{
		{ VARIANT::XO_CHIP,			100000, 60 },
		{ VARIANT::SCHIP_MODERN,	30,     60 },
		{ VARIANT::SCHIP_LEGACY,	30,     64 },
		{ VARIANT::SCHIP_1P0_BETA,	30,		64 },
		{ VARIANT::SCHIP_1P0,		30,     64 },
		{ VARIANT::MODERN_CHIP8,	12,     60 },
		{ VARIANT::CHIP48,			30,     64 },
		{ VARIANT::CHIP10,          15,     60 },
		{ VARIANT::CHIP8X_TPD,		15,     60 },
		{ VARIANT::CHIP8X_FPD,		15,     60 },
		{ VARIANT::CHIP8X,			15,     60 },
		{ VARIANT::CHIP8E,          15,     60 },
		{ VARIANT::CHIP8_TPD,		15,     60 },
		{ VARIANT::CHIP8_FPD,		15,     60 },
		{ VARIANT::CHIP8,			15,     60 }
	};

	static_assert(isEnumTableValid(VARIANT_CONFIGS, TO_UINT(VARIANT::TOTAL)), "VARIANT_CONFIGS needs exactly one row for every VARIANT");

	std::array<uint32_t, TO_UINT(VARIANT::TOTAL)> INST_PER_FRAME = []
		{
			std::array<uint32_t, TO_UINT(VARIANT::TOTAL)> table{};
			for (const auto& row : VARIANT_CONFIGS)
			{
				table[TO_UINT(row.variant)] = row.instPerFrame;
			}
			RETURN table;
		}();

	std::array<uint8_t, TO_UINT(VARIANT::TOTAL)> FRAME_RATE = []
		{
			std::array<uint8_t, TO_UINT(VARIANT::TOTAL)> table{};
			for (const auto& row : VARIANT_CONFIGS)
			{
				table[TO_UINT(row.variant)] = row.frameRate;
			}
			RETURN table;
		}();

	enum class CHIP8_KEYS
	{
		CHIP8_ZERO = 0,
		CHIP8_ONE,
		CHIP8_TWO,
		CHIP8_THREE,
		CHIP8_FOUR,
		CHIP8_FIVE,
		CHIP8_SIX,
		CHIP8_SEVEN,
		CHIP8_EIGHT,
		CHIP8_NINE,
		CHIP8_A,
		CHIP8_B,
		CHIP8_C,
		CHIP8_D,
		CHIP8_E,
		CHIP8_F,
		CHIP8_TOTAL
	};

	// Map CHIP8 keys to ImGui keys
	std::array<EmuKey, 16> keyMap =
	{
		EmuKey::K0, EmuKey::K1, EmuKey::K2, EmuKey::K3,
		EmuKey::K4, EmuKey::K5, EmuKey::K6, EmuKey::K7,
		EmuKey::K8, EmuKey::K9,
		EmuKey::KA, EmuKey::KB, EmuKey::KC, EmuKey::KD,
		EmuKey::KE, EmuKey::KF
	};

	//0x000 - 0x1FF - Chip 8 interpreter (contains font set in emu)
	//0x050 - 0x0A0 - Used for the built in 4x5 pixel font set(0 - F)
	//0x200 - 0xFFF - Program ROM and work RAM

	enum class C8RES
	{
		LORES,
		HIRES,
		NON_EXTENDED,
		EXTENDED
	};

private:

	typedef struct
	{
#ifndef __RPI_PICO__
		uint8_t memory[65536];
#else // !__RPI_PICO__
		uint8_t memory[PICO_MEMORY_SIZE];
#endif
		uint8_t rpl[SIXTEEN];
	} ram_t;

	typedef struct
	{
		FLAG needAudio;
		uint8_t sound_timer;
		float emulatorVolume;
		float pitch;
		BYTE audioPattern[SIXTEEN];
		double phase;
		// TODO: Need to figure out how to reduce size of audioBuffer for RPI PICO
#ifndef __RPI_PICO__
		CHIP8_AUDIO_SAMPLE_TYPE audioBuffer[AUDIO_BUFFER_SIZE_FOR_XO_CHIP];
#endif // !__RPI_PICO__
	} audio_t;

	typedef struct
	{
		FLAG vblank;
		union
		{
			FLAG gfx1D[CHIP8_GFX_PLANES][screen_width * screen_height];
			FLAG gfx2D[CHIP8_GFX_PLANES][screen_height][screen_width];
		} gfx;
#ifndef __RPI_PICO__
		union
		{
			Pixel imGuiBuffer1D[screen_width * screen_height];
			Pixel imGuiBuffer2D[screen_height][screen_width];
		} imGuiBuffer;
#else  // __RPI_PICO__
#if defined(PANEL_BACKEND_PICOLCD2)
		uint16_t* waveshareFb;
#endif
#if defined(PANEL_BACKEND_ILI9341)
		uint16_t* iliFb;
#endif
#endif
		C8RES res;
		INC32 scrollH;
		INC32 scrollV;
		MAP8 planes;
		MAP64 filters;
	} display_t;

	typedef struct
	{
		io_status inputKeys[(uint8_t)CHIP8_KEYS::CHIP8_TOTAL];
		FLAG keyRelEvtC;
		FLAG keyRelEvtA;
	} io_t;

	typedef struct
	{
		FLAG _quirk_chip8;
		FLAG _quirk_chip8_tpd;
		FLAG _quirk_chip8_fpd;
		FLAG _quirk_chip8e;
		FLAG _quirk_chip8x;
		FLAG _quirk_chip8x_tpd;
		FLAG _quirk_chip8x_fpd;
		FLAG _quirk_chip10;
		FLAG _quirk_chip48;
		FLAG _quirk_modern_chip8;
		FLAG _quirk_schip_1p0;
		FLAG _quirk_schip_1p0_beta;
		FLAG _quirk_schip_legacy;
		FLAG _quirk_schip_modern;
		FLAG _quirk_xo_chip;
		FLAG _QUIRK_VF_RESET;
		FLAG _QUIRK_MEMORY;
		FLAG _QUIRK_MEMORY1;
		FLAG _QUIRK_DISPLAY_WAIT;	// if enabled, at max we should allow only 60 sprites per second
		FLAG _QUIRK_CLIP;
		FLAG _QUIRK_SHIFT;
		FLAG _QUIRK_JUMP;
		FLAG _enable_c8_db;
		VARIANT variant;
	}quirks_t;

	typedef struct
	{
		uint32_t placeholder;
	}others_t;

	typedef struct
	{
		// core
		registers_t registers;
		cpu_t cpuInstance;
		ram_t ram;
		// semi - core
		audio_t audio;
		display_t display;
		io_t io;
		// non - core
		quirks_t quirks;
		others_t others;
	}chip8_state_t;

	union chip8_instance_t
	{
		chip8_state_t chip8_state;
		uint8_t chip8_memoryState[sizeof(chip8_state_t)];

		chip8_instance_t() : chip8_state{} {}
	};

	typedef struct
	{
		FLAG isRomLoaded;
		uint32_t romSize;
		uint8_t originalROM[4096];
	} aboutRom_t;

	typedef struct
	{
		chip8_instance_t chip8_instance;
		aboutRom_t aboutRom;
		// others if any
		int32_t emulationSpecific_TestVariable;
	}absolute_chip8_state_t;

	union absolute_chip8_instance_t
	{
		absolute_chip8_state_t absolute_chip8_state;
		uint8_t chip8_absoluteMemoryState[sizeof(absolute_chip8_state_t)];

		absolute_chip8_instance_t() : absolute_chip8_state{} {}
	};

	std::shared_ptr <absolute_chip8_instance_t> pAbsolute_chip8_instance;
	chip8_instance_t* pChip8_instance;		// for readability
	registers_t* pChip8_registers;		// for readability
	ram_t* pChip8_memory;		// for readability
	audio_t* pChip8_audio;		// for readability
	display_t* pChip8_display;		// for readability
	quirks_t* pChip8_quirks;		// for readability
	io_t* pChip8_io;		// for readability

PACK_END

private:

	IInputBackend* pInputBackend = nullptr;

private:

#ifndef __RPI_PICO__
	SDL_AudioStream* audioStream = nullptr;
	// TODO: Need to figure out how to reduce size of audioBuffer
	CHIP8_AUDIO_SAMPLE_TYPE tone[TO_UINT(EMULATED_AUDIO_SAMPLING_RATE_FOR_CHIP8)];
#endif // !__RPI_PICO__

private:

	Pixel SUPERNOVA = Pixel(255, 204, 0);
	Pixel CHELSEAGEM = Pixel(153, 102, 0);
	Pixel BLAZEORANGE = Pixel(255, 102, 0);
	Pixel CEDARWOODFINISH = Pixel(102, 34, 0);

	Pixel color0 = SUPERNOVA;
	Pixel color1 = CHELSEAGEM;
	Pixel color2 = BLAZEORANGE;
	Pixel color3 = CEDARWOODFINISH;

private:

#ifndef __RPI_PICO__
	std::deque<chip8_state_t> gamePlay;
#endif // !__RPI_PICO__

private:
#ifdef __RPI_PICO__
	PCTX pctx;
#endif // __RPI_PICO__

#pragma endregion EMULATION_DECLARATIONS

#pragma region INFRASTRUCTURE_METHOD_DECLARATION
public:

	chip8_t(std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> rom, MasqConfig_t& config, FLAG headless = NO);
	void setupTheCoreOfEmulation(void* masqueradeInstance = nullptr, void* audio = nullptr, void* input = nullptr, void* network = nullptr, void* camera = nullptr) override;
	void sendBiosToEmulator(bios_t* bios = nullptr) override {
		MASQ_UNUSED(bios);
	};

	FLAG resetAudio(void* audio = nullptr) override {
		MASQ_UNUSED(audio);
		RETURN SUCCESS;
	};
	FLAG resetInput(void* input = nullptr) override {
		MASQ_UNUSED(input);
		RETURN SUCCESS;
	};
	FLAG resetNetwork(void* network = nullptr) override {
		MASQ_UNUSED(network);
		RETURN SUCCESS;
	};
	FLAG resetCamera(void* camera = nullptr) override {
		MASQ_UNUSED(camera);
		RETURN SUCCESS;
	};

public:

	uint32_t getScreenWidth() override;
	uint32_t getScreenHeight() override;
	uint32_t getPixelWidth() override;
	uint32_t getPixelHeight() override;
	uint32_t getTotalScreenWidth() override;
	uint32_t getTotalScreenHeight() override;
	uint32_t getTotalPixelWidth() override;
	uint32_t getTotalPixelHeight() override;
	void setScreenWidth(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setScreenHeight(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setPixelWidth(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setPixelHeight(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setTotalScreenWidth(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setTotalScreenHeight(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setTotalPixelWidth(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	void setTotalPixelHeight(uint32_t size) override
	{
		MASQ_UNUSED(size);
	}
	const char* getEmulatorName() override;
	float getEmulationFPS() override;
	void setEmulationID(EMULATION_ID ID) override;
	EMULATION_ID getEmulationID() override;

public:

	bool getRomLoadedStatus() override;
	bool loadRom(std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> rom) override;
	void dumpRom() override;

#pragma endregion INFRASTRUCTURE_METHOD_DECLARATION

#pragma region EMULATION_METHOD_DECLARATION
public:

	uint32_t getHostCPUCycle();
	void nextCycle();

public:

	// Utility to remap a key at runtime
	void reMapKeys(CHIP8_KEYS chipKey, EmuKey newKey);
	io_status getKeyStatus(EmuKey key);
	void captureIO();

public:

	void processAudio();
	void playTheAudioFrame() {};

public:

	bool processDisplay(uint32_t arg0 = NOT_USED) {
		MASQ_UNUSED(arg0); RETURN NOT_USED;
	};
	void scrollDisplay(INC32 H, INC32 V);
	void displayCompleteScreen();
	void clearCompleteScreen();

private:

	void loadQuirks();

public:

	bool saveState(uint8_t id = 0) override;
	bool loadState(uint8_t id = 0) override;

	bool fillGamePlayStack() override;
	bool rewindGamePlay() override;

	int32_t getIdFromSHA1();
	FLAG getProgramFromId(int32_t id, MasqConfig_t* prg);
	FLAG getRomInfo();

public:

	bool runEmulationAtHostRate(uint32_t currentFrame) override;
	bool runEmulationLoopAtHostRate(uint32_t currentFrame) override;
	bool runEmulationAtFixedRate(uint32_t currentFrame) override;
	bool runEmulationLoopAtFixedRate(uint32_t currentFrame) override;

	FLAG onKeyEvent(EmuKey key, EmuKeyAction action) override
	{
		MASQ_UNUSED(key);
		MASQ_UNUSED(action);
		RETURN YES;
	}

public:

	float getEmulationVolume() override;
	void setEmulationVolume(float volume) override;

public:

	void setupVariant(VARIANT ovrd = VARIANT::UNKNOWN);
	bool initializeEmulator() override;
	void destroyEmulator() override;
#pragma endregion EMULATION_METHOD_DECLARATION

#pragma region CHIP8_METHOD_DECLARATION
public:

	int64_t getEmulatedCPUCycle();
	void setEmulatedCPUCycle(int64_t cycles);

	int32_t getEmulatedCPUCyclePerEmulationLoop() {
		RETURN ZERO;
	};
	void setEmulatedCPUCyclePerEmulationLoop(int32_t cycles) {
		MASQ_UNUSED(cycles);
	};
	void incrementEmulatedCPUCycle(uint32_t nCycles, bool flag1 = false) {
		MASQ_UNUSED(nCycles); MASQ_UNUSED(flag1);
	};
	void decrementEmulatedCPUCycle(uint32_t nCycles, bool flag1 = false) {
		MASQ_UNUSED(nCycles); MASQ_UNUSED(flag1);
	};

private:

	bool processCPU();
	bool processOpcode();

public:

	void processTimers();
	bool processInterrupts();
#pragma endregion CHIP8_METHOD_DECLARATION
};
#pragma endregion CORE