#pragma region TRICKS
// masquerade.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
// Shortcuts:
// CTRL + M + O will collapse all.
// CTRL + M + L will expand all. (in VS 2013 - Toggle All outlining)
// CTRL + M + P will expand all and disable outlining.
// CTRL + M + M will collapse / expand the current section.
// CTRL + M + A will collapse all even in Html files
//
#pragma endregion TRICKS

#pragma region REFERENCES
#pragma endregion REFERENCES

// =========================================================
// INCLUDES — emulator modules are always compiled
// =========================================================
#pragma region INCLUDES
#include "helpers.h"
#include "abstractEmulation.h"
#include "defaults.h"
#if MASQ_ENABLE_GOL
#include "gameOfLife.h"
#endif
#if MASQ_ENABLE_CHIP8
#include "chip8.h"
#endif
#if MASQ_ENABLE_SI
#include "spaceInvaders.h"
#endif
#if MASQ_ENABLE_PACMAN
#include "pacMan.h"
#endif
#if MASQ_ENABLE_NES
#include "nes.h"
#endif
#if MASQ_ENABLE_GBC
#include "gbc.h"
#endif
#if MASQ_ENABLE_GBA
#include "gba.h"
#endif

#ifdef __ANDROID__
#include <SDL3/SDL_main.h>
#endif

// =========================================================
// DESKTOP-ONLY INCLUDES  (SDL / ImGui / STB / DWM)
// None of these are available or needed on RPI Pico.
// =========================================================
#ifndef __RPI_PICO__

#pragma region STB_INCLUDES
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#pragma endregion STB_INCLUDES

#pragma region WINDOWS_INCLUDES
#if defined(_WIN32) && (ENABLED_IMGUI_DEFAULT_THEME == NO)
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#endif
#pragma endregion WINDOWS_INCLUDES

#endif // !__RPI_PICO__
#pragma endregion INCLUDES

// =========================================================
// GLOBAL INFRASTRUCTURE DECLARATIONS
// =========================================================
#pragma region GLOBAL_INFRASTRUCTURE_DECLARATIONS

// --- Args
int   gArgc = 0;
char** gArgv = nullptr;
#ifndef __RPI_PICO__
FLAG fbSHA1Enabled = NO;
uint64_t fbSHA1TimeoutSeconds = 5ULL;
std::chrono::steady_clock::time_point fbSHA1StartTime;
#endif

// --- Emscripten / desktop mode flag
#ifdef __EMSCRIPTEN__
FLAG inEnscriptenMode = YES;
#else
FLAG inEnscriptenMode = NO;
#endif

// --- Logging
MAP64 ENABLE_LOGS = 0b0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000'0000;
FLAG  isAppLoggingEnabled = YES;

#ifndef __RPI_PICO__
ImGuiLogBuffer appLog;
FLAG           isImGuiInitialized = NO;

std::vector<std::string> preImGuiLogBuffer;
std::mutex               preImGuiLogMutex;
#endif

// --- Master config instance
//     Desktop : boost::property_tree::ptree (populated from CONFIG.ini)
//     Pico    : PicoConfig_t stub (defaults come from pico_config.h)
static MasqConfig_t config;
static FLAG isMasqHeadless = NO;

// --- Desktop-only UI / path / OpenGL state
#ifndef __RPI_PICO__

// Theme
int     currentEmuTheme = SE_THEME_LIGHT;
int     previousEmuTheme = SE_THEME_LIGHT;
uint8_t customSEpalettes[FIVE * FOUR];

#ifdef __ANDROID__
static std::string s_pending_si_audio_type;
#endif

#ifdef __ANDROID__
#define IMGUI_SEPARATOR_SKIP_ANDROID
#else
#define IMGUI_SEPARATOR_SKIP_ANDROID ImGui::Separator()
#endif

#pragma region MASQUERADE_THEME
// ---- Masquerade UI themes -----------------------------------------------------------------------------
// Four themes (Dark / Light / Black / Phosphor), each described by one small palette: neutral surfaces, ONE
// muted accent, and a few status colours. Every ImGui colour slot is derived from that palette, so no theme
// inherits leftovers from the previously selected one (the old code left red debug colours and stale blues
// behind when switching) and nothing is more colourful than it needs to be.
// The same palette also hands "semantic" colours (good / warn / bad and a few chart tints) to windows that
// draw their own graphics, such as the scheduler stats window, so those stay readable in every theme.

struct MasqThemeSemantics_t
{
	ImVec4 good;
	ImVec4 warn;
	ImVec4 bad;
	ImVec4 neutral;
	ImVec4 series[6]; // muted chart / subsystem tints
};

struct MasqThemePalette_t
{
	ImVec4 windowBg, childBg, popupBg, menuBarBg, titleBg, titleBgActive;
	ImVec4 frameBg, frameBgHovered, frameBgActive;
	ImVec4 button, buttonHovered, buttonActive;
	ImVec4 border;
	ImVec4 text, textDisabled;
	ImVec4 accent;
	MasqThemeSemantics_t semantics;
};

// Updated every time a palette is applied. Dark values until then.
static MasqThemeSemantics_t g_masqThemeSemantics =
{
	ImVec4(0.40f, 0.80f, 0.52f, 1.0f), ImVec4(0.93f, 0.76f, 0.36f, 1.0f), ImVec4(0.93f, 0.42f, 0.42f, 1.0f), ImVec4(0.60f, 0.64f, 0.70f, 1.0f),
	{
		ImVec4(0.42f, 0.78f, 0.56f, 1.0f), ImVec4(0.45f, 0.72f, 0.88f, 1.0f), ImVec4(0.50f, 0.64f, 0.92f, 1.0f),
		ImVec4(0.90f, 0.65f, 0.40f, 1.0f), ImVec4(0.72f, 0.58f, 0.90f, 1.0f), ImVec4(0.88f, 0.78f, 0.45f, 1.0f)
	}
};

static const MasqThemePalette_t& MasqDarkPalette()
{
	static const MasqThemePalette_t p =
	{
		ImVec4(0.122f, 0.126f, 0.134f, 1.00f), // windowBg
		ImVec4(0.160f, 0.165f, 0.175f, 0.45f), // childBg
		ImVec4(0.145f, 0.150f, 0.160f, 0.98f), // popupBg
		ImVec4(0.100f, 0.104f, 0.112f, 1.00f), // menuBarBg
		ImVec4(0.085f, 0.088f, 0.095f, 1.00f), // titleBg
		ImVec4(0.105f, 0.109f, 0.118f, 1.00f), // titleBgActive
		ImVec4(0.170f, 0.176f, 0.188f, 1.00f), // frameBg
		ImVec4(0.205f, 0.212f, 0.226f, 1.00f), // frameBgHovered
		ImVec4(0.245f, 0.254f, 0.270f, 1.00f), // frameBgActive
		ImVec4(0.200f, 0.208f, 0.222f, 1.00f), // button
		ImVec4(0.250f, 0.260f, 0.278f, 1.00f), // buttonHovered
		ImVec4(0.300f, 0.312f, 0.334f, 1.00f), // buttonActive
		ImVec4(0.235f, 0.243f, 0.258f, 1.00f), // border
		ImVec4(0.915f, 0.925f, 0.940f, 1.00f), // text
		ImVec4(0.545f, 0.560f, 0.585f, 1.00f), // textDisabled
		ImVec4(0.380f, 0.630f, 0.900f, 1.00f), // accent (muted blue)
		{
			ImVec4(0.40f, 0.80f, 0.52f, 1.0f), ImVec4(0.93f, 0.76f, 0.36f, 1.0f), ImVec4(0.93f, 0.42f, 0.42f, 1.0f), ImVec4(0.60f, 0.64f, 0.70f, 1.0f),
			{
				ImVec4(0.42f, 0.78f, 0.56f, 1.0f), ImVec4(0.45f, 0.72f, 0.88f, 1.0f), ImVec4(0.50f, 0.64f, 0.92f, 1.0f),
				ImVec4(0.90f, 0.65f, 0.40f, 1.0f), ImVec4(0.72f, 0.58f, 0.90f, 1.0f), ImVec4(0.88f, 0.78f, 0.45f, 1.0f)
			}
		}
	};
	RETURN p;
}

static const MasqThemePalette_t& MasqLightPalette()
{
	static const MasqThemePalette_t p =
	{
		ImVec4(0.945f, 0.949f, 0.957f, 1.00f), // windowBg
		ImVec4(0.900f, 0.905f, 0.915f, 0.55f), // childBg
		ImVec4(0.985f, 0.986f, 0.990f, 0.98f), // popupBg
		ImVec4(0.905f, 0.910f, 0.922f, 1.00f), // menuBarBg
		ImVec4(0.875f, 0.882f, 0.898f, 1.00f), // titleBg
		ImVec4(0.840f, 0.850f, 0.870f, 1.00f), // titleBgActive
		ImVec4(0.880f, 0.888f, 0.903f, 1.00f), // frameBg
		ImVec4(0.835f, 0.846f, 0.866f, 1.00f), // frameBgHovered
		ImVec4(0.790f, 0.803f, 0.828f, 1.00f), // frameBgActive
		ImVec4(0.850f, 0.860f, 0.880f, 1.00f), // button
		ImVec4(0.800f, 0.815f, 0.840f, 1.00f), // buttonHovered
		ImVec4(0.745f, 0.762f, 0.795f, 1.00f), // buttonActive
		ImVec4(0.745f, 0.760f, 0.785f, 1.00f), // border
		ImVec4(0.105f, 0.115f, 0.135f, 1.00f), // text
		ImVec4(0.455f, 0.470f, 0.500f, 1.00f), // textDisabled
		ImVec4(0.145f, 0.420f, 0.780f, 1.00f), // accent (deeper blue for contrast on light)
		{
			ImVec4(0.12f, 0.58f, 0.30f, 1.0f), ImVec4(0.74f, 0.50f, 0.05f, 1.0f), ImVec4(0.80f, 0.20f, 0.20f, 1.0f), ImVec4(0.40f, 0.44f, 0.50f, 1.0f),
			{
				ImVec4(0.15f, 0.60f, 0.35f, 1.0f), ImVec4(0.10f, 0.50f, 0.65f, 1.0f), ImVec4(0.22f, 0.40f, 0.80f, 1.0f),
				ImVec4(0.80f, 0.45f, 0.10f, 1.0f), ImVec4(0.52f, 0.32f, 0.76f, 1.0f), ImVec4(0.62f, 0.50f, 0.05f, 1.0f)
			}
		}
	};
	RETURN p;
}

static const MasqThemePalette_t& MasqBlackPalette()
{
	static const MasqThemePalette_t p =
	{
		ImVec4(0.000f, 0.000f, 0.000f, 1.00f), // windowBg
		ImVec4(0.050f, 0.050f, 0.055f, 0.60f), // childBg
		ImVec4(0.045f, 0.045f, 0.050f, 0.99f), // popupBg
		ImVec4(0.000f, 0.000f, 0.000f, 1.00f), // menuBarBg
		ImVec4(0.000f, 0.000f, 0.000f, 1.00f), // titleBg
		ImVec4(0.045f, 0.045f, 0.050f, 1.00f), // titleBgActive
		ImVec4(0.100f, 0.102f, 0.108f, 1.00f), // frameBg
		ImVec4(0.140f, 0.143f, 0.152f, 1.00f), // frameBgHovered
		ImVec4(0.185f, 0.190f, 0.200f, 1.00f), // frameBgActive
		ImVec4(0.135f, 0.138f, 0.146f, 1.00f), // button
		ImVec4(0.180f, 0.185f, 0.196f, 1.00f), // buttonHovered
		ImVec4(0.230f, 0.236f, 0.250f, 1.00f), // buttonActive
		ImVec4(0.155f, 0.158f, 0.168f, 1.00f), // border
		ImVec4(0.900f, 0.905f, 0.915f, 1.00f), // text
		ImVec4(0.500f, 0.510f, 0.530f, 1.00f), // textDisabled
		ImVec4(0.400f, 0.640f, 0.900f, 1.00f), // accent
		{
			ImVec4(0.40f, 0.80f, 0.52f, 1.0f), ImVec4(0.93f, 0.76f, 0.36f, 1.0f), ImVec4(0.93f, 0.42f, 0.42f, 1.0f), ImVec4(0.60f, 0.64f, 0.70f, 1.0f),
			{
				ImVec4(0.42f, 0.78f, 0.56f, 1.0f), ImVec4(0.45f, 0.72f, 0.88f, 1.0f), ImVec4(0.50f, 0.64f, 0.92f, 1.0f),
				ImVec4(0.90f, 0.65f, 0.40f, 1.0f), ImVec4(0.72f, 0.58f, 0.90f, 1.0f), ImVec4(0.88f, 0.78f, 0.45f, 1.0f)
			}
		}
	};
	RETURN p;
}

// Phosphor keeps its CRT look (setupPhosphorTheme still overrides the slots it cares about, so the Console window
// and the glow pass stay identical). This palette only fills every OTHER slot in the same green family, so
// nothing is left over from a previous theme.
static const MasqThemePalette_t& MasqPhosphorPalette()
{
	static const MasqThemePalette_t p =
	{
		ImVec4(3.0f / 255.0f, 7.0f / 255.0f, 4.0f / 255.0f, 1.00f),       // windowBg
		ImVec4(3.0f / 255.0f, 7.0f / 255.0f, 4.0f / 255.0f, 1.00f),       // childBg
		ImVec4(3.0f / 255.0f, 7.0f / 255.0f, 4.0f / 255.0f, 0.98f),       // popupBg
		ImVec4(6.0f / 255.0f, 16.0f / 255.0f, 9.0f / 255.0f, 1.00f),      // menuBarBg
		ImVec4(4.0f / 255.0f, 10.0f / 255.0f, 6.0f / 255.0f, 1.00f),      // titleBg
		ImVec4(6.0f / 255.0f, 20.0f / 255.0f, 11.0f / 255.0f, 1.00f),     // titleBgActive
		ImVec4(0.015f, 0.050f, 0.025f, 0.60f),                            // frameBg
		ImVec4(0.030f, 0.160f, 0.070f, 0.75f),                            // frameBgHovered
		ImVec4(0.050f, 0.280f, 0.120f, 0.90f),                            // frameBgActive
		ImVec4(0.020f, 0.100f, 0.045f, 0.70f),                            // button
		ImVec4(0.040f, 0.220f, 0.090f, 0.85f),                            // buttonHovered
		ImVec4(0.060f, 0.350f, 0.140f, 1.00f),                            // buttonActive
		ImVec4(50.0f / 255.0f, 180.0f / 255.0f, 100.0f / 255.0f, 140.0f / 255.0f), // border
		ImVec4(0.350f, 0.950f, 0.550f, 1.00f),                            // text
		ImVec4(0.120f, 0.450f, 0.220f, 0.75f),                            // textDisabled
		ImVec4(0.350f, 0.950f, 0.550f, 1.00f),                            // accent (same phosphor green)
		{
			ImVec4(0.35f, 0.95f, 0.55f, 1.0f), ImVec4(0.95f, 0.78f, 0.30f, 1.0f), ImVec4(0.95f, 0.40f, 0.32f, 1.0f), ImVec4(0.22f, 0.60f, 0.34f, 1.0f),
			{
				ImVec4(0.35f, 0.95f, 0.55f, 1.0f), ImVec4(0.25f, 0.75f, 0.45f, 1.0f), ImVec4(0.45f, 0.98f, 0.68f, 1.0f),
				ImVec4(0.18f, 0.60f, 0.35f, 1.0f), ImVec4(0.60f, 0.98f, 0.75f, 1.0f), ImVec4(0.30f, 0.85f, 0.60f, 1.0f)
			}
		}
	};
	RETURN p;
}

// Fills EVERY colour slot from a palette.
static void MasqApplyPalette(const MasqThemePalette_t& p)
{
	ImVec4* c = ImGui::GetStyle().Colors;

	auto alpha = [](const ImVec4& v, float a) { RETURN ImVec4(v.x, v.y, v.z, a); };
	auto mix = [](const ImVec4& a, const ImVec4& b, float t)
		{
			RETURN ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
		};

	// Surfaces and text
	c[ImGuiCol_Text] = p.text;
	c[ImGuiCol_TextDisabled] = p.textDisabled;
	c[ImGuiCol_WindowBg] = p.windowBg;
	c[ImGuiCol_ChildBg] = p.childBg;
	c[ImGuiCol_PopupBg] = p.popupBg;
	c[ImGuiCol_Border] = p.border;
	c[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	c[ImGuiCol_MenuBarBg] = p.menuBarBg;
	c[ImGuiCol_TitleBg] = p.titleBg;
	c[ImGuiCol_TitleBgActive] = p.titleBgActive;
	c[ImGuiCol_TitleBgCollapsed] = p.titleBg;

	// Inputs
	c[ImGuiCol_FrameBg] = p.frameBg;
	c[ImGuiCol_FrameBgHovered] = p.frameBgHovered;
	c[ImGuiCol_FrameBgActive] = p.frameBgActive;
	c[ImGuiCol_Button] = p.button;
	c[ImGuiCol_ButtonHovered] = p.buttonHovered;
	c[ImGuiCol_ButtonActive] = p.buttonActive;
	c[ImGuiCol_CheckMark] = p.accent;
	c[ImGuiCol_SliderGrab] = alpha(p.accent, 0.80f);
	c[ImGuiCol_SliderGrabActive] = p.accent;

	// Selection / headers: the accent as a soft tint, never a solid block
	c[ImGuiCol_Header] = alpha(p.accent, 0.22f);
	c[ImGuiCol_HeaderHovered] = alpha(p.accent, 0.36f);
	c[ImGuiCol_HeaderActive] = alpha(p.accent, 0.52f);
	c[ImGuiCol_TextSelectedBg] = alpha(p.accent, 0.35f);

	// Separators, grips, scrollbars
	c[ImGuiCol_Separator] = p.border;
	c[ImGuiCol_SeparatorHovered] = alpha(p.accent, 0.65f);
	c[ImGuiCol_SeparatorActive] = p.accent;
	c[ImGuiCol_ResizeGrip] = alpha(p.accent, 0.18f);
	c[ImGuiCol_ResizeGripHovered] = alpha(p.accent, 0.50f);
	c[ImGuiCol_ResizeGripActive] = alpha(p.accent, 0.85f);
	c[ImGuiCol_ScrollbarBg] = alpha(p.menuBarBg, 0.55f);
	c[ImGuiCol_ScrollbarGrab] = mix(p.frameBgActive, p.text, 0.12f);
	c[ImGuiCol_ScrollbarGrabHovered] = mix(p.frameBgActive, p.text, 0.28f);
	c[ImGuiCol_ScrollbarGrabActive] = mix(p.frameBgActive, p.text, 0.45f);

	// Tabs (old names on purpose: they exist in the ImGui version Masquerade builds against)
	c[ImGuiCol_Tab] = p.menuBarBg;
	c[ImGuiCol_TabHovered] = mix(p.frameBgHovered, p.accent, 0.35f);
	c[ImGuiCol_TabSelected] = mix(p.frameBgActive, p.accent, 0.20f);
	c[ImGuiCol_TabDimmed] = p.menuBarBg;
	c[ImGuiCol_TabDimmedSelected] = p.frameBgHovered;
#ifdef IMGUI_HAS_DOCK
	c[ImGuiCol_DockingPreview] = alpha(p.accent, 0.65f);
	c[ImGuiCol_DockingEmptyBg] = mix(p.windowBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.30f);
#endif

	// Plots and tables
	c[ImGuiCol_PlotLines] = p.accent;
	c[ImGuiCol_PlotLinesHovered] = mix(p.accent, p.text, 0.50f);
	c[ImGuiCol_PlotHistogram] = alpha(p.accent, 0.85f);
	c[ImGuiCol_PlotHistogramHovered] = mix(p.accent, p.text, 0.50f);
	c[ImGuiCol_TableHeaderBg] = p.menuBarBg;
	c[ImGuiCol_TableBorderStrong] = p.border;
	c[ImGuiCol_TableBorderLight] = alpha(p.border, p.border.w * 0.55f);
	c[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	c[ImGuiCol_TableRowBgAlt] = alpha(p.text, 0.04f);

	// Navigation / drag and drop / modal dimming (the accent instead of the old red debug colours)
	c[ImGuiCol_DragDropTarget] = p.accent;
	c[ImGuiCol_NavHighlight] = p.accent;
	c[ImGuiCol_NavWindowingHighlight] = alpha(p.text, 0.70f);
	c[ImGuiCol_NavWindowingDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.20f);
	c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.55f);

	g_masqThemeSemantics = p.semantics;
}

// Shared geometry for Dark / Light / Black / Custom. Only purely visual metrics change here (rounding and a popup
// hairline). Every spacing / padding / size value is kept exactly as it was, because parts of the UI (the recently
// played screen, its hover strips, the emulation window) are laid out from them.
static void MasqApplyMetrics()
{
	ImGuiStyle& s = ImGui::GetStyle();

	// Layout metrics: unchanged
	s.WindowPadding = ImVec2(8.0f, 8.0f);
	s.FramePadding = ImVec2(5.0f, 2.0f);
	s.ItemSpacing = ImVec2(6.0f, 6.0f);
	s.TouchExtraPadding = ImVec2(2.0f, 4.0f);
	s.IndentSpacing = 25.0f;
	s.ScrollbarSize = 15.0f;
	s.GrabMinSize = 10.0f;

	s.WindowBorderSize = 0.0f;
	s.ChildBorderSize = 0.0f;
	s.PopupBorderSize = 1.0f; // menus and popups get a hairline so they separate from what is behind them
	s.FrameBorderSize = 0.0f;
	s.TabBorderSize = 0.0f;

	s.WindowRounding = 0.0f; // platform (viewport) windows must stay square
	s.ChildRounding = 4.0f;
	s.FrameRounding = 3.0f;
	s.PopupRounding = 5.0f;
	s.ScrollbarRounding = 9.0f;
	s.GrabRounding = 100.0f;
	s.TabRounding = 4.0f;

	s.LogSliderDeadzone = 4.0f;
	s.ButtonTextAlign = ImVec2(0.5f, 0.5f);
}

// ---- Small helpers for tool windows (Cheats and similar) ----------------------------------------------------
// Section heading: the theme's single accent colour, no extra geometry.
[[maybe_unused]] static void MasqSectionLabel(const char* label)
{
	ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", label);
}

// SameLine() only when a radio button / checkbox with this label still fits on the current row.
// Call it right after the previous widget; otherwise the next widget simply wraps to its own row.
[[maybe_unused]] static void MasqSameLineIfFits(const char* nextLabel)
{
	const ImGuiStyle& style = ImGui::GetStyle();
	const float nextWidth = ImGui::GetFrameHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(nextLabel).x;
	const float rowRight = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - style.WindowPadding.x - style.ScrollbarSize;
	if (ImGui::GetItemRectMax().x + style.ItemSpacing.x + nextWidth <= rowRight)
	{
		ImGui::SameLine();
	}
}
#pragma endregion MASQUERADE_THEME

#pragma region MASQUERADE_HOME_SCREEN
// ---- Home screen pieces (what is shown before a game is loaded) ----------------------------------------------
// Tint for a system. Phosphor ends up all green because its tints are green.
[[maybe_unused]] static ImVec4 MasqSystemColor(const char* system)
{
	const MasqThemeSemantics_t& t = g_masqThemeSemantics;
	if (strcmp(system, "GB") == 0)  RETURN t.series[0];
	if (strcmp(system, "GBC") == 0) RETURN t.series[1];
	if (strcmp(system, "GBA") == 0) RETURN t.series[2];
	if (strcmp(system, "NES") == 0) RETURN t.series[3];
	if (strcmp(system, "CH8") == 0) RETURN t.series[4];
	RETURN t.neutral;
}

// Small rounded "GBA" / "NES" tag. The caller positions the cursor where the old plain text went (the column starts
// FramePadding.x * 2 to its left); the chip is centred in that column so it never runs into the name next to it.
[[maybe_unused]] static void MasqDrawSystemChip(const char* system, float columnWidth)
{
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImVec4 tint = MasqSystemColor(system);
	const ImVec2 cursor = ImGui::GetCursorScreenPos();
	const ImVec2 size = ImGui::CalcTextSize(system);
	const float columnLeft = cursor.x - ImGui::GetStyle().FramePadding.x * 2.0f;
	const float chipWidth = size.x + 8.0f;
	const float chipLeft = columnLeft + (columnWidth - chipWidth) * 0.5f;
	const ImVec2 chipMin(chipLeft, cursor.y - 2.0f);
	const ImVec2 chipMax(chipLeft + chipWidth, cursor.y + size.y + 2.0f);

	drawList->AddRectFilled(chipMin, chipMax, ImGui::GetColorU32(ImVec4(tint.x, tint.y, tint.z, 0.14f)), 4.0f);
	drawList->AddRect(chipMin, chipMax, ImGui::GetColorU32(ImVec4(tint.x, tint.y, tint.z, 0.50f)), 4.0f);
	drawList->AddText(ImVec2(chipLeft + 4.0f, cursor.y), ImGui::GetColorU32(tint), system);
	ImGui::Dummy(size);
}

static float gAndroidEdgeLogical = 0.0f; // logical units kept clear at the left/right edges on Android (curved screens)

// Height of the hero band at the top of the home screen.
[[maybe_unused]] static float MasqHomeHeroHeight()
{
	RETURN ImGui::GetFontSize() * 1.9f + ImGui::GetTextLineHeight() * 2.0f + 34.0f;
}

// Hero band: name, version, tagline, the systems Masquerade runs, and a one-line hint. Drawn with the draw list at
// 'origin' (screen space), so it never disturbs the layout of the list below it.
[[maybe_unused]] static void MasqDrawHomeHero(const ImVec2& origin, float width, float height, const char* title, const char* tagline, float version)
{
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImVec4 accent = ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
	const ImVec4 text = ImGui::GetStyleColorVec4(ImGuiCol_Text);
	const ImVec4 background = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
	const ImVec4 label(text.x + (background.x - text.x) * 0.38f, text.y + (background.y - text.y) * 0.38f, text.z + (background.z - text.z) * 0.38f, 1.0f);
	const float pad = 18.0f + gAndroidEdgeLogical;
	const float titleSize = ImGui::GetFontSize() * 1.9f;
	const float lineHeight = ImGui::GetTextLineHeight();

	// Title and version
	drawList->AddText(ImGui::GetFont(), titleSize, ImVec2(origin.x + pad, origin.y + 10.0f), ImGui::GetColorU32(accent), title);
	char versionText[32];
	snprintf(versionText, sizeof(versionText), "v%.4f", version);
	const ImVec2 versionSize = ImGui::CalcTextSize(versionText);
	drawList->AddText(ImVec2(origin.x + width - pad - versionSize.x, origin.y + 10.0f + titleSize - lineHeight - 2.0f), ImGui::GetColorU32(label), versionText);

	// Tagline
	const float taglineY = origin.y + 10.0f + titleSize + 2.0f;
	drawList->AddText(ImVec2(origin.x + pad, taglineY), ImGui::GetColorU32(label), tagline);

	// Supported systems as chips
	const char* systems[] = { "GB", "GBC", "NES", "GBA", "CH8" };
	const float chipY = taglineY + lineHeight + 8.0f;
	float x = origin.x + pad;
	for (const char* system : systems)
	{
		const ImVec4 tint = MasqSystemColor(system);
		const ImVec2 size = ImGui::CalcTextSize(system);
		const ImVec2 chipMin(x, chipY);
		const ImVec2 chipMax(x + size.x + 12.0f, chipY + lineHeight + 4.0f);

		drawList->AddRectFilled(chipMin, chipMax, ImGui::GetColorU32(ImVec4(tint.x, tint.y, tint.z, 0.14f)), 4.0f);
		drawList->AddRect(chipMin, chipMax, ImGui::GetColorU32(ImVec4(tint.x, tint.y, tint.z, 0.50f)), 4.0f);
		drawList->AddText(ImVec2(x + 6.0f, chipY + 2.0f), ImGui::GetColorU32(tint), system);
		x = chipMax.x + 8.0f;
	}

	// One-line hint, right aligned, only when it fits next to the chips
	const char* hint = "Drop a ROM here or use the File menu";
	const float hintWidth = ImGui::CalcTextSize(hint).x;
	if (x + hintWidth + pad < origin.x + width)
	{
		drawList->AddText(ImVec2(origin.x + width - pad - hintWidth, chipY + 2.0f), ImGui::GetColorU32(label), hint);
	}

	// Thin accent line closing the band
	const float lineY = origin.y + height - 4.0f;
	drawList->AddLine(ImVec2(origin.x + pad, lineY), ImVec2(origin.x + width - pad, lineY), ImGui::GetColorU32(ImVec4(accent.x, accent.y, accent.z, 0.35f)), 1.0f);
}
#pragma endregion MASQUERADE_HOME_SCREEN

// Init screen
#ifdef __EMSCRIPTEN__
FLAG initScreen = YES;
#else
FLAG initScreen = NO;
#endif
FLAG splashDismissRequested = NO; // set from the page on the first real user gesture (web)

// Drag-n-drop / menu-triggered ROM selection
std::vector<std::string> dynamicDragNDropAndMenuSelect;
#ifdef __ANDROID__
#include <mutex>
// The SDL file-dialog callback runs on the Java UI thread, so results are queued here and drained on the main loop thread
std::vector<std::string> androidPendingRoms;
std::mutex               androidPendingRomsMutex;
#endif

// Recently opened items
const DIM8           _MAX_RECENTLY_USED_LIST_SIZE = EIGHT;
std::string          recentlyOpenedListPath;
std::deque<std::string> recentlyOpenedList;
#ifdef __EMSCRIPTEN__
FLAG webQuitPending = NO; // Quit waits for IndexedDB to finish saving before leaving
#endif

// Menu-click control flags
FLAG quitOnMenuClick = NO;
FLAG rebootNeededOnMenuClick = NO;
FLAG saveContextOnReboot = NO;
FLAG startFromBoot = NO;

// Path strings (populated in postPrimaryBootLoader)
std::string exeName = "masquerade.exe";
std::string _BIOS_LOCATION;
std::string _CONFIG_LOCATION;
std::string _EXE_LOCATION;
std::string _IMGUI_LOCATION;
std::string _SAVE_LOCATION;
std::string _CHEAT_SAVE_LOCATION;
std::string _UI_INTERNAL_LOCATION;
std::string _FONT_LOCATION;

// OpenGL framebuffer / texture / shader handles
float    emuWindowX = 0.0f;
float    emuWindowY = 0.0f;
float    emuWindowMaxX = 0.0f;
float    emuWindowMaxY = 0.0f;
uint32_t frame_buffer = 0;
uint32_t masquerade_texture = 0;
uint32_t shaderProgramBasic = 0;
uint32_t shaderProgramBlend = 0;
uint32_t fullscreenVAO = 0;
uint32_t fullscreenVBO = 0;
uint32_t FRAME_BUFFER_SCALE = 4;

#pragma region IMGUI_SPECIFIC_DECLARATIONS

// IMGUI default window settings
const std::string imguiDefaultIni = R"(
[Window][Debug##Default]
ViewportPos=2541,1373
ViewportId=0x16723995
Size=32,36
Collapsed=0

[Window][Emulation Window (Chip8)]
Pos=0,20
Size=528,268
Collapsed=0
DockId=0x00000001,0

[Window][Emulation Window (NES)]
Pos=0,20
Size=528,492
Collapsed=0
DockId=0x00000001,0

[Window][Emulation Window (GB-GBC)]
Pos=0,24
Size=336,296
Collapsed=0
DockId=0x00000001,0

[Window][Emulation Window (Game Of Life)]
Pos=0,20
Size=1040,1036
Collapsed=0
DockId=0x00000001,0

[Window][Emulation Window (Space Invaders)]
Pos=0,20
Size=464,524
Collapsed=0
DockId=0x00000001,0

[Window][Emulation Window (GBA)]
Pos=0,20
Size=256,172
Collapsed=0
DockId=0x00000001,0

[Window][WindowOverViewport_11111111]
Pos=0,20
Size=515,277
Collapsed=0

[Window][Emulation Window (Masquerade)]
Pos=0,20
Size=515,277
Collapsed=0
DockId=0x00000001,0

[Window][Open GB/GBC]
Pos=61,140
Size=608,400
Collapsed=0

[Window][Emulation Window (PacMan)]
Pos=0,20
Size=528,588
Collapsed=0
DockId=0x00000001,0

[Window][Updater]
Pos=0,20
Size=345,180
Collapsed=0
DockId=0x00000001,1

[Window][Credits]
Pos=0,20
Size=525,355
Collapsed=0
DockId=0x00000001,1

[Window][Logger (APP)]
Pos=0,20
Size=933,651
Collapsed=0
DockId=0x00000001,1

[Window][Cheats]
Pos=2146,20
Size=414,1349
Collapsed=0
DockId=0x00000003,0

[Window][##MainMenuBar]
Size=800,21
Collapsed=0

[Window][##scrolling]
Pos=0,20
Size=525,355
Collapsed=0
DockId=0x00000001,1

[Window][Emulation Window (Masquerade)/##Child1_ABA40F6A]
IsChild=1
Size=525,405

[Window][About]
Pos=0,20
Size=1013,570
Collapsed=0
DockId=0x00000001,1

[Window][Emulation]
Pos=60,60
Size=4,44
Collapsed=0

[Window][Logger Console]
Pos=0,20
Size=345,180
Collapsed=0
DockId=0x00000001,1

[Window][Registers##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=8,188
Size=578,398
Collapsed=0
DockId=0x00000007,0

[Window][OAM / Sprites##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=8,588
Size=578,547
Collapsed=0
DockId=0x00000008,0

[Window][Complete Viewport##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=588,188
Size=670,421
Collapsed=0
DockId=0x0000000B,0

[Window][BG Map##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=588,611
Size=670,268
Collapsed=0
DockId=0x0000000D,0

[Window][Window Map##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=588,881
Size=670,254
Collapsed=0
DockId=0x0000000E,0

[Window][Tiles##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=1260,188
Size=461,566
Collapsed=0
DockId=0x00000009,0

[Window][Palettes##GBCDebug]
ViewportPos=461,139
ViewportId=0xF13B4093
Pos=1260,756
Size=461,379
Collapsed=0
DockId=0x0000000A,0

[Window][GBC PPU Debugger]
ViewportPos=478,227
ViewportId=0x2114C8FA
Size=1700,950
Collapsed=0

[Window][GB-GBC PPU Debugger]
ViewportPos=461,139
ViewportId=0xF13B4093
Size=1729,1143
Collapsed=0

[Window][Registers##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=8,188
Size=567,408
Collapsed=0
DockId=0x00000015,0

[Window][Nametables##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=577,188
Size=589,943
Collapsed=0
DockId=0x00000011,1

[Window][Pattern Tables##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=1168,188
Size=562,683
Collapsed=0
DockId=0x00000013,0

[Window][OAM / Sprites##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=8,598
Size=567,533
Collapsed=0
DockId=0x00000016,0

[Window][Palettes##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=1168,873
Size=562,258
Collapsed=0
DockId=0x00000014,0

[Window][NES PPU Debugger]
ViewportPos=425,28
ViewportId=0x3B919680
Size=1738,1139
Collapsed=0

[Window][Composite Viewport##NESDebug]
ViewportPos=425,28
ViewportId=0x3B919680
Pos=577,188
Size=589,943
Collapsed=0
DockId=0x00000011,0

[Window][Console]
Pos=0,20
Size=2560,1349
Collapsed=0
DockId=0x00000001,1

[Window][Console##standalone]
ViewportPos=1548,503
ViewportId=0xF62E641B
Size=842,359
Collapsed=0

[Window][Hardware Camera Feed]
ViewportPos=441,447
ViewportId=0xE0638DF9
Size=640,500
Collapsed=0

[Window][GBC Capture: All Stages]
ViewportPos=480,410
ViewportId=0x183AE5A0
Size=630,563
Collapsed=0

[Docking][Data]
DockSpace         ID=0x08BD597D Window=0x1BBC0F80 Pos=1022,567 Size=515,277 Split=X Selected=0x18F550F9
  DockNode        ID=0x00000001 Parent=0x08BD597D SizeRef=2144,1352 CentralNode=1 HiddenTabBar=1 Selected=0x5F0147C1
  DockNode        ID=0x00000003 Parent=0x08BD597D SizeRef=414,1352 HiddenTabBar=1 Selected=0x97A6199F
DockSpace         ID=0xCFDD4DDB Pos=433,216 Size=1722,943 Split=X
  DockNode        ID=0x0000000F Parent=0xCFDD4DDB SizeRef=567,600 Split=Y Selected=0xAC525BE4
    DockNode      ID=0x00000015 Parent=0x0000000F SizeRef=431,449 Selected=0xAC525BE4
    DockNode      ID=0x00000016 Parent=0x0000000F SizeRef=431,586 Selected=0xF551C0A1
  DockNode        ID=0x00000010 Parent=0xCFDD4DDB SizeRef=1153,600 Split=X
    DockNode      ID=0x00000011 Parent=0x00000010 SizeRef=589,600 CentralNode=1 Selected=0xD45BFF55
    DockNode      ID=0x00000012 Parent=0x00000010 SizeRef=562,600 Split=Y
      DockNode    ID=0x00000013 Parent=0x00000012 SizeRef=247,683 Selected=0xDD85186A
      DockNode    ID=0x00000014 Parent=0x00000012 SizeRef=247,258 Selected=0xA66D74E5
DockSpace         ID=0xE7F226C9 Pos=469,327 Size=1713,947 Split=X
  DockNode        ID=0x00000002 Parent=0xE7F226C9 SizeRef=578,600 Split=Y
    DockNode      ID=0x00000007 Parent=0x00000002 SizeRef=249,398 Selected=0x7495D2ED
    DockNode      ID=0x00000008 Parent=0x00000002 SizeRef=249,547 Selected=0x2D9649A8
  DockNode        ID=0x00000004 Parent=0xE7F226C9 SizeRef=1133,600 Split=X
    DockNode      ID=0x00000005 Parent=0x00000004 SizeRef=670,600 Split=Y
      DockNode    ID=0x0000000B Parent=0x00000005 SizeRef=500,421 CentralNode=1 Selected=0x5442A268
      DockNode    ID=0x0000000C Parent=0x00000005 SizeRef=500,524 Split=Y
        DockNode  ID=0x0000000D Parent=0x0000000C SizeRef=500,268 Selected=0x80EBA47F
        DockNode  ID=0x0000000E Parent=0x0000000C SizeRef=500,254 Selected=0x2AAD78F0
    DockNode      ID=0x00000006 Parent=0x00000004 SizeRef=461,600 Split=Y
      DockNode    ID=0x00000009 Parent=0x00000006 SizeRef=247,358 Selected=0x3A5114C4
      DockNode    ID=0x0000000A Parent=0x00000006 SizeRef=247,240 Selected=0x7EAAFDEC
)";
#pragma endregion IMGUI_SPECIFIC_DECLARATIONS

#endif // !__RPI_PICO__

// Camera Support (desktop-only, not available on Pico)
#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
GLuint camera_gl_texture = 0;
FLAG show_camera_hardware_window = NO;
FLAG camera_success = NO;
FLAG camera_connected = NO;
static SDL_Camera* camera = nullptr;
#else
static void* camera = nullptr;
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 

// --- Emulation state (always present)
INC8  numberOfRomsSelected = RESET;
std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> romsToRun;

unsigned long crcTable[256] = { 0 };
ROM           ROM_TYPE = ROM::NO_ROM;

debugConfig_t debugConfig;
FLAG          HitSkipPoint = NO;
FLAG          HitBreakPoint = NO;

FLAG     _ENABLE_AUDIO = NO;
FLAG     _MUTE_AUDIO = NO;
FLAG     _ENABLE_DISASSEMBLER = NO;
uint32_t _XSCALE = ONE;
FLAG     _ENABLE_FRAME_LIMIT = NO;
uint32_t _XFPS = ONE;
FLAG     _ENABLE_QUICK_SAVE = YES;
FLAG     _ENABLE_BESS_FORMAT = NO;
FLAG     _ENABLE_REWIND = NO;
uint32_t _REWIND_BUFFER_SIZE = 5000;
int32_t  _TEST_NUMBER = INVALID;
FLAG     _ENABLE_ACCURATE_INPUT_SAMPLING = NO;

// Indicates that an absolute save-state output is loaded instead of a valid ROM
FLAG isAbsoluteLoad = NO;

// FIR filter sample buffer
double bufferForFIR[2048];

// Current actual FPS (written by desktop render loop, informational on Pico)
float _ACTUAL_FPS = 0.0f;

// Network support
uint32_t nEmulationInstanceID = ZERO;
FLAG     bWaitingForConnection = YES;

// Profiler
static uint32_t profilerFrameRate = ZERO;

// Video / palette state (palette IDs still relevant on Pico Waveshark display)
VIDEO_FILTERS currEnVFilter = VIDEO_FILTERS::NEAREST_FILTER;
PALETTE_ID    currEnGbPalette = PALETTE_ID::PALETTE_1;
PALETTE_ID    currEnGbcPalette = PALETTE_ID::PALETTE_1;

// GB/GBC Support
FLAG _DISABLE_SGB_IN_NEXT_RUN = NO;

// NES Support
FLAG enableZapper = NO;
int32_t zapperDebugX = ZERO;
int32_t zapperDebugY = ZERO;
int32_t zapperDebugLy = ZERO;
int32_t zapperDebugCy = ZERO;
bool zapperDebugBeam[ZAPPER_DEBUG_SIZE][ZAPPER_DEBUG_SIZE] = {};
bool zapperDebugLight[ZAPPER_DEBUG_SIZE][ZAPPER_DEBUG_SIZE] = {};
FLAG showZapperDebugOverlay = NO;
FLAG nesReset = NO;
FLAG forceNTSC = NO;
FLAG forcePAL = NO;
float ntscPhaseOffsetDegrees = 104.5f; // calibration constant -- tune against a known flat-color screen; see ntsc.shaders
#if (ENABLE_SINGLE_PALETTE_NTSC_FILTER_DEBUG == YES)
int ntscDebugPaletteIndex = INVALID;
#endif

#pragma endregion GLOBAL_INFRASTRUCTURE_DECLARATIONS

// =========================================================
// GLOBAL INFRASTRUCTURE DEFINITION
// =========================================================
#pragma region GLOBAL_INFRASTRUCTURE_DEFINITION

// ---- Profiler ------------------------------------------
// timerStart uses std::thread — not available on bare-metal Pico
#pragma region PROFILER
#ifndef __RPI_PICO__

void timerStart(std::function<void(void)> func, unsigned int interval)
{
	std::thread([func, interval]()
		{
			while (true)
			{
				auto x = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval);
				func();
				std::this_thread::sleep_until(x);
			}
		}).detach();
}

void displayNonPGEBasedFPS()
{
	if (debugConfig._DEBUG_PROFILER == true)
	{
		INFO("Non-PGE FPS: %d", profilerFrameRate);
		profilerFrameRate = ZERO;
	}
}

#endif // !__RPI_PICO__

void runProfiler()
{
	if (debugConfig._DEBUG_PROFILER == true)
	{
		++profilerFrameRate;
	}
}
#pragma endregion PROFILER

// ---- Emscripten persistent-FS helpers ------------------
#pragma region EMSCRIPTEN
#ifdef __EMSCRIPTEN__
FLAG SavePersistentFSComplete = NO;
FLAG ClearPersistentFSComplete = NO;

extern "C" void onSavePersistentFSComplete() 
{
	SavePersistentFSComplete = YES;
}
extern "C" void onClearPersistentFSComplete() 
{
	ClearPersistentFSComplete = YES;
}

extern "C" void onSilentSavePersistentFSComplete() 
{
	INFO("BIOS saved to IndexedDB silently. No restart required.");
}

extern "C"
{
	EMSCRIPTEN_KEEPALIVE void listEmFilesRecursive(const std::string& path = "/")
	{
		DIR* dir = opendir(path.c_str());
		if (!dir)
		{
			INFO("Cannot open directory: %s", path.c_str());
			RETURN;
		}

		dirent* entry;
		while ((entry = readdir(dir)) != nullptr)
		{
			std::string name = entry->d_name;
			if (name == "." || name == "..")
				continue;

			std::string fullPath = path + (path.back() == '/' ? "" : "/") + name;
			INFO("%s", fullPath.c_str());

			struct stat st;
			if (stat(fullPath.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
				listEmFilesRecursive(fullPath);
		}

		closedir(dir);
	}

	EMSCRIPTEN_KEEPALIVE void listEmFiles()
	{
		INFO("____________________________________");
		listEmFilesRecursive("/");
		INFO("____________________________________");
	}

	using Callback = void(*)();

	EMSCRIPTEN_KEEPALIVE
		EM_JS(void, mountPersistentFS, (Callback callback), {
			FS.mkdir('/persistent');
			FS.mount(IDBFS, {}, '/persistent');

			FS.syncfs(true, function(err)
			{
				if (err)
				{
					console.error("syncfs error", err);
				}
				else
				{
					console.log("syncfs complete");
					dynCall('v', callback);
				}
			});
			});

	EMSCRIPTEN_KEEPALIVE
		EM_JS(void, savePersistentFS, (Callback callback), {
			FS.syncfs(false, function(err)
			{
				if (err)
				{
					console.error("Error saving persistent FS:", err);
				}
				else
				{
					console.log("Saved persistent FS to IndexedDB");
					dynCall('v', callback);
				}
			});
			});

	EMSCRIPTEN_KEEPALIVE
		EM_JS(void, clearPersistentFS, (Callback callback), {
			FS.readdir('/persistent').forEach(function(file)
			{
				if (file !== '.' && file !== '..')
				{
					try
					{
						FS.unlink('/persistent/' + file);
					}
					catch (e)
					{
						console.warn("Couldn't delete", file, e);
					}
				}
			});

			FS.syncfs(false, function(err)
			{
				if (err)
				{
					console.error("Error clearing persistent FS:", err);
				}
				else
				{
					console.log("Cleared persistent FS from IndexedDB");
					dynCall('v', callback);
				}
			});
			});
} // extern "C"

// Called from the page (shell_minimal.html) on the first real user gesture, so the splash never depends on SDL/ImGui input focus
extern "C" EMSCRIPTEN_KEEPALIVE void masq_dismiss_splash()
{
	splashDismissRequested = YES;
}

// Called from the page on real user input. ImGui discards ALL mouse/keyboard input every frame while it believes the app
// lost focus (a SDL focus-lost event), and browsers can leave it in that state until a focus event arrives.
extern "C" EMSCRIPTEN_KEEPALIVE void masq_page_focused()
{
	if (ImGui::GetCurrentContext() != nullptr)
	{
		ImGui::GetIO().AddFocusEvent(true);
	}
}

// Browser drops arrive as SDL_EVENT_DROP_FILE with a path in the volatile /tmp/filedrop/... memory folder, which does not
// survive the page reload used to start a game. Copy the file into /persistent (same naming rule as handle_upload_file)
// and RETURN the name(s) to queue.
inline std::vector<std::string> importDroppedFileToPersistent(const char* droppedPath)
{
	std::vector<std::string> result;

	std::ifstream ifs(droppedPath, std::ios::binary);
	if (!ifs)
	{
		INFO("Dropped file not readable: %s", droppedPath); RETURN result;
	}

	std::string name = std::filesystem::path(droppedPath).filename().string();
	std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { RETURN(char)std::tolower(c); });
	std::replace(name.begin(), name.end(), ' ', '_');

	const std::string persistentPath = "/persistent/" + name;
	{
		std::ofstream ofs(persistentPath, std::ios::binary);
		if (!ofs)
		{
			INFO("Could not write dropped file: %s", persistentPath.c_str()); RETURN result;
		}
		ofs << ifs.rdbuf();
	}
	ifs.close();
	std::remove(droppedPath); // free the in-memory copy
	INFO("Dropped file stored: %s", persistentPath.c_str());

	const std::string ext = get_extension(persistentPath.c_str());
	if (strcmp(ext.c_str(), "zip") == 0)
	{
		extract_all_to_persistent_dir(persistentPath.c_str(), result);
	}
	else
	{
		result.push_back(name);
	}

	RETURN result;
}
#endif // __EMSCRIPTEN__
#pragma endregion EMSCRIPTEN

// ---- STB image helpers (desktop only) ------------------
#ifndef __RPI_PICO__
#pragma region STB

// Simple helper function to load an image into an OpenGL texture with common settings
FLAG LoadImageTextureFromMemory(const void* data, size_t data_size, GLuint* out_texture, int* out_width, int* out_height)
{
	int image_width = 0;
	int image_height = 0;

	unsigned char* image_data = stbi_load_from_memory((const unsigned char*)data, (int)data_size, &image_width, &image_height, NULL, 4);
	if (image_data == NULL)
		RETURN false;

	GLuint image_texture;
	GL_CALL(glGenTextures(1, &image_texture));
	GL_CALL(glBindTexture(GL_TEXTURE_2D, image_texture));
	GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR));
	GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
	GL_CALL(glPixelStorei(GL_UNPACK_ROW_LENGTH, 0));
	GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image_width, image_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image_data));
	stbi_image_free(image_data);

	*out_texture = image_texture;
	*out_width = image_width;
	*out_height = image_height;
	RETURN true;
}

// Open and read a file, then forward to LoadImageTextureFromMemory()
FLAG LoadTextureFromFile(const char* file_name, GLuint* out_texture, int* out_width, int* out_height)
{
	SDL_IOStream* f = SDL_IOFromFile(file_name, "rb");
	if (f == nullptr) RETURN false;

	Sint64 file_size = SDL_GetIOSize(f);
	if (file_size <= 0 || file_size > INT_MAX)
	{
		SDL_CloseIO(f);
		RETURN false;
	}

	void* file_data = IM_ALLOC(static_cast<size_t>(file_size));
	if (file_data == nullptr)
	{
		SDL_CloseIO(f);
		RETURN false;
	}

	size_t bytes_read = SDL_ReadIO(f, file_data, static_cast<size_t>(file_size));
	SDL_CloseIO(f);

	if (bytes_read != static_cast<size_t>(file_size))
	{
		IM_FREE(file_data);
		RETURN false;
	}

	FLAG ret = LoadImageTextureFromMemory(file_data, static_cast<size_t>(file_size),
		out_texture, out_width, out_height);

	IM_FREE(file_data);
	RETURN ret;
}

#pragma endregion STB
#endif // !__RPI_PICO__

#pragma endregion GLOBAL_INFRASTRUCTURE_DEFINITION

MASQ_INLINE FLAG isHeadless()
{
	RETURN isMasqHeadless;
}

// --- Camera types (desktop only) -------------
#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
#pragma region CAMERA_HELPERS
static void PrintCameraSpecs(SDL_CameraID camera_id)
{
	SDL_CameraSpec** specs = SDL_GetCameraSupportedFormats(camera_id, NULL);
	if (specs)
	{
		int i;
		DEBUG("Available formats:");
		for (i = 0; specs[i]; ++i)
		{
			const SDL_CameraSpec* s = specs[i];
			const float fps = (s->framerate_denominator != 0)
				? ((float)s->framerate_numerator / s->framerate_denominator)
				: 0.0f;
			DEBUG("    %dx%d %.2f FPS %s", s->width, s->height, fps, SDL_GetPixelFormatName(s->format));
		}
		SDL_free(specs);
	}
}

// Returns YES if a supported spec within max_size was found and written to *spec.
// Returns NO if nothing fit — caller should pass NULL to SDL_OpenCamera in that case,
// not the zeroed *spec, so SDL picks a native format instead of requesting an invalid one.
static FLAG PickCameraSpec(SDL_CameraID camera_id, SDL_CameraSpec* spec)
{
	SDL_CameraSpec** specs = SDL_GetCameraSupportedFormats(camera_id, NULL);
	FLAG found = NO;
	SDL_zerop(spec);
	if (specs)
	{
		int i;

		// FIX: Query the maximum texture size directly from your OpenGL Context instead of SDL_Renderer
		GLint max_size = 2048; // Safe baseline fallback
		glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);

		for (i = 0; specs[i]; ++i)
		{
			const SDL_CameraSpec* s = specs[i];
			if (s->width <= (int)max_size && s->height <= (int)max_size)
			{
				SDL_copyp(spec, s);
				found = YES;
				BREAK;
			}
		}
		SDL_free(specs);
	}
	RETURN found;
}

static void RenderCameraHardwareUI(SDL_Camera* camera)
{
	if (show_camera_hardware_window == NO) RETURN;

	// Use your exact positioning mechanics relative to the core application frame
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float defaultWidth = 640.0f;
	const float defaultHeight = 500.0f;

	// Position the window floating on the right side of your workspace
	ImGui::SetNextWindowPos(
		ImVec2(
			viewport->WorkPos.x + (viewport->WorkSize.x - defaultWidth) - 20.0f,
			viewport->WorkPos.y + 60.0f),
		ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(defaultWidth, defaultHeight), ImGuiCond_FirstUseEver);

	ImGuiWindowFlags winFlags = ImGuiWindowFlags_NoCollapse;

	// Open the standard internal panel frame container
	if (ImGui::Begin("Hardware Camera Feed", &show_camera_hardware_window, winFlags))
	{
		if (camera_gl_texture != 0)
		{
			ImTextureID texture_id = (ImTextureID)(intptr_t)camera_gl_texture;
			ImVec2 available_space = ImGui::GetContentRegionAvail();

			// Draw your video image streaming buffer directly onto the panel
			ImGui::Image(texture_id, available_space);
		}
		else
		{
			ImGui::Text("Awaiting a valid hardware video transmission stream...");
		}
	}
	ImGui::End();
}
#pragma endregion CAMERA_HELPERS
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 

// Scheduler stats window is only built where ImGui exists and the GBA core is enabled
#if MASQ_ENABLE_GBA && !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
#define MASQ_GBA_SCHEDULER_STATS_UI 1
#else
#define MASQ_GBA_SCHEDULER_STATS_UI 0
#endif

#if MASQ_GBA_SCHEDULER_STATS_UI
#pragma region GBA_SCHEDULER_STATS_UI
// Option > Stats > Scheduler
// Reads the counters kept by Scheduler_t and shows live numbers plus a 1-sample-per-second history, so a slow
// degradation (queue growth, event rate growth, drops, handler cost) is visible after minutes of play.
// History is only recorded while the window is open.
static void renderGBASchedulerStatsWindow(GBA_t* gba)
{
	if (gba == nullptr || gba->schedulerStatsWindowOpen == NO)
	{
		RETURN;
	}

	constexpr double GBA_CLOCK_HZ = 16777216.0;
	constexpr int HISTORY_SIZE = 600; // 10 minutes at 1 sample per second

	// ---- Palette: taken from the active theme (see MASQUERADE_THEME) so it stays readable in Light and calm in Phosphor
	const MasqThemeSemantics_t& themeColors = g_masqThemeSemantics;
	const ImVec4 colGood = themeColors.good;
	const ImVec4 colWarn = themeColors.warn;
	const ImVec4 colBad = themeColors.bad;
	const ImVec4 colNeutral = themeColors.neutral;
	const ImVec4 colSpeed = themeColors.series[0];
	const ImVec4 colFps = themeColors.series[1];
	const ImVec4 colEvents = themeColors.series[2];
	const ImVec4 colDepth = themeColors.series[3];
	const ImVec4 colDrops = themeColors.bad;
	const ImVec4 colHandler = themeColors.series[4];
	const ImVec4 colLabel = [&]()
		{
			// Secondary labels: the theme's own text colour pulled 38% toward the window background
			const ImVec4 text = ImGui::GetStyleColorVec4(ImGuiCol_Text);
			const ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
			RETURN ImVec4(text.x + (bg.x - text.x) * 0.38f, text.y + (bg.y - text.y) * 0.38f, text.z + (bg.z - text.z) * 0.38f, 1.0f);
		}();

	// ---- Small formatting helpers --------------------------------------------------
	auto formatCount = [](char* out, size_t size, uint64_t value)
		{
			char raw[32];
			snprintf(raw, sizeof(raw), "%llu", (unsigned long long)value);
			const size_t length = strlen(raw);
			size_t o = 0;
			for (size_t i = 0; i < length && o + 2 < size; i++)
			{
				out[o++] = raw[i];
				const size_t remaining = length - 1 - i;
				if (remaining > 0 && (remaining % 3) == 0)
				{
					out[o++] = ',';
				}
			}
			out[o] = '\0';
		};
	auto formatCompact = [](char* out, size_t size, double value)
		{
			if (value >= 1.0e9)      snprintf(out, size, "%.2f G", value / 1.0e9);
			else if (value >= 1.0e6) snprintf(out, size, "%.2f M", value / 1.0e6);
			else if (value >= 1.0e3) snprintf(out, size, "%.1f k", value / 1.0e3);
			else                     snprintf(out, size, "%.0f", value);
		};
	auto formatNs = [](char* out, size_t size, double ns)
		{
			if (ns >= 1.0e6)      snprintf(out, size, "%.2f ms", ns / 1.0e6);
			else if (ns >= 1.0e3) snprintf(out, size, "%.2f us", ns / 1.0e3);
			else                  snprintf(out, size, "%.0f ns", ns);
		};
	auto subsystemColor = [&themeColors](const char* name) -> ImVec4
		{
			if (strncmp(name, "PPU", 3) == 0)   RETURN themeColors.series[2];
			if (strncmp(name, "APU", 3) == 0)   RETURN themeColors.series[0];
			if (strncmp(name, "IRQ", 3) == 0)   RETURN themeColors.series[3];
			if (strncmp(name, "DMA", 3) == 0)   RETURN themeColors.series[4];
			if (strncmp(name, "TIMER", 5) == 0) RETURN themeColors.series[5];
			RETURN themeColors.neutral;
		};

	// ---- History bookkeeping -------------------------------------------------------
	struct SchedulerHistory_t
	{
		float speedPercent[HISTORY_SIZE];
		float guiFps[HISTORY_SIZE];
		float eventsPerSec[HISTORY_SIZE];
		float queueDepth[HISTORY_SIZE];
		float dropsPerSec[HISTORY_SIZE];
		float handlerMsPerSec[HISTORY_SIZE];
		int      head = 0;
		int      count = 0;
		double   lastTime = 0.0;
		int64_t  lastCycles = 0;
		uint64_t lastEvents = 0;
		uint64_t lastDrops = 0;
		uint64_t lastHandlerNs = 0;
		const void* owner = nullptr;
	};

	static SchedulerHistory_t history;

	Scheduler_t& scheduler = gba->getScheduler();
	const Scheduler_t::Stats_t& stats = scheduler.get_stats();
	const int64_t nowCycles = scheduler.get_current_cycles();
	const double  nowTime = ImGui::GetTime();

	// Counters restart from zero on Reset stats and on a new GBA instance, so deltas are saturated
	auto delta64 = [](uint64_t current, uint64_t last) -> uint64_t { RETURN (current >= last) ? (current - last) : current; };

	if (history.owner != gba)
	{
		history = SchedulerHistory_t();
		history.owner = gba;
		history.lastTime = nowTime;
		history.lastCycles = nowCycles;
		history.lastEvents = stats.eventsFired;
		history.lastDrops = stats.scheduleDropped;
		history.lastHandlerNs = stats.handlerNsTotal;
	}
	else if (nowTime - history.lastTime >= 1.0)
	{
		const double dt = nowTime - history.lastTime;
		const double dCycles = (nowCycles >= history.lastCycles) ? (double)(nowCycles - history.lastCycles) : (double)nowCycles;

		const int i = history.head;
		history.speedPercent[i] = (float)((dCycles / dt) / GBA_CLOCK_HZ * 100.0);
		history.guiFps[i] = ImGui::GetIO().Framerate;
		history.eventsPerSec[i] = (float)((double)delta64(stats.eventsFired, history.lastEvents) / dt);
		history.queueDepth[i] = (float)scheduler.get_pending_count();
		history.dropsPerSec[i] = (float)((double)delta64(stats.scheduleDropped, history.lastDrops) / dt);
		history.handlerMsPerSec[i] = (float)((double)delta64(stats.handlerNsTotal, history.lastHandlerNs) / 1.0e6 / dt);

		history.head = (history.head + 1) % HISTORY_SIZE;
		if (history.count < HISTORY_SIZE) history.count++;

		history.lastTime = nowTime;
		history.lastCycles = nowCycles;
		history.lastEvents = stats.eventsFired;
		history.lastDrops = stats.scheduleDropped;
		history.lastHandlerNs = stats.handlerNsTotal;
	}

	// ---- Window --------------------------------------------------------------------
	ImGui::SetNextWindowSize(ImVec2(860.0f, 780.0f), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Scheduler Stats##GBAScheduler", &gba->schedulerStatsWindowOpen))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 6.0f));

		ImDrawList* drawList = ImGui::GetWindowDrawList();
		const double emulatedSeconds = (double)nowCycles / GBA_CLOCK_HZ;
		const int latest = (history.count > 0) ? ((history.head + HISTORY_SIZE - 1) % HISTORY_SIZE) : 0;
		const uint32_t pending = scheduler.get_pending_count();
		const bool profiling = (scheduler.is_handler_profiling() == YES);

		// ---- Health pill + emulated time -------------------------------------------
		{
			const char* healthText = "SCHEDULER OK";
			ImVec4 healthColor = colGood;
			if (stats.scheduleDropped > 0 || stats.scheduleInvalid > 0)
			{
				healthText = "PROBLEM: events dropped";
				healthColor = colBad;
			}
			else if (stats.lateFires > 0 || (pending * 4) >= (Scheduler_t::MAX_EVENTS * 3))
			{
				healthText = "WARNING: late events or deep queue";
				healthColor = colWarn;
			}

			const ImVec2 textSize = ImGui::CalcTextSize(healthText);
			const ImVec2 p0 = ImGui::GetCursorScreenPos();
			const float padX = 10.0f, padY = 3.0f;
			const ImVec2 p1(p0.x + textSize.x + padX * 2.0f + 14.0f, p0.y + textSize.y + padY * 2.0f);
			const float rounding = (p1.y - p0.y) * 0.5f;
			drawList->AddRectFilled(p0, p1, ImGui::GetColorU32(ImVec4(healthColor.x, healthColor.y, healthColor.z, 0.16f)), rounding);
			drawList->AddRect(p0, p1, ImGui::GetColorU32(ImVec4(healthColor.x, healthColor.y, healthColor.z, 0.70f)), rounding);
			drawList->AddCircleFilled(ImVec2(p0.x + padX + 4.0f, (p0.y + p1.y) * 0.5f), 4.0f, ImGui::GetColorU32(healthColor));
			drawList->AddText(ImVec2(p0.x + padX + 14.0f, p0.y + padY), ImGui::GetColorU32(healthColor), healthText);
			ImGui::Dummy(ImVec2(p1.x - p0.x, p1.y - p0.y));

			char cycles[40];
			formatCount(cycles, sizeof(cycles), (uint64_t)nowCycles);
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(colLabel, "Emulated %.1f s   |   %s cycles", emulatedSeconds, cycles);
		}

		// ---- Toolbar -----------------------------------------------------------------
		{
			bool profilingToggle = profiling;
			if (ImGui::Checkbox("Profile handlers", &profilingToggle))
			{
				scheduler.set_handler_profiling(profilingToggle ? YES : NO);
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Times every handler call (two clock reads per event).\nAvg / Max columns and the handler history only fill while this is on.");
			}
			ImGui::SameLine();
			if (ImGui::Button("Reset stats"))
			{
				scheduler.reset_stats();
			}
		}

		ImGui::Spacing();

		// ---- KPI tiles ---------------------------------------------------------------
		{
			const float spacing = ImGui::GetStyle().ItemSpacing.x;
			const float tileWidth = (ImGui::GetContentRegionAvail().x - spacing * 3.0f) / 4.0f;
			const float bigFont = ImGui::GetFontSize() * 1.9f;
			const float tileHeight = bigFont + ImGui::GetTextLineHeight() * 2.0f + 18.0f;

			auto drawTile = [&](const char* label, const char* value, const char* sub, const ImVec4& accent)
				{
					const ImVec2 p0 = ImGui::GetCursorScreenPos();
					const ImVec2 p1(p0.x + tileWidth, p0.y + tileHeight);
					drawList->AddRectFilled(p0, p1, ImGui::GetColorU32(ImGuiCol_FrameBg), 6.0f);
					drawList->AddLine(ImVec2(p0.x + 8.0f, p1.y - 2.0f), ImVec2(p1.x - 8.0f, p1.y - 2.0f), ImGui::GetColorU32(accent), 3.0f);
					drawList->AddText(ImVec2(p0.x + 10.0f, p0.y + 6.0f), ImGui::GetColorU32(colLabel), label);
					drawList->AddText(ImGui::GetFont(), bigFont, ImVec2(p0.x + 10.0f, p0.y + 6.0f + ImGui::GetTextLineHeight()), ImGui::GetColorU32(accent), value);
					drawList->AddText(ImVec2(p0.x + 10.0f, p1.y - ImGui::GetTextLineHeight() - 7.0f), ImGui::GetColorU32(colLabel), sub);
					ImGui::Dummy(ImVec2(tileWidth, tileHeight));
				};

			const float speed = (history.count > 0) ? history.speedPercent[latest] : 0.0f;
			const float fps = (history.count > 0) ? history.guiFps[latest] : ImGui::GetIO().Framerate;
			const float eventsPerSec = (history.count > 0) ? history.eventsPerSec[latest] : 0.0f;
			char value[48], sub[64];

			if (history.count > 0) snprintf(value, sizeof(value), "%.1f %%", speed); else snprintf(value, sizeof(value), "--");
			drawTile("EMULATION SPEED", value, (speed < 1.0f && history.count > 0) ? "not running / paused" : "last second", (speed < 1.0f) ? colNeutral : ((speed >= 97.0f) ? colGood : ((speed >= 85.0f) ? colWarn : colBad)));
			ImGui::SameLine();

			snprintf(value, sizeof(value), "%.1f", fps);
			drawTile("GUI FPS", value, "ImGui frame rate", (fps >= 55.0f) ? colGood : ((fps >= 30.0f) ? colWarn : colBad));
			ImGui::SameLine();

			char compact[32], average[32];
			formatCompact(compact, sizeof(compact), eventsPerSec);
			formatCompact(average, sizeof(average), (emulatedSeconds > 0.0) ? ((double)stats.eventsFired / emulatedSeconds) : 0.0);
			snprintf(sub, sizeof(sub), "avg %s per emulated s", average);
			drawTile("EVENTS / SECOND", compact, sub, colEvents);
			ImGui::SameLine();

			const float fill = (float)pending / (float)Scheduler_t::MAX_EVENTS;
			snprintf(value, sizeof(value), "%u / %u", pending, Scheduler_t::MAX_EVENTS);
			snprintf(sub, sizeof(sub), "peak %u   dropped %llu", stats.peakDepth, (unsigned long long)stats.scheduleDropped);
			drawTile("QUEUE DEPTH", value, sub, (stats.scheduleDropped > 0) ? colBad : ((fill >= 0.75f) ? colWarn : colDepth));
		}

		ImGui::Spacing();

		// ---- History (1 sample per second) -------------------------------------------
		if (ImGui::CollapsingHeader("History  (1 sample / second, up to 10 minutes)", ImGuiTreeNodeFlags_DefaultOpen))
		{
			const int plotCount = history.count;
			const int plotOffset = (history.count < HISTORY_SIZE) ? 0 : history.head;

			if (plotCount < 2)
			{
				ImGui::TextColored(colLabel, "Collecting samples...");
			}
			else
			{
				// Two plots per row. The height comes from the window height only (never from how much content is
				// above or below), so the plots keep their size and position while the pending-event rows come and go.
				const float lineHeight = ImGui::GetTextLineHeight();
				const float gap = ImGui::GetStyle().ItemSpacing.y;
				const float plotRows = 3.0f;
				float       plotHeight = (ImGui::GetWindowHeight() * 0.30f - plotRows * (lineHeight + 4.0f * gap)) / plotRows;
				plotHeight = (plotHeight < 46.0f) ? 46.0f : ((plotHeight > 130.0f) ? 130.0f : plotHeight);

				auto plot = [&](const char* title, const char* id, const float* values, const char* unit, const ImVec4& colour, float minimumTop)
					{
						float minimum = values[0], maximum = values[0], sum = 0.0f;
						for (int k = 0; k < plotCount; k++)
						{
							minimum = (values[k] < minimum) ? values[k] : minimum;
							maximum = (values[k] > maximum) ? values[k] : maximum;
							sum += values[k];
						}

						ImGui::TextColored(colour, "%s", title);
						ImGui::SameLine();
						ImGui::TextColored(colLabel, "now %.1f%s   min %.1f   avg %.1f   max %.1f", values[latest], unit, minimum, sum / (float)plotCount, maximum);

						const float top = (maximum * 1.15f > minimumTop) ? (maximum * 1.15f) : minimumTop;
						ImGui::PushStyleColor(ImGuiCol_PlotLines, colour);
						ImGui::PlotLines(id, values, plotCount, plotOffset, nullptr, 0.0f, top, ImVec2(-FLT_MIN, plotHeight));
						ImGui::PopStyleColor();
					};

				if (ImGui::BeginTable("sched_history", 2, ImGuiTableFlags_SizingStretchSame))
				{
					ImGui::TableNextColumn(); plot("Emulation speed", "##hist_speed", history.speedPercent, " %", colSpeed, 110.0f);
					ImGui::TableNextColumn(); plot("GUI FPS", "##hist_fps", history.guiFps, "", colFps, 65.0f);
					ImGui::TableNextColumn(); plot("Events fired / s", "##hist_events", history.eventsPerSec, "", colEvents, 1.0f);
					ImGui::TableNextColumn(); plot("Queue depth", "##hist_depth", history.queueDepth, "", colDepth, (float)Scheduler_t::MAX_EVENTS);
					ImGui::TableNextColumn(); plot("Dropped / s", "##hist_drops", history.dropsPerSec, "", colDrops, 1.0f);
					if (profiling)
					{
						ImGui::TableNextColumn(); plot("Handler time (ms / s)", "##hist_handler", history.handlerMsPerSec, " ms", colHandler, 1.0f);
					}
					ImGui::EndTable();
				}
			}
		}

		// ---- Throughput and cost -----------------------------------------------------
		if (ImGui::CollapsingHeader("Throughput and cost", ImGuiTreeNodeFlags_DefaultOpen))
		{
			if (ImGui::BeginTable("sched_throughput", 4, ImGuiTableFlags_SizingStretchProp))
			{
				ImGui::TableSetupColumn("##l1", ImGuiTableColumnFlags_WidthStretch, 1.3f);
				ImGui::TableSetupColumn("##v1", ImGuiTableColumnFlags_WidthStretch, 1.7f);
				ImGui::TableSetupColumn("##l2", ImGuiTableColumnFlags_WidthStretch, 1.6f);
				ImGui::TableSetupColumn("##v2", ImGuiTableColumnFlags_WidthStretch, 1.4f);

				char a[40], b[40], c[40], d[96];

				const double avgDepth = (stats.eventsFired > 0) ? ((double)stats.depthSumAtFire / (double)stats.eventsFired) : 0.0;
				const double insertAvg = (stats.scheduleCalls > 0) ? ((double)stats.insertShifts / (double)stats.scheduleCalls) : 0.0;
				const double removeAvg = (stats.eventsFired > 0) ? ((double)stats.removeShifts / (double)stats.eventsFired) : 0.0;
				const double findAvg = ((stats.scheduleCalls + stats.cancelCalls) > 0)
					? ((double)stats.findScanSteps / (double)(stats.scheduleCalls + stats.cancelCalls)) : 0.0;

				// Row: Events fired | process_due_events() calls
				formatCount(a, sizeof(a), stats.eventsFired);
				formatCount(b, sizeof(b), stats.processDueCalls);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "Events fired");
				ImGui::TableSetColumnIndex(1); ImGui::TextColored(colEvents, "%s", a);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "process_due_events() calls");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%s", b);

				// Row: schedule() | cancel() / misses
				formatCount(a, sizeof(a), stats.scheduleCalls);
				formatCount(b, sizeof(b), stats.cancelCalls);
				formatCount(c, sizeof(c), stats.cancelMisses);
				snprintf(d, sizeof(d), "%s / %s", b, c);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "schedule()");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%s", a);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "cancel() / misses");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%s", d);

				// Row: reschedule() | ignored duplicates
				formatCount(a, sizeof(a), stats.rescheduleCalls);
				formatCount(b, sizeof(b), stats.scheduleDuplicates);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "reschedule()");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%s", a);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "ignored duplicates");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%s", b);

				// Row: Avg depth at fire | most events in one call
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "Avg depth at fire");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f", avgDepth);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "most events in one call");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%u", stats.maxDueInOneCall);

				// Row: Late fires | worst lateness
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "Late fires");
				ImGui::TableSetColumnIndex(1); ImGui::TextColored((stats.lateFires > 0) ? colWarn : colGood, "%llu", (unsigned long long)stats.lateFires);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "worst lateness");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%lld cycles", (long long)stats.maxLateness);

				// Row: element moves | find_event steps
				snprintf(d, sizeof(d), "%.2f per insert   %.2f per fire", insertAvg, removeAvg);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "Element moves");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%s", d);
				ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "find_event() steps");
				ImGui::TableSetColumnIndex(3); ImGui::Text("%.2f per call", findAvg);

				// Row: handler cost (only once something was timed)
				if (profiling && stats.profiledFiresTotal > 0)
				{
					formatNs(a, sizeof(a), (double)stats.handlerNsTotal / (double)stats.profiledFiresTotal);
					snprintf(b, sizeof(b), "%.1f ms", (double)stats.handlerNsTotal / 1.0e6);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "Handler cost");
					ImGui::TableSetColumnIndex(1); ImGui::TextColored(colHandler, "%s per timed event", a);
					ImGui::TableSetColumnIndex(2); ImGui::TextColored(colLabel, "handler time in total");
					ImGui::TableSetColumnIndex(3); ImGui::Text("%s", b);
				}

				ImGui::EndTable();
			}
		}

		// ---- Per event type ----------------------------------------------------------
		if (ImGui::CollapsingHeader("Per event type", ImGuiTreeNodeFlags_DefaultOpen))
		{
			const ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
			if (ImGui::BeginTable("sched_types", 12, tableFlags))
			{
				const char* headers[12] = { "Event", "Prio", "Scheduled", "Fired", "Share", "Dup", "Dropped", "Cancel", "Late", "Max late", "Avg", "Max" };
				const float weights[12] = { 3.2f, 0.6f, 1.5f, 1.5f, 1.9f, 0.7f, 1.0f, 0.9f, 0.8f, 1.1f, 1.1f, 1.2f };
				for (int col = 0; col < 12; col++) ImGui::TableSetupColumn(headers[col], ImGuiTableColumnFlags_WidthStretch, weights[col]);
				ImGui::TableHeadersRow();

				for (uint32_t t = 0; t < scheduler.get_event_type_count(); t++)
				{
					const Scheduler_t::TypeStats_t& ts = stats.type[t];
					const char* name = GBA_t::getSchedulerEventName((EventId)t);
					const ImVec4 tint = subsystemColor(name);
					const float share = (stats.eventsFired > 0) ? ((float)ts.fired / (float)stats.eventsFired) : 0.0f;
					char text[48];

					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);  ImGui::TextColored(tint, "%s", name);
					ImGui::TableSetColumnIndex(1);  ImGui::TextColored(colLabel, "%u", (unsigned)scheduler.get_event_priority((EventId)t));
					ImGui::TableSetColumnIndex(2);  formatCount(text, sizeof(text), ts.scheduled); ImGui::TextUnformatted(text);
					ImGui::TableSetColumnIndex(3);  formatCount(text, sizeof(text), ts.fired);     ImGui::TextUnformatted(text);

					ImGui::TableSetColumnIndex(4);
					snprintf(text, sizeof(text), "%.1f%%", share * 100.0f);
					ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(tint.x, tint.y, tint.z, 0.55f));
					ImGui::ProgressBar(share, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight()), text);
					ImGui::PopStyleColor();

					ImGui::TableSetColumnIndex(5);  ImGui::Text("%llu", (unsigned long long)ts.duplicates);
					ImGui::TableSetColumnIndex(6);
					if (ts.dropped > 0) ImGui::TextColored(colBad, "%llu", (unsigned long long)ts.dropped);
					else                ImGui::TextColored(colLabel, "0");
					ImGui::TableSetColumnIndex(7);  ImGui::Text("%llu", (unsigned long long)ts.cancelled);
					ImGui::TableSetColumnIndex(8);
					if (ts.lateFires > 0) ImGui::TextColored(colWarn, "%llu", (unsigned long long)ts.lateFires);
					else                  ImGui::TextColored(colLabel, "0");
					ImGui::TableSetColumnIndex(9);  ImGui::Text("%lld", (long long)ts.maxLateness);

					ImGui::TableSetColumnIndex(10);
					if (ts.profiledFires > 0)
					{
						const double avgNs = (double)ts.handlerNs / (double)ts.profiledFires;
						formatNs(text, sizeof(text), avgNs);
						ImGui::TextColored((avgNs >= 2000.0) ? colWarn : colNeutral, "%s", text);
					}
					else
					{
						ImGui::TextColored(colLabel, "-");
					}
					ImGui::TableSetColumnIndex(11);
					if (ts.profiledFires > 0)
					{
						formatNs(text, sizeof(text), (double)ts.maxHandlerNs);
						ImGui::TextUnformatted(text);
					}
					else
					{
						ImGui::TextColored(colLabel, "-");
					}
				}
				ImGui::EndTable();
			}
			if (!profiling)
			{
				ImGui::TextColored(colLabel, "Avg / Max are only collected while Profile handlers is ticked. They average over the timed calls only.");
			}
		}

		// ---- Pending queue contents --------------------------------------------------
		if (ImGui::CollapsingHeader("Pending events right now", ImGuiTreeNodeFlags_DefaultOpen))
		{
			const ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
			if (ImGui::BeginTable("sched_pending", 6, tableFlags))
			{
				ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthStretch, 0.5f);
				ImGui::TableSetupColumn("Event", ImGuiTableColumnFlags_WidthStretch, 3.0f);
				ImGui::TableSetupColumn("Context", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("Timestamp", ImGuiTableColumnFlags_WidthStretch, 2.0f);
				ImGui::TableSetupColumn("In (cycles)", ImGuiTableColumnFlags_WidthStretch, 1.5f);
				ImGui::TableSetupColumn("In (emulated ms)", ImGuiTableColumnFlags_WidthStretch, 1.5f);
				ImGui::TableHeadersRow();

				for (uint32_t i = 0; i < pending; i++)
				{
					const ScheduledEvent_t& e = scheduler.get_pending(i);
					const char* name = GBA_t::getSchedulerEventName(e.id);
					const int64_t inCycles = e.timestamp - nowCycles;
					const bool overdue = (inCycles < 0);

					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0); ImGui::TextColored(colLabel, "%u", i);
					ImGui::TableSetColumnIndex(1); ImGui::TextColored(overdue ? colBad : subsystemColor(name), "%s", name);
					ImGui::TableSetColumnIndex(2); ImGui::Text("%d", e.context);
					ImGui::TableSetColumnIndex(3); ImGui::Text("%lld", (long long)e.timestamp);
					ImGui::TableSetColumnIndex(4);
					if (overdue) ImGui::TextColored(colBad, "%lld", (long long)inCycles);
					else         ImGui::Text("%lld", (long long)inCycles);
					ImGui::TableSetColumnIndex(5); ImGui::Text("%.3f", (double)inCycles / GBA_CLOCK_HZ * 1000.0);
				}
				ImGui::EndTable();
			}
			ImGui::TextColored(colLabel, "Red = already overdue. A timer with a large prescaler can legitimately be seconds away.");
		}

		ImGui::PopStyleVar(2);
	}
	ImGui::End();
}
#pragma endregion GBA_SCHEDULER_STATS_UI
#endif // MASQ_GBA_SCHEDULER_STATS_UI

#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__)
#pragma region NETWORK_HELPERS
FLAG abstractEmulationLinkSession_t::connect(const char* hostAddress, uint16_t port)
{
	connectionState = LinkConnectionState::CONNECTING;

	lastError.clear();

	NET_Address* address = NET_ResolveHostname(hostAddress);
	if (address == nullptr)
	{
		lastError = "Failed to resolve host: ";
		lastError += hostAddress;

		INFO("LinkSession: failed to resolve %s", hostAddress);
		connectionState = LinkConnectionState::DISCONNECTED;
		RETURN FAILURE;
	}

	// One-time blocking wait, acceptable here (see class comment) --
	// this is a user clicking "Connect," not a per-frame call.
	NET_WaitUntilResolved(address, 2000);

	socket = NET_CreateClient(address, port, 0);
	NET_UnrefAddress(address);

	if (socket == nullptr)
	{
		lastError = SDL_GetError();

		INFO("LinkSession: NET_CreateClient failed: %s", SDL_GetError());
		connectionState = LinkConnectionState::DISCONNECTED;
		RETURN FAILURE;
	}

	if (!NET_WaitUntilConnected(socket, 2000))
	{
		lastError = "Connection timed out";

		INFO("LinkSession: connection to %s:%u timed out", hostAddress, port);
		NET_DestroyStreamSocket(socket);
		socket = nullptr;
		connectionState = LinkConnectionState::DISCONNECTED;
		RETURN FAILURE;
	}

	connectionState = LinkConnectionState::CONNECTED;

	LinkMessage_t hello{};
	hello.type = LinkMsg::CLIENT_HELLO;
	hello.slotID = ZERO; // not yet assigned
	hello.serialByte = ZERO;
	hello.sequence = txSequenceCounter++;

	NET_WriteToStreamSocket(socket, &hello, sizeof(hello));

	RETURN SUCCESS;
}

void abstractEmulationLinkSession_t::disconnect()
{
	if (socket != nullptr)
	{
		NET_DestroyStreamSocket(socket);
		socket = nullptr;
	}

	connectionState = LinkConnectionState::DISCONNECTED;
	assignedSlot = ZERO;
	peerCount = ZERO;
	rxAccumulator.clear();
	transferPending = NO;
	hasReply = NO;
	pendingSlaveBytes.clear();
	hasUnclaimedTestPacket = NO;
	lastReceivedTestPacket = ZERO;
	lastError.clear();
}

void abstractEmulationLinkSession_t::update()
{
	if (socket == nullptr)
	{
		RETURN;
	}

	// Self-throttled: callers may invoke this far more often than any
	// real socket read is useful -- see the member comment on
	// lastNetworkPollMs. Safe to call from multiple independent places
	// (serialTick(), the ImGui frame loop) at once; whichever calls it
	// first in a given ~1ms window does the real work, the rest are
	// cheap early-returns.
	uint64_t nowMs = SDL_GetTicks();
	if (nowMs - lastNetworkPollMs < NETWORK_POLL_INTERVAL_MS)
	{
		RETURN;
	}
	lastNetworkPollMs = nowMs;

	// Non-blocking: read whatever's available right now, however much
	// (or little) that is.
	BYTE readScratch[256];
	int bytesRead = NET_ReadFromStreamSocket(socket, readScratch, sizeof(readScratch));

	if (bytesRead > 0)
	{
		rxAccumulator.insert(rxAccumulator.end(), readScratch, readScratch + bytesRead);
		processAccumulatedMessages();
	}
	else if (bytesRead < 0)
	{
		INFO("LinkSession: read error, disconnecting: %s", SDL_GetError());
		disconnect();
	}
	// bytesRead == 0: nothing available right now, nothing to do.
}

void abstractEmulationLinkSession_t::setLocalReplyByte(BYTE replyByte)
{
	localReplyByte = replyByte;
}

void abstractEmulationLinkSession_t::processAccumulatedMessages()
{
	// Loop in case multiple full messages arrived in a single read.
	while (rxAccumulator.size() >= sizeof(LinkMessage_t))
	{
		LinkMessage_t message;
		memcpy(&message, rxAccumulator.data(), sizeof(LinkMessage_t));

		handleMessage(message);

		rxAccumulator.erase(rxAccumulator.begin(), rxAccumulator.begin() + sizeof(LinkMessage_t));
	}
}

void abstractEmulationLinkSession_t::handleMessage(const LinkMessage_t& message)
{
	switch (message.type)
	{
	case LinkMsg::SERVER_ASSIGN_SLOT:
	{
		assignedSlot = message.slotID;
		connectionState = LinkConnectionState::LINK_READY;
		INFO("[%llu] LinkSession: assigned slot %u", (unsigned long long)SDL_GetTicks(), assignedSlot);
		BREAK;
	}
	case LinkMsg::SERIAL_BYTE_REQUEST:
	{
		if (message.channel == LinkChannel::ADAPTER)
		{
			// Leader<->follower adapter traffic. Does NOT go through
			// pendingSlaveBytes -- that queue belongs exclusively to
			// tickSerialLinkAsSlave(), which services the LOCAL GB core's
			// own direct-link exchange. Nothing about a follower's raw
			// byte here should ever reach that path, or the leader's own
			// game ROM would receive a peer's adapter byte as if it were
			// its own serial partner's reply -- exactly the corruption
			// you flagged. Reply-sending and queuing are TODO, owned by
			// the (not yet built) adapter module, not this generic layer.
			// TODO: hand off to the adapter module once it exists:
			//   adapterModule.onFollowerByteReceived(message.slotID, message.serialByte);
			BREAK;
		}

		// The peer is acting as master for this exchange -- reply
		// IMMEDIATELY, with whatever localReplyByte currently holds
		// (see setLocalReplyByte()), regardless of our own local
		// CLOCK_SELECT/TRANSFER_ENABLE state. This is what breaks the
		// deadlock: we must not wait for our own local slave branch to
		// get around to answering.
		if (socket != nullptr)
		{
			LinkMessage_t reply{};
			reply.type = LinkMsg::SERIAL_BYTE_REPLY;
			reply.slotID = assignedSlot;
			reply.serialByte = localReplyByte;
			reply.sequence = message.sequence; // echo their sequence back, not ours
			NET_WriteToStreamSocket(socket, &reply, sizeof(reply));
		}

		// Queue the byte THEY sent -- that's what our local SB receives,
		// same as real hardware (master's outgoing byte = slave's
		// incoming byte). tickSerialLinkAsSlave() picks this up.
		pendingSlaveBytes.push_back(message.serialByte);
		BREAK;
	}
	case LinkMsg::SERIAL_BYTE_REPLY:
	{
		if (message.channel == LinkChannel::ADAPTER)
		{
			// A follower receiving the leader's adapter-computed reply.
			// Deliberately NOT touching hasReply/transferPending/replyByte
			// -- those belong to THIS instance's own direct-link master
			// role, if it has one. Mixing the two would let an adapter
			// reply get misread as the answer to an unrelated direct-link
			// request this same instance happened to have in flight.
			// TODO: hand off to the follower-side adapter plumbing once built:
			//   adapterModule.onLeaderReplyReceived(message.serialByte);
			BREAK;
		}

		// Only accept as OUR reply if we actually have a request
		// outstanding AND this reply's sequence matches it. Without
		// this check, a request WE received (and are about to answer
		// as slave) could get misread as the answer to our OWN
		// pending request -- that mix-up was the master/master race.
		if (transferPending == YES && message.sequence == pendingSequence)
		{
			replyByte = message.serialByte;
			hasReply = YES;
		}
		BREAK;
	}
	case LinkMsg::TEST_PACKET:
	{
		lastReceivedTestPacket = message.serialByte;
		hasUnclaimedTestPacket = YES;
		BREAK;
	}
	case LinkMsg::SERVER_ROSTER:
	{
		connectedSlotBitmask = message.connectedSlotBitmask;
		BREAK;
	}
	case LinkMsg::CLIENT_HELLO:
	case LinkMsg::HEARTBEAT:
	default:
		// TODO: fill in once the packet layer/server side is designed --
		// not needed for the serial-byte path to work end to end.
		BREAK;
	}
}

FLAG abstractEmulationLinkSession_t::beginByteTransfer(BYTE byteToSend, LinkChannel channel)
{
	if (socket == nullptr || connectionState != LinkConnectionState::LINK_READY)
	{
		RETURN FAILURE;
	}

	if (transferPending == YES)
	{
		WARN("beginByteTransfer REFUSED (already pending, seq=%u) -- byte=0x%02X DROPPED", pendingSequence, byteToSend);
		RETURN FAILURE;
	}

	LinkMessage_t message{};
	message.type = LinkMsg::SERIAL_BYTE_REQUEST;
	message.slotID = assignedSlot;
	message.serialByte = byteToSend;
	message.sequence = txSequenceCounter++;
	message.channel = channel;

	pendingSequence = message.sequence;
	transferPending = YES;
	hasReply = NO;

	NET_WriteToStreamSocket(socket, &message, sizeof(message));

	RETURN SUCCESS;
}

LinkConnectionState abstractEmulationLinkSession_t::getConnectionState() const
{
	RETURN connectionState;
}

uint32_t abstractEmulationLinkSession_t::getAssignedSlot() const
{
	RETURN assignedSlot;
}

uint32_t abstractEmulationLinkSession_t::getPeerCount() const
{
	RETURN peerCount;
}

FLAG abstractEmulationLinkSession_t::isTransferPending() const
{
	RETURN transferPending;
}

FLAG abstractEmulationLinkSession_t::hasReceivedByte() const
{
	RETURN hasReply;
}

BYTE abstractEmulationLinkSession_t::getLastReceivedByte() const
{
	RETURN replyByte;
}

void abstractEmulationLinkSession_t::clearUnclaimedReceivedByte()
{
	hasReply = NO;
}

void abstractEmulationLinkSession_t::clearTransferPending()
{
	transferPending = NO;
}

NET_StreamSocket* abstractEmulationLinkSession_t::getSocket() const
{
	RETURN socket;
}

FLAG abstractEmulationLinkSession_t::hasPendingSlaveByte() const
{
	RETURN !pendingSlaveBytes.empty();
}

BYTE abstractEmulationLinkSession_t::popPendingSlaveByte()
{
	BYTE byteReceived = pendingSlaveBytes.front();
	pendingSlaveBytes.pop_front();
	RETURN byteReceived;
}

FLAG abstractEmulationLinkSession_t::isFourPlayerAdapterActive() const
{
	FLAG slot0Present = (connectedSlotBitmask & 0x1u) ? YES : NO;

	uint32_t connectedCount = ZERO;
	for (uint32_t bit = 0; bit < 32; bit++)
	{
		if (connectedSlotBitmask & (1u << bit))
		{
			connectedCount++;
		}
	}

	RETURN (slot0Present == YES && connectedCount >= 3) ? YES : NO;
}

FLAG abstractEmulationLinkSession_t::isAdapterLeader() const
{
	RETURN (isFourPlayerAdapterActive() == YES && assignedSlot == ZERO) ? YES : NO;
}

// Testing utility to simulate a received serial byte without network traffic.
FLAG abstractEmulationLinkSession_t::sendTestPacket(BYTE byteToSend)
{
	if (socket == nullptr || connectionState != LinkConnectionState::LINK_READY)
	{
		lastError = "Not connected or link is not ready";
		RETURN FAILURE;
	}

	LinkMessage_t message{};
	message.type = LinkMsg::TEST_PACKET;
	message.slotID = assignedSlot;
	message.serialByte = byteToSend;
	message.sequence = txSequenceCounter++;

	if (NET_WriteToStreamSocket(socket, &message, sizeof(message)) == NO)
	{
		lastError = SDL_GetError();
		RETURN FAILURE;
	}

	RETURN SUCCESS;
}

FLAG abstractEmulationLinkSession_t::hasReceivedTestPacket() const
{
	RETURN hasUnclaimedTestPacket;
}

BYTE abstractEmulationLinkSession_t::getLastReceivedTestPacket() const
{
	RETURN lastReceivedTestPacket;
}

void abstractEmulationLinkSession_t::clearReceivedTestPacket()
{
	hasUnclaimedTestPacket = NO;
}

const char* abstractEmulationLinkSession_t::getLastError() const
{
	RETURN lastError.c_str();
}

void abstractEmulationLinkSession_t::clearLastError()
{
	lastError.clear();
}
#pragma endregion NETWORK_HELPERS
#endif

// =========================================================
// CORE — Emulation_t class
// =========================================================
#pragma region CORE

class Emulation_t
{
	// ---- ROM / file-dialog filter declarations ---------------
	// Emscripten uses plain string constants; desktop uses NFD
	// filter structs; Pico needs neither (ROM is compiled-in).
public:

#ifdef __EMSCRIPTEN__
	char const* bootromfilters = ".bin,.BIN";
    char const* golfilters = ".gol,.GOL";
    char const* chip8filters = ".ch8,.CH8,.c8,.C8,.c48,.C48,.sc8,.SC8,.xo8,.XO8";
    char const* spaceInvadersFilter = ".e,.f,.g,.h,.zip";
    char const* pacmanFilter = ".1m,.3m,.4a,.5e,.5f,.6e,.6f,.6h,.6j,.7f,.zip";
    char const* nesFilter = ".nes,.NES";
    char const* gbGbcFilter = ".gb,.gbc,.GB,.GBC";
    char const* gbaFilter = ".gba,.GBA";

#elif defined(__ANDROID__)
	SDL_DialogFileFilter bootromfilters[1]        = { { "Boot ROM",															"bin,BIN"                        } };
	SDL_DialogFileFilter golfilters[1]            = { { "Game Of Life States",												"gol,GOL"                        } };
	SDL_DialogFileFilter chip8filters[1]          = { { "Chip8 Family",														"ch8,CH8,c8,C8,c48,C48,sc8,SC8,xo8,XO8"  } };
	SDL_DialogFileFilter spaceInvadersFilter[1]   = { { "SpaceInvaders ROMs",												"e,f,g,h,zip,ZIP"                } };
	SDL_DialogFileFilter spaceInvadersAudioFilter[1] = { { "SpaceInvaders Audio",											"wav,WAV"                        } };
	SDL_DialogFileFilter pacmanFilter[1]          = { { "Pacman/MsPacman ROMs",												"1m,3m,4a,5e,5f,6e,6f,6h,6j,7f,zip" } };
	SDL_DialogFileFilter nesFilter[1]             = { { "NES ROMs",															"nes,NES"                        } };
	SDL_DialogFileFilter gbGbcFilter[1]           = { { "GB/GBC ROMs",														"gb,gbc,GB,GBC"                  } };
	SDL_DialogFileFilter gbaFilter[1]             = { { "GBA ROMs",															"gba,GBA"                        } };

#elif !defined(__RPI_PICO__) // native desktop (NFD)
	nfdu8filteritem_t bootromfilters[1]       = { { "Boot ROM",																"bin,BIN"                        } };
    nfdu8filteritem_t golfilters[1]           = { { "Game Of Life States",													"gol,GOL"                        } };
    nfdu8filteritem_t chip8filters[1]         = { { "Chip8 Family",															"ch8,CH8,c8,C8,c48,C48,sc8,SC8,xo8,XO8" } };
    nfdu8filteritem_t spaceInvadersFilter[1]  = { { "SpaceInvaders ROMs",													"e,f,g,h"                        } };
    nfdu8filteritem_t spaceInvadersAudioFilter[1] = { { "SpaceInvaders Audio",												"wav,WAV"                        } };
    nfdu8filteritem_t pacmanFilter[1]         = { { "Pacman/MsPacman ROMs",													"1m,3m,4a,5e,5f,6e,6f,6h,6j,7f" } };
    nfdu8filteritem_t nesFilter[1]            = { { "NES ROMs",																"nes,NES"                        } };
    nfdu8filteritem_t gbGbcFilter[1]          = { { "GB/GBC ROMs",															"gb,gbc,GB,GBC"                  } };
    nfdu8filteritem_t gbaFilter[1]            = { { "GBA ROMs",																"gba,GBA"                        } };
#endif // ROM filter declarations

private:

	std::string appName = "Masquerade Emulator";

	abstractEmulation_t* current_instance = nullptr;

	float    myFPS = (float)DEFAULT_FPS;
	FLAG     bPostComplete = NO;
	FLAG     bEmulationRun = NO;
	uint32_t currentFrame = ZERO;
	uint64_t current1hzFrame = ZERO;

private:

	CheatEngine_t* ceMAS;

private:

	KeyBindings keyBindings;

#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
private:

	NetworkUIState_t networkUI;
#endif // !__EMSCRIPTEN__

	// ---- Constructor / Destructor ---------------------------
public:

	Emulation_t(abstractEmulation_t* toEmulate, MasqConfig_t& config, CheatEngine_t* ce = nullptr)
	{
		bPostComplete = false;

		if (toEmulate == nullptr)
		{
			INFO("unsupported rom");
#ifndef __RPI_PICO__
			throw std::runtime_error("unsupported rom");
#else	// !__RPI_PICO__
			panic("unsupported rom");
#endif
		}
#ifndef __RPI_PICO__
		else
		{
			current_instance = toEmulate;

			std::stringstream stream;
			stream << std::fixed << std::setprecision(4) << current_instance->getVersion();
			std::string version = stream.str();

			appName = "Masquerade Emulator | v" + version
				+ std::string(" | ") + std::string(current_instance->getEmulatorName())
				+ std::string(" | ");
		}

		this->ceMAS = ce;
#else
		current_instance = toEmulate;

		MASQ_UNUSED(config);
		MASQ_UNUSED(ce);
#endif	// !__RPI_PICO__
	}

	~Emulation_t() 
	{
		;
	}

	// ---- Emulation helpers ----------------------------------
private:

	// loadConfig reads settings from the config store.
	// On Pico every call-site returns its baked-in default,
	// so we skip the whole function body.
	void loadConfig()
	{
#ifndef __RPI_PICO__
		if (bPostComplete == false || (isCLI() == YES || ImGui::IsKeyPressed(ImGuiKey_Home)))
		{
			debugConfig._DEBUG_FPS = to_bool(config.get<std::string>("debug._DEBUG_FPS", debugConfig._DEBUG_FPS ? "true" : "false"));
			debugConfig._DEBUG_MEMORY = to_bool(config.get<std::string>("debug._DEBUG_MEMORY", debugConfig._DEBUG_MEMORY ? "true" : "false"));
			debugConfig._DEBUG_REGISTERS = to_bool(config.get<std::string>("debug._DEBUG_REGISTERS", debugConfig._DEBUG_REGISTERS ? "true" : "false"));

			if (bPostComplete == false)
			{
				debugConfig._DEBUG_PROFILER = to_bool(config.get<std::string>("debug._DEBUG_PROFILER", debugConfig._DEBUG_PROFILER ? "true" : "false"));
				_ENABLE_AUDIO = to_bool(config.get<std::string>("mods._ENABLE_AUDIO", _ENABLE_AUDIO ? "true" : "false"));
				_MUTE_AUDIO = to_bool(config.get<std::string>("mods._MUTE_AUDIO", _MUTE_AUDIO ? "true" : "false"));

				if (_MUTE_AUDIO == YES)
				{
					INFO("AUDIO is by default MUTED");
					INFO("Press M to toggle between MUTE/UNMUTE");
				}

				_ENABLE_FRAME_LIMIT = to_bool(config.get<std::string>("mods._ENABLE_FRAME_LIMIT", _ENABLE_FRAME_LIMIT ? "true" : "false"));
				_ENABLE_QUICK_SAVE = to_bool(config.get<std::string>("mods._ENABLE_QUICK_SAVE", _ENABLE_QUICK_SAVE ? "true" : "false"));
				_ENABLE_BESS_FORMAT = to_bool(config.get<std::string>("mods._ENABLE_BESS_FORMAT", _ENABLE_BESS_FORMAT ? "true" : "false"));

				_ENABLE_REWIND = to_bool(config.get<std::string>("mods._ENABLE_REWIND", _ENABLE_REWIND ? "true" : "false"));
				if (_ENABLE_REWIND == YES)
					_REWIND_BUFFER_SIZE = config.get<std::uint32_t>("mods._REWIND_BUFFER_SIZE", _REWIND_BUFFER_SIZE);

				_ENABLE_ACCURATE_INPUT_SAMPLING = to_bool(config.get<std::string>("mods._ENABLE_ACCURATE_INPUT_SAMPLING", _ENABLE_ACCURATE_INPUT_SAMPLING ? "true" : "false"));
			}
		}
#endif // !__RPI_PICO__
	}

	void displayPGEBasedFPS(float fElapsedTime, uint8_t level)
	{
		FLAG     initializationState[FPS_SLOTS] = { CLEAR };
		uint32_t frames[FPS_SLOTS] = { RESET };
		float    accumulator[FPS_SLOTS] = { RESET };

		if (debugConfig._DEBUG_FPS == true)
		{
			if (initializationState[level] == false)
			{
				accumulator[level] = fElapsedTime;
				initializationState[level] = true;
			}
			++frames[level];
			accumulator[level] += fElapsedTime;
			if (accumulator[level] > 1.0f)
			{
				INFO("PGE FPS level %u : %u", level, frames[level]);
				frames[level] = 0;
				accumulator[level] = 0.0f;
			}
		}
	}

	// ---- Core run loop --------------------------------------
private:

	FLAG run()
	{
		FLAG status = SUCCESS;
		status = onEveryMasqueradeFrame();
		RETURN status;
	}

	FLAG onEveryMasqueradeFrame()
	{
		FLAG status = SUCCESS;
		status &= runEmulationSequence();

		if (isCLI() == NO && isHeadless() == NO)
		{
			// ---- Rewind --------------------------------------------
			if (_ENABLE_REWIND == YES)
			{
				current_instance->fillGamePlayStack();

#ifndef __RPI_PICO__
				if (ImGui::IsKeyDown(ImGuiKey_R))
					current_instance->rewindGamePlay();
#else
				// TODO: wire Pico physical button → rewindGamePlay()
#endif
			}

			// ---- Quick save / load (F1-F12) ------------------------
			if (_ENABLE_QUICK_SAVE == YES)
			{
#ifndef __RPI_PICO__
				if (ImGui::IsKeyDown(ImGuiKey_LeftShift) && ImGui::IsKeyDown(ImGuiKey_Tab) == false)
				{
					for (uint16_t ii = ((uint16_t)ImGuiKey_F1); ii <= ((uint16_t)ImGuiKey_F12); ii++)
						if (ImGui::IsKeyPressed((ImGuiKey)ii))
							current_instance->saveState((ii - ((uint16_t)ImGuiKey_F1)));
				}

				if (ImGui::IsKeyDown(ImGuiKey_LeftShift) == false && ImGui::IsKeyDown(ImGuiKey_Tab) == false)
				{
					for (uint16_t ii = ((uint16_t)ImGuiKey_F1); ii <= ((uint16_t)ImGuiKey_F12); ii++)
						if (ImGui::IsKeyPressed((ImGuiKey)ii))
							current_instance->loadState((ii - ((uint16_t)ImGuiKey_F1)));
				}
#else
				// TODO: wire Pico physical buttons → saveState / loadState
#endif
			}
		}

		RETURN status;
	}

	FLAG runEmulationSequence()
	{
		FLAG status = SUCCESS;
		status &= atFixedFPS();
		RETURN status;
	}

	FLAG atFixedFPS()
	{
		FLAG status = SUCCESS;
		switch (current_instance->getEmulationID())
		{
		case EMULATION_ID::DEFAULT_ID:
		case EMULATION_ID::GAME_OF_LIFE_ID:
		case EMULATION_ID::CHIP8_ID:
		case EMULATION_ID::SPACE_INVADERS_ID:
		case EMULATION_ID::PACMAN_ID:
		case EMULATION_ID::NES_ID:
		case EMULATION_ID::GB_GBC_ID:
		case EMULATION_ID::GBA_ID:
		case EMULATION_ID::DS_ID:
		{
			atFPSHz();
			at1Hz();
			BREAK;
		}
		default:
		{
			status = false;
			BREAK;
		}
		}
		RETURN status;
	}

	FLAG atFPSHz()
	{
		FLAG status = SUCCESS;
		++currentFrame;
		status &= runEmulationCore();
		RETURN status;
	}

	FLAG at1Hz()
	{
		FLAG status = SUCCESS;
		++current1hzFrame;

		if (current1hzFrame >= current_instance->getEmulationFPS())
		{
			current1hzFrame = RESET;
		}
		RETURN status;
	}

private:

	FLAG runEmulationCore()
	{
		FLAG status = SUCCESS;
		FLAG stopLoopingForThisFrame = NO;

		while (stopLoopingForThisFrame == NO)
			stopLoopingForThisFrame = current_instance->runEmulationLoopAtFixedRate(currentFrame);

		status = current_instance->runEmulationAtFixedRate(currentFrame);
		RETURN status;
	}

	// ---- Lifecycle ------------------------------------------
private:

	FLAG OnUserCreate()
	{
		FLAG status = SUCCESS;

#ifndef __RPI_PICO__
		loadConfig();

		if (debugConfig._DEBUG_PROFILER == true)
			timerStart(displayNonPGEBasedFPS, 1000);
#endif

#ifndef __RPI_PICO__
		IInputBackend* iBackend = new ImGuiInputBackend();
#else // !__RPI_PICO__
		IInputBackend* iBackend = new PicoInputBackend();
#endif

		current_instance->setupTheCoreOfEmulation(nullptr, nullptr, iBackend, nullptr, camera);
		keyBindings.setDefault(current_instance->getEmulationID());

		currentFrame = ZERO;
		myFPS = current_instance->getEmulationFPS() * _XFPS;

		INFO("Launching the %s Emulator", current_instance->getEmulatorName());

#ifndef __RPI_PICO__
		if (debugConfig._DEBUG_MEMORY == true)
			current_instance->dumpRom();
#endif

		bEmulationRun = YES;
		bPostComplete = YES;

		RETURN status;
	}

	// ---- OnUserUpdate: two complete versions for clarity ----

#ifdef __RPI_PICO__

	// Pico version: bare-metal run loop with no OS, no SDL,
	// no ImGui.  Add your Waveshark display flush and physical
	// button polling here.
	FLAG OnUserUpdate()
	{
		FLAG status = SUCCESS;

		// TODO: poll Pico physical buttons and call
		//       current_instance->onKeyEvent(key, act) here.

		if (bEmulationRun == YES)
			status = run();

		// Update FPS multiplier (Chip8 variants can change it at runtime)
		myFPS = current_instance->getEmulationFPS() * _XFPS;

		RETURN status;
	}

#else // !__RPI_PICO__ — full desktop / Emscripten version

	FLAG OnUserUpdate()
	{
		FLAG status = SUCCESS;

		if (isCLI() == NO && isHeadless() == NO)
		{
			if (quitOnMenuClick == YES)
			{
				quitOnMenuClick = NO;
				RETURN CLOSE;
			}

			if (dynamicDragNDropAndMenuSelect.size() != ZERO)
				RETURN CLOSE;

			if (rebootNeededOnMenuClick == YES)
			{
				if (saveContextOnReboot == YES)
					current_instance->saveState(((0xFF + (uint8_t)ImGuiKey_F1) - ((uint8_t)ImGuiKey_F1)));

#ifdef __EMSCRIPTEN__
				savePersistentFS(onSavePersistentFSComplete);
				blocking_delay_ms(ONEHUNDRED);
#endif
				RETURN CLOSE;
			}

			loadConfig();
			PAUSE_OR_RESUME(ImGuiKey_P);
			MUTE_OR_UNMUTE(ImGuiKey_M);
		}

		if (bEmulationRun == YES)
		{
#if DISABLED
			// Network receive loop (not yet implemented)
#endif
			status = run();
		}

		myFPS = current_instance->getEmulationFPS() * _XFPS;
		RETURN status;
	}

#endif // __RPI_PICO__

	// ---- OnUserDestroy: two complete versions for clarity ---

#ifdef __RPI_PICO__

	// Pico version: no file system, no SDL window, no Boost.
	FLAG OnUserDestroy()
	{
		FLAG status = SUCCESS;

		current_instance->destroyEmulator();
		
		TODO("Pico - specific teardown(Waveshark driver shutdown, etc.");

		RETURN status;
	}

#else // !__RPI_PICO__ — full desktop / Emscripten version

	FLAG OnUserDestroy(SDL_Window* window = nullptr)
	{
		FLAG status = SUCCESS;

		writeDequeToFile(recentlyOpenedList, recentlyOpenedListPath);

		if (window != nullptr && current_instance->getEmulationID() == EMULATION_ID::DEFAULT_ID)
		{
			int x = RESET, y = RESET;
			SDL_GetWindowSize(window, &x, &y);
			uint32_t saveScale = (_XSCALE > RESET) ? _XSCALE : ONE;
			config.put("mods._X", std::uint16_t(x / saveScale));
			config.put("mods._Y", std::uint16_t(y / saveScale));
			boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
		}

#ifdef __EMSCRIPTEN__
		savePersistentFS(onSavePersistentFSComplete);
#endif

		current_instance->destroyEmulator();

#if defined(_WIN32)
		Sleep(ONE_SECOND);
#elif defined(__EMSCRIPTEN__)
		blocking_delay_ms(ONE_SECOND);
#else
		usleep(ONE_SECOND * 1000);
#endif

		RETURN status;
	}

#endif // __RPI_PICO__

	// ---- Emscripten file upload handler ---------------------
#ifdef __EMSCRIPTEN__
private:
	static void handle_upload_file(std::string const& filename, std::string const& mime_type, std::string_view buffer, void*)
	{
		if (buffer.empty())
		{
			INFO("Empty Buffer"); RETURN;
		}

		// EMSCRIPTEN FIX: Convert to lowercase and replace spaces with underscores.
		// Emscripten's IDBFS has issues with uppercase letters and spaces in filenames.
		std::string sanitized_filename = filename;
		std::transform(sanitized_filename.begin(), sanitized_filename.end(), sanitized_filename.begin(),
			[](unsigned char c) { RETURN std::tolower(c); });
		std::replace(sanitized_filename.begin(), sanitized_filename.end(), ' ', '_');

		if (sanitized_filename != filename)
		{
			INFO("Filename sanitized (lowercase + spaces -> underscores):");
			INFO("  Original:  %s", filename.c_str());
			INFO("  Sanitized: %s", sanitized_filename.c_str());
		}

		std::vector<std::string> extracted_files;
		INC32 count = ONE;

		std::string persistent_path = "/persistent/" + sanitized_filename;
		INFO("File uploaded: %s (type: %s), size: %zu bytes", persistent_path.c_str(), mime_type.c_str(), buffer.size());
		INFO("Filename length: %zu", sanitized_filename.length());
		INFO("Has spaces: %s", (sanitized_filename.find(' ') != std::string::npos) ? "YES" : "NO");
		INFO("Has uppercase: %s", (std::any_of(sanitized_filename.begin(), sanitized_filename.end(),
			[](unsigned char c) { RETURN std::isupper(c); })) ? "YES" : "NO");

		INFO("=== Contents of /persistent BEFORE write ===");
		try
		{
			for (const auto& entry : std::filesystem::directory_iterator("/persistent"))
				INFO("  - %s", entry.path().filename().c_str());
		}
		catch (const std::exception& e)
		{
			INFO("Error listing directory: %s", e.what());
		}

		std::ofstream ofs(persistent_path, std::ios::binary);
		if (!ofs)
		{
			INFO("CRITICAL: Failed to open file for writing: %s", persistent_path.c_str()); INFO("Errno: %d", errno); RETURN;
		}

		INFO("File opened successfully for writing");
		ofs.write(buffer.data(), buffer.size());
		if (!ofs)
		{
			INFO("CRITICAL: Failed to write data to file: %s", persistent_path.c_str()); INFO("Errno: %d", errno);
		}
		else
		{
			INFO("Data written successfully: %zu bytes", buffer.size());
		}
		ofs.close();
		INFO("File closed");

		INFO("=== Contents of /persistent AFTER write ===");
		try
		{
			for (const auto& entry : std::filesystem::directory_iterator("/persistent"))
				INFO("  - %s (size: %zu bytes)", entry.path().filename().c_str(), std::filesystem::file_size(entry.path()));
		}
		catch (const std::exception& e)
		{
			INFO("Error listing directory: %s", e.what());
		}

		std::ifstream test(persistent_path, std::ios::binary);
		if (test.good())
		{
			test.seekg(0, std::ios::end);
			size_t file_size = test.tellg();
			INFO("File verified on disk: %s (size: %zu bytes)", persistent_path.c_str(), file_size);
		}
		else
		{
			INFO("CRITICAL: File NOT readable after save: %s", persistent_path.c_str()); INFO("Errno: %d", errno);
		}
		test.close();

		INFO("=== Attempting alternative file access ===");
		struct stat file_stat;
		if (stat(persistent_path.c_str(), &file_stat) == 0)
			INFO("stat() succeeded: file size = %ld bytes", file_stat.st_size);
		else
			INFO("stat() failed: %d", errno);

		std::string ext = get_extension(persistent_path.c_str());
		if (strcmp(ext.c_str(), "zip") == 0)
		{
			INFO("It's a ZIP file!");
			count = extract_all_to_persistent_dir(persistent_path.c_str(), extracted_files);
		}
		else
		{
			extracted_files.emplace_back(sanitized_filename);
		}

		INFO("Calling savePersistentFS...");
		savePersistentFS(onSavePersistentFSComplete);

		for (const auto& path : extracted_files)
		{
			auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), path);
			if (it != recentlyOpenedList.end()) recentlyOpenedList.erase(it);
			recentlyOpenedList.push_front(path);
			if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) recentlyOpenedList.pop_back();
			dynamicDragNDropAndMenuSelect.push_back(path);
		}

		INFO("=== handle_upload_file complete ===");
	}

	template <ROM biosType>
	static void handle_upload_bios(std::string const& /*filename*/, std::string const& mime_type, std::string_view buffer, void* user_data)
	{
		if (buffer.empty())
		{
			INFO("Empty Buffer"); RETURN;
		}

		std::string persistent_path;

		switch (biosType)
		{
		case ROM::GAME_BOY:         persistent_path = "/persistent/dmg_boot.bin";   BREAK;
		case ROM::GAME_BOY_COLOR:   persistent_path = "/persistent/cgb_boot.bin"; BREAK;
		case ROM::GAME_BOY_ADVANCE: persistent_path = "/persistent/gba_bios.bin"; BREAK;
		default: FATAL("Unsupported BIOS type"); RETURN;
		}

		// Create directory tree if missing
		std::filesystem::path p(persistent_path);
		std::error_code ec;
		std::filesystem::create_directories(p.parent_path(), ec);
		if (ec) INFO("Failed to create directory %s: %s", p.parent_path().string().c_str(), ec.message().c_str());

		// Write the file
		std::ofstream ofs(persistent_path, std::ios::binary);
		if (!ofs)
		{
			INFO("CRITICAL: Failed to open file for writing: %s", persistent_path.c_str()); RETURN;
		}
		ofs.write(buffer.data(), buffer.size());
		ofs.close();

		// Sync to IndexedDB silently without triggering the main loop reboot!
		INFO("Calling silent savePersistentFS...");
		savePersistentFS(onSilentSavePersistentFSComplete);

		INFO("=== handle_upload_bios complete ===");
	}
#endif // __EMSCRIPTEN__

	// ---- ROM / BIOS / audio file selection (desktop only) ---
#ifndef __RPI_PICO__
private:

#ifdef __ANDROID__
	static std::string androidImportRom(const char* uri, ROM type)
	{
		size_t size = 0;
		void* data = SDL_LoadFile(uri, &size);
		if (data == nullptr)
		{
			WARN("Could not read %s : %s", uri, SDL_GetError());
			RETURN "";
		}

		std::string name(uri);
		const size_t slash = name.find_last_of('/');
		if (slash != std::string::npos) name = name.substr(slash + 1);

		std::string decoded;
		for (size_t i = 0; i < name.size(); ++i)
		{
			if (name[i] == '%' && i + 2 < name.size())
			{
				decoded += (char)std::strtol(name.substr(i + 1, 2).c_str(), nullptr, 16);
				i += 2;
			}
			else decoded += name[i];
		}
		const size_t cut = decoded.find_last_of("/:");
		if (cut != std::string::npos) decoded = decoded.substr(cut + 1);

		std::string clean;
		for (char c : decoded)
			clean += (std::isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-') ? c : '_';
		if (clean.empty()) clean = "rom";

		const uint8_t* bytes = static_cast<const uint8_t*>(data);
		const char* ext = ".bin";
		switch (type)
		{
		case ROM::NES:              ext = ".nes"; BREAK;
		case ROM::GAME_BOY_ADVANCE: ext = ".gba"; BREAK;
		case ROM::CHIP8:            ext = ".ch8"; BREAK;
		case ROM::GAME_BOY:
		case ROM::GAME_BOY_COLOR:   ext = (size > 0x143 && (bytes[0x143] & 0x80)) ? ".gbc" : ".gb"; BREAK;
		default: BREAK;
		}

		std::string lowerExt = std::filesystem::path(clean).extension().string();
		std::transform(lowerExt.begin(), lowerExt.end(), lowerExt.begin(), [](unsigned char c) { RETURN (char)std::tolower(c); });
		static const char* known[] = { ".gb", ".gbc", ".nes", ".gba", ".ch8", ".c8", ".sc8", ".xo8", ".zip" };
		bool hasKnownExt = false;
		for (const char* k : known) if (lowerExt == k) hasKnownExt = true;
		if (!hasKnownExt) clean += ext;

		char* prefPath = SDL_GetPrefPath("Kotambail-Hegde", "Masquerade");
		if (prefPath == nullptr)
		{
			SDL_free(data);
			RETURN "";
		}
		const std::string dir = std::string(prefPath) + "roms/";
		SDL_free(prefPath);
		SDL_CreateDirectory(dir.c_str());

		const std::string out = dir + clean;
		const bool saved = SDL_SaveFile(out.c_str(), data, size);
		SDL_free(data);
		if (!saved)
		{
			WARN("Could not write %s : %s", out.c_str(), SDL_GetError());
			RETURN "";
		}
		RETURN out;
	}

	static void SDLCALL handle_android_rom_selected(void* userdata, const char* const* filelist, int filter)
	{
		if (filelist == nullptr)
		{
			WARN("Android Open ROM failed: %s", SDL_GetError());
			RETURN;
		}
		if (*filelist == nullptr)
		{
			INFO("Android Open ROM: cancelled");
			RETURN;
		}

		const ROM type = static_cast<ROM>(reinterpret_cast<intptr_t>(userdata));
		while (*filelist)
		{
			INFO("Android Open ROM: %s", *filelist);
			const std::string local = androidImportRom(*filelist, type);
			if (!local.empty())
			{
				INFO("Android ROM imported to: %s", local.c_str());
				std::lock_guard<std::mutex> lock(androidPendingRomsMutex);
				androidPendingRoms.push_back(local);
			}
			++filelist;
		}
	}

	static void SDLCALL handle_android_bios_selected(void* userdata, const char* const* filelist, int filter)
	{
		MASQ_UNUSED(filter);

		if (filelist == nullptr)
		{
			WARN("Android BIOS picker failed: %s", SDL_GetError());
			RETURN;
		}
		if (*filelist == nullptr)
		{
			INFO("Android BIOS picker cancelled");
			RETURN;
		}

		const ROM type = static_cast<ROM>(reinterpret_cast<intptr_t>(userdata));
		const char* fileName = nullptr; // must match the names requested via masquerade_io::androidBiosFile() in the cores
		size_t expectedSize = ZERO;
		switch (type)
		{
		case ROM::GAME_BOY:         fileName = "dmg_boot.bin"; expectedSize = 0x100;  BREAK;
		case ROM::GAME_BOY_COLOR:   fileName = "cgb_boot.bin"; expectedSize = 0x900;  BREAK;
		case ROM::GAME_BOY_ADVANCE: fileName = "gba_bios.bin"; expectedSize = 0x4000; BREAK;
		default: WARN("Unsupported BIOS type: %u", TO_UINT(type)); RETURN;
		}

		std::vector<uint8_t> bytes;
		if (!masquerade_io::loadFile(*filelist, bytes))
		{
			WARN("Could not read the BIOS file: %s", SDL_GetError());
			RETURN;
		}
		if (bytes.size() != expectedSize)
		{
			WARN("%s: wrong BIOS size, expected %u bytes but the file has %u", fileName, (unsigned)expectedSize, (unsigned)bytes.size());
			RETURN;
		}

		const std::string biosDir = masquerade_io::androidAppDir("bios");
		masquerade_io::ensureDir(biosDir);
		const std::string biosPath = masquerade_io::join(biosDir, fileName);
		if (!masquerade_io::saveFile(biosPath, bytes.data(), bytes.size()))
		{
			WARN("Could not store the BIOS at %s: %s", biosPath.c_str(), SDL_GetError());
			RETURN;
		}
		INFO("BIOS stored: %s", biosPath.c_str());
	}
#endif

	void romSelect(ROM type)
	{
#ifdef __EMSCRIPTEN__
		switch (type)
        {
        case ROM::CHIP8:            INFO("Chip8");                     emscripten_browser_file::upload(chip8filters, handle_upload_file); BREAK;
        case ROM::SPACE_INVADERS:    INFO("Space Invaders");            emscripten_browser_file::upload(spaceInvadersFilter, handle_upload_file); BREAK;
        case ROM::PAC_MAN:
        case ROM::MS_PAC_MAN:        INFO("PacMan / Ms PacMan");        emscripten_browser_file::upload(pacmanFilter, handle_upload_file); BREAK;
        case ROM::NES:               INFO("Nintendo Entertainment System"); emscripten_browser_file::upload(nesFilter, handle_upload_file); BREAK;
        case ROM::GAME_BOY:
        case ROM::GAME_BOY_COLOR:    INFO("Game Boy / Game Boy Color"); emscripten_browser_file::upload(gbGbcFilter, handle_upload_file); BREAK;
        case ROM::GAME_BOY_ADVANCE:  INFO("Game Boy Advance");          emscripten_browser_file::upload(gbaFilter, handle_upload_file); BREAK;
        default: FATAL("Unsupported ROM type : %u", TO_UINT(type)); RETURN;
        }
#elif defined(__ANDROID__)
		const SDL_DialogFileFilter* selected_filter = nullptr;
		bool allow_many = (type == ROM::SPACE_INVADERS || type == ROM::PAC_MAN || type == ROM::MS_PAC_MAN);

		switch (type)
		{
			case ROM::CHIP8:          selected_filter = chip8filters; BREAK;
			case ROM::SPACE_INVADERS: selected_filter = spaceInvadersFilter; BREAK;
			case ROM::PAC_MAN:
			case ROM::MS_PAC_MAN:     selected_filter = pacmanFilter; BREAK;
			case ROM::NES:            selected_filter = nesFilter; BREAK;
			case ROM::GAME_BOY:
			case ROM::GAME_BOY_COLOR: selected_filter = gbGbcFilter; BREAK;
			case ROM::GAME_BOY_ADVANCE: selected_filter = gbaFilter; BREAK;
			default: FATAL("Unsupported ROM type : %u", TO_UINT(type)); RETURN;
		}

		(void)selected_filter;
		SDL_ShowOpenFileDialog(handle_android_rom_selected, reinterpret_cast<void*>(static_cast<intptr_t>(type)), nullptr, nullptr, 0, nullptr, allow_many);
#else // native desktop (NFD)
		nfdu8char_t* outPath;
        const nfdpathset_t* outPaths;
        nfdu8filteritem_t    filters[1];
        nfdopendialogu8args_t args = { 0 };

        switch (type)
        {
        case ROM::GAME_OF_LIFE:   filters->name = golfilters->name;          filters->spec = golfilters->spec;          BREAK;
        case ROM::CHIP8:          filters->name = chip8filters->name;        filters->spec = chip8filters->spec;        BREAK;
        case ROM::SPACE_INVADERS: filters->name = spaceInvadersFilter->name;  filters->spec = spaceInvadersFilter->spec;  BREAK;
        case ROM::PAC_MAN:
        case ROM::MS_PAC_MAN:     filters->name = pacmanFilter->name;        filters->spec = pacmanFilter->spec;        BREAK;
        case ROM::NES:            filters->name = nesFilter->name;            filters->spec = nesFilter->spec;            BREAK;
        case ROM::GAME_BOY:
        case ROM::GAME_BOY_COLOR: filters->name = gbGbcFilter->name;        filters->spec = gbGbcFilter->spec;          BREAK;
        case ROM::GAME_BOY_ADVANCE: filters->name = gbaFilter->name;        filters->spec = gbaFilter->spec;            BREAK;
        default: FATAL("Unsupported ROM type : %u", TO_UINT(type)); RETURN;
        }

        args.filterList = filters;
        args.filterCount = ONE;
        nfdresult_t result;

        if (type == ROM::SPACE_INVADERS || type == ROM::PAC_MAN || type == ROM::MS_PAC_MAN)
        {
            result = NFD_OpenDialogMultiple(&outPaths, filters, ONE, NULL);
            if (result == NFD_OKAY)
            {
                nfdpathsetsize_t numPaths;
                NFD_PathSet_GetCount(outPaths, &numPaths);
                for (nfdpathsetsize_t i = 0; i < numPaths; ++i)
                {
                    nfdchar_t* path;
                    NFD_PathSet_GetPath(outPaths, i, &path);
                    INFO("Opening %i: %s", (int)i, path);
                    dynamicDragNDropAndMenuSelect.push_back(std::string(path));
                    NFD_PathSet_FreePath(path);
                }
                NFD_PathSet_Free(outPaths);
            }
            else if (result == NFD_CANCEL)
            {
                ;
            }
            else
            {
                FATAL("Error: %s", NFD_GetError());
            }
        }
        else
        {
            result = NFD_OpenDialogU8_With(&outPath, &args);
            if (result == NFD_OKAY)
            {
                INFO("Opening : %s", outPath);
                auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), std::string(outPath));
                if (it != recentlyOpenedList.end()) recentlyOpenedList.erase(it);
                recentlyOpenedList.push_front(std::string(outPath));
                if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) recentlyOpenedList.pop_back();
                dynamicDragNDropAndMenuSelect.push_back(std::string(outPath));
                NFD_FreePathU8(outPath);
            }
            else if (result == NFD_CANCEL)
            {
                ;
            }
            else
            {
                FATAL("Error: %s", NFD_GetError());
            }
        }
#endif // __EMSCRIPTEN__
	}

	void bootRomSelect(ROM type)
	{
#ifdef __EMSCRIPTEN__
		switch (type)
        {
        case ROM::GAME_BOY:        INFO("GB BIOS");  emscripten_browser_file::upload(bootromfilters, handle_upload_bios<ROM::GAME_BOY>); BREAK;
        case ROM::GAME_BOY_COLOR:   INFO("GBC BIOS"); emscripten_browser_file::upload(bootromfilters, handle_upload_bios<ROM::GAME_BOY_COLOR>); BREAK;
        case ROM::GAME_BOY_ADVANCE: INFO("GBA BIOS"); emscripten_browser_file::upload(bootromfilters, handle_upload_bios<ROM::GAME_BOY_ADVANCE>); BREAK;
        default: FATAL("Unsupported BIOS type : %u", TO_UINT(type)); RETURN;
        }
#elif defined(__ANDROID__)
		SDL_ShowOpenFileDialog(handle_android_bios_selected, reinterpret_cast<void*>(static_cast<intptr_t>(type)), nullptr, nullptr, 0, nullptr, false);
#else // !__EMSCRIPTEN__ && !__ANDROID__
		nfdu8char_t* outPath = nullptr;
        const nfdpathset_t* outPaths = nullptr;
        nfdu8filteritem_t    filters[1];
        nfdopendialogu8args_t args = { 0 };

        filters->name = bootromfilters->name;
        filters->spec = bootromfilters->spec;
        args.filterList = filters;
        args.filterCount = ONE;

        nfdresult_t result = NFD_OpenDialogU8_With(&outPath, &args);
        if (result == NFD_OKAY)
        {
            INFO("Load : %s", outPath);

            if (type == ROM::GAME_BOY)             config.put("gb_gbc._dmg_bios_location", std::string(outPath));
            else if (type == ROM::GAME_BOY_COLOR)   config.put("gb_gbc._cgb_bios_location", std::string(outPath));
            else if (type == ROM::GAME_BOY_ADVANCE) config.put("gba._gba_bios_location", std::string(outPath));

            boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
            NFD_FreePathU8(outPath);
        }
        else if (result == NFD_CANCEL)
        {
            ;
        }
        else
        {
            FATAL("Error: %s", NFD_GetError());
        }
#endif // __EMSCRIPTEN__
	}

#ifdef __ANDROID__
	static void SDLCALL handle_android_si_audio_selected(void* userdata, const char* const* filelist, int filter)
	{
		if (!filelist || !*filelist) 
		{
			RETURN;
		}
		const char* path = *filelist;
		INFO("Android Open SI Audio: %s", path);

		// content:// URIs only work for this session: keep a private copy so the choice survives a restart
		std::vector<uint8_t> wavBytes;
		if (!masquerade_io::loadFile(path, wavBytes))
		{
			WARN("Could not read SI audio file: %s", path);
			RETURN;
		}
		const std::string audioDir = masquerade_io::androidAppDir("si_audio");
		masquerade_io::ensureDir(audioDir);
		const std::string localPath = masquerade_io::join(audioDir, s_pending_si_audio_type + ".wav");
		if (!masquerade_io::saveFile(localPath, wavBytes.data(), wavBytes.size()))
		{
			WARN("Could not store SI audio file: %s", localPath.c_str());
			RETURN;
		}

		std::string option = "spaceinvaders._" + s_pending_si_audio_type;
		config.put(option, localPath);
		boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
	}

	static void SDLCALL handle_android_barcode_selected(void* userdata, const char* const* filelist, int filter)
	{
		if (!filelist || !*filelist) 
		{
			RETURN;
		}
		const char* path = *filelist;
		INFO("Android Open Barcode: %s", path);

		BYTE* barcode_ptr = static_cast<BYTE*>(userdata);
		masquerade_io::ifstream file(path, std::ios::binary);
		if (file.is_open())
		{
			BYTE fileBytes[13] = {};
			file.read(reinterpret_cast<char*>(fileBytes), 13);
			if (file.gcount() == 13)
			{
				memcpy(barcode_ptr, fileBytes, 13);
			}
			else
			{
				WARN("Barcode .bin file is not exactly 13 bytes: %s", path);
			}
		}
		else
		{
			WARN("Could not open barcode .bin file: %s", path);
		}
	}
#endif

	void loadSIAudioWAV(std::string type)
	{
#ifdef __EMSCRIPTEN__
		// TODO: Handle browser upload for WAV
#elif defined(__ANDROID__)
		s_pending_si_audio_type = type;
		SDL_ShowOpenFileDialog(handle_android_si_audio_selected, nullptr, nullptr, spaceInvadersAudioFilter, 1, nullptr, false);
#else // native desktop (NFD)
		nfdu8char_t* outPath = nullptr;
       const nfdpathset_t* outPaths = nullptr;
       nfdu8filteritem_t     filters[1];
       nfdopendialogu8args_t args = { 0 };

       filters->name = spaceInvadersAudioFilter->name;
       filters->spec = spaceInvadersAudioFilter->spec;
       args.filterList = filters;
       args.filterCount = ONE;

       nfdresult_t result = NFD_OpenDialogU8_With(&outPath, &args);
       if (result == NFD_OKAY)
       {
          INFO("Load : %s", outPath);
          std::string option = "spaceinvaders._" + type;
          config.put(option, std::string(outPath));
          boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
          NFD_FreePathU8(outPath);
       }
       else if (result == NFD_CANCEL)
       {
          ;
       }
       else
       {
          FATAL("Error: %s", NFD_GetError());
       }
#endif // __EMSCRIPTEN__
	}

	FLAG barcodeUpload(BYTE* barcode)
	{
#ifdef __EMSCRIPTEN__
		// TODO: Handle browser .bin upload
       RETURN NO;
#elif defined(__ANDROID__)
		SDL_DialogFileFilter barcodeFilter[1] = { { "Binary", "bin,BIN" } };
		SDL_ShowOpenFileDialog(handle_android_barcode_selected, barcode, nullptr, barcodeFilter, 1, nullptr, false);
		RETURN YES;
#else // native desktop (NFD)
		nfdu8char_t* outPath = nullptr;
       const nfdpathset_t* outPaths = nullptr;
       nfdu8filteritem_t     filters[1];
       nfdopendialogu8args_t args = { 0 };

       filters->name = "Binary";
       filters->spec = "bin";

       args.filterList = filters;
       args.filterCount = ONE;

       nfdresult_t result = NFD_OpenDialogU8_With(&outPath, &args);
       if (result == NFD_OKAY)
       {
          INFO("Load Barcode : %s", outPath);

          // Assumption (not confirmed against any hardware reference -- flagging
          // per project convention): the .bin file is exactly the 13 raw ASCII
          // digit bytes, no header/delimiter -- the same bytes the "Scan" button
          // already builds by hand from typed input. barcodeScan()/the wire
          // protocol expects ASCII digits (Shonumi's Barcode_Boy.txt, section 4:
          // "the 'numbers' are represented as ASCII instead of hex"), so this
          // reads the file as-is with no digit conversion.
          std::ifstream file(outPath, std::ios::binary);
          FLAG loadedOK = NO;

          if (file.is_open())
          {
             BYTE fileBytes[13] = {};
             file.read(reinterpret_cast<char*>(fileBytes), 13);

             if (file.gcount() == 13)
             {
                memcpy(barcode, fileBytes, 13);
                loadedOK = YES;
             }
             else
             {
                WARN("Barcode .bin file is not exactly 13 bytes: %s", outPath);
             }
          }
          else
          {
             WARN("Could not open barcode .bin file: %s", outPath);
          }

          NFD_FreePathU8(outPath);

          RETURN loadedOK;
       }
       else if (result == NFD_CANCEL)
       {
          RETURN NO;
       }
       else
       {
          FATAL("Error: %s", NFD_GetError());
          RETURN NO;
       }
#endif // __EMSCRIPTEN__
	}

#endif // !__RPI_PICO__ (romSelect / bootRomSelect / loadSIAudioWAV / barcodeUpload)

	// ---- Windows DWM title-bar colouring (desktop only) -----
#if defined(_WIN32) && !defined(__RPI_PICO__) && (ENABLED_IMGUI_DEFAULT_THEME == NO)
private:

#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR  34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

	void SetDWMTitlebarColor(SDL_Window* window, ImVec4 color)
	{
		auto ToCOLORREF = [](const ImVec4& c) -> COLORREF {
			RETURN RGB(static_cast<int>(c.x * 255.0f + 0.5f),
				static_cast<int>(c.y * 255.0f + 0.5f),
				static_cast<int>(c.z * 255.0f + 0.5f));
			};

		const char* windowTitle = SDL_GetWindowTitle(window);
		HWND hwnd = FindWindowA(NULL, windowTitle);
		if (!hwnd)
		{
			SDL_Log("Failed to find HWND for window title: %s", windowTitle); RETURN;
		}

		COLORREF WinColor = ToCOLORREF(color);
		DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &WinColor, sizeof(WinColor));
		DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &WinColor, sizeof(WinColor));
	}
#endif // _WIN32 && !__RPI_PICO__

	// ---- ImGui theme setup (desktop only) -------------------
#ifndef __RPI_PICO__
public:

	// Faux-glow for the ENTIRE ImGui frame in one place, instead of touching
	// every Text()/TextColored() call site. NOT real bloom (no HDR threshold,
	// no gaussian blur) -- just staggered low-alpha offset copies replayed
	// underneath the crisp pass. Glows all draw content (text, borders,
	// buttons), not just text, since they share the same draw data.
	// Cost: N extra full draw-data replays per frame -- keep offsets small.
	static void RenderDrawDataWithGlow(ImDrawData* draw_data)
	{
		static const ImVec2 offsets[6] = { {-1.5f,0},{1.5f,0},{0,-1.5f},{0,1.5f},{-1,-1},{1,1} };
		const float passAlpha = 0.06f; // per-pass contribution; six passes ~= faint halo

		ImVec2 origPos = draw_data->DisplayPos;

		for (auto& o : offsets)
		{
			ImDrawData glowPass = *draw_data; // shallow copy -- shares CmdLists array
			glowPass.DisplayPos = ImVec2(origPos.x + o.x, origPos.y + o.y);

			// Dim every vertex's alpha for this pass only.
			for (int n = 0; n < glowPass.CmdListsCount; n++)
				for (ImDrawVert& v : glowPass.CmdLists[n]->VtxBuffer)
				{
					ImU32 a = (v.col >> IM_COL32_A_SHIFT) & 0xFF;
					a = (ImU32)(a * passAlpha);
					v.col = (v.col & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
				}

			ImGui_ImplOpenGL3_RenderDrawData(&glowPass);

			// Restore alpha -- VtxBuffer is shared with draw_data / the next pass.
			for (int n = 0; n < glowPass.CmdListsCount; n++)
				for (ImDrawVert& v : glowPass.CmdLists[n]->VtxBuffer)
				{
					ImU32 a = (v.col >> IM_COL32_A_SHIFT) & 0xFF;
					a = (ImU32)(a / passAlpha);
					v.col = (v.col & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
				}
		}

		// Real, crisp pass on top.
		ImGui_ImplOpenGL3_RenderDrawData(draw_data);
	}

	void setupPhosphorTheme()
	{
		// Fill every slot first (same green family) so nothing is left over from the previously selected theme,
		// then the values below override the ones that give Phosphor its CRT look
		MasqApplyPalette(MasqPhosphorPalette());

		ImGuiStyle& style = ImGui::GetStyle();
		ImVec4* colors = style.Colors;

		// ---- Soft Matrix Green Palette -----------------------------------
		// NOTE: bgBase / glowBorder / menuBarBg / titleBg / titleBgActive are
		// the exact IM_COL32 values the standalone Console window hardcodes
		// (see the Console PushStyleColor block), converted to normalized
		// floats, so the two windows read as one consistent theme instead
		// of the Console looking "glowier" than everything else.
		const ImVec4 bgBase = ImVec4(3.0f / 255.0f, 7.0f / 255.0f, 4.0f / 255.0f, 1.00f);          // matches Console WindowBg (3,7,4,255)
		const ImVec4 bgDark = ImVec4(6.0f / 255.0f, 16.0f / 255.0f, 9.0f / 255.0f, 1.00f);         // matches Console MenuBarBg (6,16,9,255)
		const ImVec4 titleBg = ImVec4(4.0f / 255.0f, 10.0f / 255.0f, 6.0f / 255.0f, 1.00f);        // matches Console TitleBg (4,10,6,255)
		const ImVec4 titleBgActive = ImVec4(6.0f / 255.0f, 20.0f / 255.0f, 11.0f / 255.0f, 1.00f); // matches Console TitleBgActive (6,20,11,255)
		const ImVec4 textPhosphor = ImVec4(0.350f, 0.950f, 0.550f, 1.00f);
		const ImVec4 textDim = ImVec4(0.120f, 0.450f, 0.220f, 0.75f);
		const ImVec4 glowBorder = ImVec4(50.0f / 255.0f, 180.0f / 255.0f, 100.0f / 255.0f, 140.0f / 255.0f); // matches Console Border (50,180,100,140)

		// ---- Window & Menus ----------------------------------------------
		colors[ImGuiCol_WindowBg] = bgBase;
		colors[ImGuiCol_ChildBg] = bgBase;
		colors[ImGuiCol_PopupBg] = ImVec4(bgBase.x, bgBase.y, bgBase.z, 0.98f);
		colors[ImGuiCol_MenuBarBg] = bgDark;
		colors[ImGuiCol_Border] = glowBorder;
		colors[ImGuiCol_BorderShadow] = ImVec4(glowBorder.x, glowBorder.y, glowBorder.z, 0.25f); // soft outer halo, same hue as the border

		// ---- Text Colors -------------------------------------------------
		colors[ImGuiCol_Text] = textPhosphor;
		colors[ImGuiCol_TextDisabled] = textDim;

		// ---- Interactive Controls ----------------------------------------
		colors[ImGuiCol_FrameBg] = ImVec4(0.015f, 0.050f, 0.025f, 0.60f);
		colors[ImGuiCol_FrameBgHovered] = ImVec4(0.030f, 0.160f, 0.070f, 0.75f);
		colors[ImGuiCol_FrameBgActive] = ImVec4(0.050f, 0.280f, 0.120f, 0.90f);

		colors[ImGuiCol_Button] = ImVec4(0.020f, 0.100f, 0.045f, 0.70f);
		colors[ImGuiCol_ButtonHovered] = ImVec4(0.040f, 0.220f, 0.090f, 0.85f);
		colors[ImGuiCol_ButtonActive] = ImVec4(0.060f, 0.350f, 0.140f, 1.00f);

		// Brightened to match glowBorder's saturation -- the old values
		// were dim enough that flyout submenus (Bios/Audio/Video/...)
		// read as flat/muddy next to the punchier window border.
		colors[ImGuiCol_Header] = ImVec4(glowBorder.x * 0.35f, glowBorder.y * 0.35f, glowBorder.z * 0.35f, 0.50f);
		colors[ImGuiCol_HeaderHovered] = ImVec4(glowBorder.x * 0.65f, glowBorder.y * 0.65f, glowBorder.z * 0.65f, 0.75f);
		colors[ImGuiCol_HeaderActive] = ImVec4(glowBorder.x, glowBorder.y, glowBorder.z, 0.90f);

		colors[ImGuiCol_CheckMark] = textPhosphor;
		colors[ImGuiCol_SliderGrab] = ImVec4(0.040f, 0.220f, 0.090f, 0.85f);
		colors[ImGuiCol_SliderGrabActive] = textPhosphor;

		// ---- Scrollbars & Tabs -------------------------------------------
		colors[ImGuiCol_ScrollbarBg] = ImVec4(bgDark.x, bgDark.y, bgDark.z, 0.60f);
		colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.030f, 0.150f, 0.060f, 0.80f);
		colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.050f, 0.250f, 0.100f, 0.90f);
		colors[ImGuiCol_ScrollbarGrabActive] = textPhosphor;

		colors[ImGuiCol_Tab] = ImVec4(0.015f, 0.070f, 0.030f, 0.60f);
		colors[ImGuiCol_TabHovered] = ImVec4(0.040f, 0.200f, 0.080f, 0.80f);
		colors[ImGuiCol_TabSelected] = ImVec4(0.030f, 0.150f, 0.060f, 1.00f);
		colors[ImGuiCol_TabDimmed] = ImVec4(0.010f, 0.040f, 0.020f, 0.60f);
		colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.015f, 0.070f, 0.030f, 0.80f);

		colors[ImGuiCol_TitleBg] = titleBg;
		colors[ImGuiCol_TitleBgActive] = titleBgActive;
		colors[ImGuiCol_TitleBgCollapsed] = titleBg;
		colors[ImGuiCol_Separator] = glowBorder;

		// ---- Style Metrics -----------------------------------------------
		style.WindowPadding = ImVec2(10.0f, 8.0f);
		style.FramePadding = ImVec2(8.0f, 4.0f);
		style.ItemSpacing = ImVec2(8.0f, 6.0f);
		style.IndentSpacing = 25.0f;
		style.ScrollbarSize = 14.0f;
		style.GrabMinSize = 10.0f;

		// Matches the Console's PushStyleVar(WindowRounding, 8.0f) /
		// PushStyleVar(WindowBorderSize, 1.5f) so every window in this
		// theme has the same rounding/border weight as the Console.
		style.WindowBorderSize = 1.5f;
		style.FrameBorderSize = 0.0f;
		style.WindowRounding = 8.0f;
		style.FrameRounding = 3.0f;
		style.PopupRounding = 8.0f;
		style.ScrollbarRounding = 3.0f;
		style.GrabRounding = 2.0f;
		style.TabRounding = 3.0f;
	}

	int setupThemes()
	{
		// ---- Check for standalone CRT/Phosphor theme first --------------
		if (currentEmuTheme == SE_THEME_PHOSPHOR)
		{
			setupPhosphorTheme(); // Delegate directly to the Phosphor theme function
			RETURN SUCCESS;
		}

		// ---- Dark / Light / Black each come from their own palette (see MASQUERADE_THEME) ----
		// The Custom theme starts from the Dark palette and then applies the user's palette on top.
		const MasqThemePalette_t& palette = (currentEmuTheme == SE_THEME_LIGHT) ? MasqLightPalette()
			: ((currentEmuTheme == SE_THEME_BLACK) ? MasqBlackPalette() : MasqDarkPalette());
		MasqApplyPalette(palette);
		MasqApplyMetrics();

		ImGuiStyle& style = ImGui::GetStyle();
		ImVec4* colors = style.Colors;
		MASQ_UNUSED(style);

		// ---- Helper lambda to unpack palette colors --------------------
		auto getPaletteColor = [](const uint8_t* palette, int idx) -> ImVec4 {
			RETURN ImVec4(
				palette[idx * 4 + 0] / 255.0f,
				palette[idx * 4 + 1] / 255.0f,
				palette[idx * 4 + 2] / 255.0f,
				palette[idx * 4 + 3] / 255.0f
			);
			};

		// ---- Custom palette override ------------------------------------
		if (currentEmuTheme == SE_THEME_CUSTOM)
		{
			uint8_t* palette = customSEpalettes;

			if (palette[0 * 4 + 3] > 0)
			{
				ImVec4 base = getPaletteColor(palette, 0);
				colors[ImGuiCol_WindowBg] = colors[ImGuiCol_ChildBg] =
					colors[ImGuiCol_PopupBg] = colors[ImGuiCol_MenuBarBg] = base;
			}

			if (palette[1 * 4 + 3] > 0)
			{
				ImVec4 text = getPaletteColor(palette, 1);
				colors[ImGuiCol_Text] = text;
				colors[ImGuiCol_PlotLinesHovered] = text;
				colors[ImGuiCol_PlotHistogramHovered] = text;
				colors[ImGuiCol_TextDisabled] = ImVec4(text.x, text.y, text.z, text.w * 0.4f);
				colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(text.x, text.y, text.z, text.w * 0.6f);
				colors[ImGuiCol_SliderGrabActive] =
					colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(text.x, text.y, text.z, text.w * 0.8f);
			}

			if (palette[2 * 4 + 3] > 0)
			{
				ImVec4 sec = getPaletteColor(palette, 2);
				colors[ImGuiCol_FrameBg] = ImVec4(sec.x, sec.y, sec.z, sec.w * 0.5f);
				colors[ImGuiCol_ScrollbarBg] = sec;
				colors[ImGuiCol_Button] = sec;
				colors[ImGuiCol_ButtonHovered] = ImVec4(sec.x, sec.y, sec.z, sec.w * 0.54f);
				colors[ImGuiCol_ButtonActive] = ImVec4(
					std::min(sec.x * 2.0f, 1.0f),
					std::min(sec.y * 2.0f, 1.0f),
					std::min(sec.z * 2.0f, 1.0f),
					sec.w
				);
			}

			if (palette[3 * 4 + 3] > 0)
			{
				ImVec4 tab = getPaletteColor(palette, 3);
				colors[ImGuiCol_TitleBg] =
					colors[ImGuiCol_TitleBgActive] =
					colors[ImGuiCol_TitleBgCollapsed] =
					colors[ImGuiCol_TableHeaderBg] =
					colors[ImGuiCol_TableBorderStrong] = tab;
				colors[ImGuiCol_SliderGrab] =
					colors[ImGuiCol_ScrollbarGrab] = tab;
				colors[ImGuiCol_FrameBgHovered] = ImVec4(tab.x, tab.y, tab.z, tab.w * 0.75f);
				colors[ImGuiCol_FrameBgActive] = tab;
				colors[ImGuiCol_Tab] =
					colors[ImGuiCol_Header] = ImVec4(tab.x, tab.y, tab.z, tab.w * 0.50f);
				colors[ImGuiCol_TabHovered] =
					colors[ImGuiCol_HeaderHovered] = ImVec4(tab.x, tab.y, tab.z, tab.w * 0.75f);
				colors[ImGuiCol_TabSelected] =
					colors[ImGuiCol_HeaderActive] = tab;
			}

			if (palette[4 * 4 + 3] > 0)
			{
				ImVec4 accent = getPaletteColor(palette, 4);
				colors[ImGuiCol_PlotLines] =
					colors[ImGuiCol_PlotHistogram] =
					colors[ImGuiCol_CheckMark] = accent;
			}
		}

		RETURN SUCCESS;
	}

#endif // !__RPI_PICO__ (setupThemes)

public:
#ifndef  __RPI_PICO__

#ifdef _WIN32
	MASQ_INLINE void setZapperMouseLock(FLAG enable)
	{
		static FLAG mouseLocked = NO;

		if (enable == YES)
		{
			RECT rect =
			{
				static_cast<LONG>(emuWindowX),
				static_cast<LONG>(emuWindowY),
				static_cast<LONG>(emuWindowX + emuWindowMaxX),
				static_cast<LONG>(emuWindowY + emuWindowMaxY)
			};

			ClipCursor(&rect);
			mouseLocked = YES;
		}
		else if (mouseLocked == YES)
		{
			ClipCursor(NULL);
			mouseLocked = NO;
		}
	}
#endif
	
	MASQ_INLINE void drawZapperDebugOverlay(ImVec2 imagePos, ImVec2 imageSize, uint32_t width, uint32_t height)
	{
		if (showZapperDebugOverlay == NO)
		{
			RETURN;
		}

		ImDrawList* drawList = ImGui::GetWindowDrawList();

		const float pixelWidth = imageSize.x / (float)width;
		const float pixelHeight = imageSize.y / (float)height;

		// ---- Every cell the light-detection loop scanned this click ----
		for (int32_t gy = ZERO; gy < ZAPPER_DEBUG_SIZE; ++gy)
		{
			const int32_t yPos = zapperDebugY + (gy - ZAPPER_RADIUS);
			if (yPos < ZERO || yPos >= (int32_t)height)
			{
				CONTINUE;
			}

			for (int32_t gx = ZERO; gx < ZAPPER_DEBUG_SIZE; ++gx)
			{
				const int32_t xPos = zapperDebugX + (gx - ZAPPER_RADIUS);
				if (xPos < ZERO || xPos >= (int32_t)width)
				{
					CONTINUE;
				}

				const float cellX = imagePos.x + (float)xPos * pixelWidth;
				const float cellY = imagePos.y + (float)yPos * pixelHeight;

				ImU32 cellColor;
				if (zapperDebugLight[gy][gx])
				{
					cellColor = IM_COL32(0, 255, 0, 200);     // beam passed + bright enough: this is the hit
				}
				else if (zapperDebugBeam[gy][gx])
				{
					cellColor = IM_COL32(80, 140, 255, 160);  // beam already passed, but too dark
				}
				else
				{
					cellColor = IM_COL32(255, 60, 60, 120);   // beam hasn't reached this pixel yet this frame
				}

				drawList->AddRect(
					ImVec2(cellX, cellY),
					ImVec2(cellX + pixelWidth, cellY + pixelHeight),
					cellColor, 0.0f, 0, 2.0f);
			}
		}

		// ---- Exact click pixel, drawn last so it's on top of the grid ----
		const float debugX = imagePos.x + (float)zapperDebugX * pixelWidth;
		const float debugY = imagePos.y + (float)zapperDebugY * pixelHeight;

		drawList->AddRect(
			ImVec2(debugX, debugY),
			ImVec2(debugX + pixelWidth, debugY + pixelHeight),
			IM_COL32(255, 255, 0, 255),
			0.0f, 0, 3.0f);

		const std::string label =
			std::to_string(zapperDebugX) + ", " + std::to_string(zapperDebugY) +
			"  (Ly=" + std::to_string(zapperDebugLy) +
			" dot=" + std::to_string(zapperDebugCy) + ")";

		drawList->AddText(
			ImVec2(imagePos.x, imagePos.y),
			IM_COL32(255, 255, 0, 255),
			label.c_str());
	}

#endif // ! __RPI_PICO__

	// ---- Start: two complete versions for clarity -----------
public:

#ifdef __RPI_PICO__

	// Pico version: bare-metal infinite loop.
	// Initialise your Waveshark/ILI display driver BEFORE calling
	// Start(). Drive the display flush from inside the emulator
	// (abstractEmulation_t::runEmulationAtFixedRate) or add it
	// here after OnUserUpdate() returns.
	int Start()
	{
		OnUserCreate();
		for (;;)
		{
			OnUserUpdate();
		}
		// Never reached on Pico; OnUserDestroy() must be called
		// explicitly if you ever add a shutdown path.
		RETURN ZERO;
	}

#else // !__RPI_PICO__ — full SDL3 / ImGui / OpenGL desktop version

	int Start()
	{
		if (isCLI() == YES)
		{
			OnUserCreate();
			OnUserUpdate();
			OnUserDestroy();
		}
		else if (isHeadless() == YES)
		{
			FLAG done = NO;
			OnUserCreate();
			while (!done)
			{
				OnUserUpdate(); // Run the emulation loop once per iteration, but don't render anything to a window.
				// NOTE: Only way to exit a headless run is user needs to quit the application or end the process.
			}
			OnUserDestroy();
		}
		else
		{
			// ---- SDL init -------------------------------------------
			SDL_InitFlags sdlInitFlags = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
			sdlInitFlags |= SDL_INIT_CAMERA;
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 
			if (!SDL_Init(sdlInitFlags))
			{
				FATAL("Error: SDL_Init(): %s", SDL_GetError());
				RETURN INVALID;
			}

#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__)
			// ---- SDL_net init -------------------------------------
			if (!NET_Init())
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "NET_Init failed: %s", SDL_GetError());
				SDL_Quit();
				RETURN INVALID;
			}

			abstractEmulationLinkSession_t& linkSession = abstractEmulation_t::getLinkSession();
#endif // !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__)

			// ---- GLSL / context version selection -------------------
#if defined(IMGUI_IMPL_OPENGL_ES2)
			const char* glsl_version = "#version 100";
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(IMGUI_IMPL_OPENGL_ES3)
			const char* glsl_version = "#version 300 es";
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(__APPLE__)
			const char* glsl_version = "#version 150";
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#else
#if (GL_FIXED_FUNCTION_PIPELINE == YES) && !defined(IMGUI_IMPL_OPENGL_ES2) && !defined(IMGUI_IMPL_OPENGL_ES3)
			const char* glsl_version = "#version 130";
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
			const char* glsl_version = "#version 330";
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
#endif

			// ---- Window creation ------------------------------------
			auto newX = config.get<std::int16_t>("mods._X", 345) - WINDOW_PADDING;
			auto newY = config.get<std::int16_t>("mods._Y", 200) - WINDOW_PADDING - WINDOW_PADDING;
			if (newX > 0 && newY > 0)
			{
				current_instance->setScreenWidth(newX);
				current_instance->setScreenHeight(newY);
			}

			SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
			SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
			SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
			Uint32 window_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN;
#ifdef __ANDROID__
			window_flags |= SDL_WINDOW_FULLSCREEN;
#endif
#ifdef __ANDROID__
			SDL_Window* window = SDL_CreateWindow(
				"Masquerade Emulator",
				0, 0,
				window_flags);
#else
			SDL_Window* window = SDL_CreateWindow(
				"Masquerade Emulator",
				(current_instance->getTotalScreenWidth() * current_instance->getTotalPixelWidth()) + WINDOW_PADDING,
				(current_instance->getTotalScreenHeight() * current_instance->getTotalPixelHeight()) + WINDOW_PADDING + WINDOW_PADDING,
				window_flags);
#endif
			if (window == nullptr)
			{
				FATAL("Error: SDL_CreateWindow(): %s", SDL_GetError()); RETURN -ONE;
			}

#ifndef __EMSCRIPTEN__
			if (_XSCALE > ONE)
			{
				int w, h;
				SDL_GetWindowSize(window, &w, &h);
				SDL_SetWindowSize(window, w * _XSCALE, h * _XSCALE);
			}
			SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
#endif

			SDL_GLContext gl_context = SDL_GL_CreateContext(window);
			if (gl_context == nullptr)
			{
				FATAL("Error: SDL_GL_CreateContext(): %s", SDL_GetError()); RETURN -ONE;
			}

			SDL_StartTextInput(window);
			SDL_GL_MakeCurrent(window, gl_context);
			SDL_GL_SetSwapInterval(1); // Enable vsync

#ifndef __EMSCRIPTEN__
			SDL_ShowWindow(window);
#endif

			// ---- Dear ImGui setup -----------------------------------
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			ImGuiIO& io = ImGui::GetIO(); (void)io;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
			io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // multi-viewport needs real OS windows; in a browser it only skews mouse coordinates
#endif
			io.ConfigWindowsMoveFromTitleBarOnly = true;

#if (ENABLED_IMGUI_DEFAULT_THEME == YES)
			ImGui::StyleColorsDark();
#else
			setupThemes();
#endif

#ifdef __ANDROID__
			// Values are empirically derived from the Oneplus 12 Pro
			float androidUiScale = SDL_GetWindowDisplayScale(window);
			if (androidUiScale <= 0.0f)
			{
				androidUiScale = 1.0f;
			}
			androidUiScale *= config.get<float>("mods._ANDROID_UI_SCALE", 0.6f);
			if (androidUiScale < 1.0f)
			{
				androidUiScale = 1.0f;
			}

			io.FontGlobalScale = 1.0f / (androidUiScale * 1.4f);
#endif

			ImGuiStyle& style = ImGui::GetStyle();
			if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
			{
				style.WindowRounding = 0.0f;
				style.Colors[ImGuiCol_WindowBg].w = 1.0f;
			}

			ImGui_ImplSDL3_InitForOpenGL(window, gl_context);
			ImGui_ImplOpenGL3_Init(glsl_version);

#ifdef __ANDROID__
			{
				size_t androidFontSize = 0;
				void* androidFontData = SDL_LoadFile("ui/fonts/segoeui.ttf", &androidFontSize);
				if (androidFontData != nullptr)
				{
					ImFontConfig androidFontCfg;
					androidFontCfg.FontDataOwnedByAtlas = false;
					io.Fonts->AddFontFromMemoryTTF(androidFontData, (int)androidFontSize, 16.0f * androidUiScale * 1.4f, &androidFontCfg);
				}
				else
				{
					FATAL("Could not load ui/fonts/segoeui.ttf: %s", SDL_GetError());
					ImFontConfig androidFontCfg;
					androidFontCfg.SizePixels = 13.0f * androidUiScale * 1.4f;
					io.Fonts->AddFontDefault(&androidFontCfg);
				}
			}
#else
			io.Fonts->AddFontFromFileTTF((std::filesystem::path(_FONT_LOCATION) / "segoeui.ttf").string().c_str(), 16.0f);
#endif

#if !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__)
			if (NFD_Init() != NFD_OKAY)
			{
				FATAL("Error: NFD_Init(): %s", NFD_GetError()); RETURN -ONE;
			}
			TODO("NFD_GetNativeWindowFromSDLWindow needs to be called when NFD's support for SDL3 is available");
#endif

			// ---- Load splash / click-to-start image -----------------
			ImVec4 clear_color = ImVec4(0.1f, 0.1f, 0.1f, 1.00f);

#if defined(_WIN32) && (ENABLED_IMGUI_DEFAULT_THEME == NO)
			SetDWMTitlebarColor(window, ImGui::GetStyle().Colors[ImGuiCol_WindowBg]);
#endif

#if !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__) && !defined(IMGUI_IMPL_OPENGL_ES2) && !defined(IMGUI_IMPL_OPENGL_ES3)
			gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
#endif

			ImGui::SetNextWindowSize(ImVec2((float)current_instance->getTotalScreenWidth(), (float)current_instance->getTotalScreenHeight()));
			std::string emuWindow = "Emulation Window (" + std::string(current_instance->getEmulatorName()) + ")";

			FlushEarlyLogsToImGui();

#if defined(__ANDROID__)
			std::string imLoc = "ui/sprites/BG1.png";
#elif defined(__EMSCRIPTEN__)
			std::string imLoc = "assets/ui/sprites/BG1.png";
#else
			auto uiSpritesDir = config.get<std::string>("internal._ui_sprites_directory", "");
			if (uiSpritesDir.empty())
			{
				FATAL("Could not locate the UI sprites directory"); RETURN - ONE;
			}

			std::filesystem::path imPath = std::filesystem::path(uiSpritesDir) / "BG1.png";
			std::string imLoc = imPath.string();
#endif
			int clickWinWidth = 0, clickWinHeight = 0;
			uint32_t clickWinTexture = 0;
			FLAG clickWinStatus = LoadTextureFromFile(imLoc.c_str(), &clickWinTexture, &clickWinWidth, &clickWinHeight);
			IM_ASSERT(clickWinStatus);

#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
			// ---- SDL_camera init ----------------------------------
			int devcount = 0;
			static SDL_CameraID front_camera = 0;
			static SDL_CameraID back_camera = 0;
			SDL_CameraID camera_id = 0;
			SDL_CameraSpec spec;
			camera_success = YES;

			DEBUG("Using SDL camera driver: %s", SDL_GetCurrentCameraDriver());
			SDL_CameraID* devices = SDL_GetCameras(&devcount);
			if (!devices)
			{
				DEBUG("SDL_GetCameras failed: %s", SDL_GetError());
				camera_success = NO;
			}
			DEBUG("Saw %d camera devices.", devcount);
			for (int i = 0; i < devcount; i++)
			{
				const SDL_CameraID device = devices[i];
				const char* name = SDL_GetCameraName(device);
				const SDL_CameraPosition position = SDL_GetCameraPosition(device);
				const char* posstr = "";
				if (position == SDL_CAMERA_POSITION_FRONT_FACING)
				{
					if (!front_camera)
					{
						front_camera = device;
					}
					posstr = "[front-facing] ";
				}
				else if (position == SDL_CAMERA_POSITION_BACK_FACING)
				{
					if (!back_camera)
					{
						back_camera = device;
					}
					posstr = "[back-facing] ";
				}
				DEBUG("  - Camera #%d: %s %s", i, posstr, name);
				PrintCameraSpecs(device);
			}
			if (!camera_id)
			{
				if (front_camera)
				{
					camera_id = front_camera;
				}
				else if (devcount > 0)
				{
					camera_id = devices[0];
				}
			}
			FLAG haveSpec = PickCameraSpec(camera_id, &spec);

			// --- ALLOCATE GENERIC OPENGL TEXTURE SLOT ---
			if (camera_success == YES)
			{
				glGenTextures(1, &camera_gl_texture);
				glBindTexture(GL_TEXTURE_2D, camera_gl_texture);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 

			OnUserCreate();

			// ---- Main loop ------------------------------------------
			ID64 tickAtStart = RESET;
			FLAG done = NO;
			io.IniFilename = _IMGUI_LOCATION.c_str();

			// Shared SDL event handler
#ifdef __ANDROID__
			int  androidSafeX = 0, androidSafeY = 0;
			std::unordered_map<SDL_FingerID, ImVec2> androidFingers; // active touches in ImGui logical coordinates
#endif
			auto handleSDLEvent = [&](SDL_Event& e)
				{
#ifdef __ANDROID__
					if (e.type == SDL_EVENT_MOUSE_MOTION)
					{
						e.motion.x = (e.motion.x - (float)androidSafeX) / androidUiScale;
						e.motion.y = (e.motion.y - (float)androidSafeY) / androidUiScale;
					}
					else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP)
					{
						e.button.x = (e.button.x - (float)androidSafeX) / androidUiScale;
						e.button.y = (e.button.y - (float)androidSafeY) / androidUiScale;
					}
					else if (e.type == SDL_EVENT_MOUSE_WHEEL)
					{
						e.wheel.mouse_x = (e.wheel.mouse_x - (float)androidSafeX) / androidUiScale;
						e.wheel.mouse_y = (e.wheel.mouse_y - (float)androidSafeY) / androidUiScale;
					}
					else if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION)
					{
						int fw = 0, fh = 0;
						SDL_GetWindowSize(window, &fw, &fh);
						androidFingers[e.tfinger.fingerID] = ImVec2(
							(e.tfinger.x * (float)fw - (float)androidSafeX) / androidUiScale,
							(e.tfinger.y * (float)fh - (float)androidSafeY) / androidUiScale);
					}
					else if (e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED)
					{
						androidFingers.erase(e.tfinger.fingerID);
					}
#endif
					ImGui_ImplSDL3_ProcessEvent(&e);
					if (e.type == SDL_EVENT_QUIT)
					{
						done = true;
					}
					if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(window))
					{
						done = true;
					}
#ifdef __EMSCRIPTEN__
					if (e.type == SDL_EVENT_DROP_FILE)
					{
						const std::vector<std::string> imported = importDroppedFileToPersistent(e.drop.data);
						if (!imported.empty())
						{
							savePersistentFS(onSavePersistentFSComplete);
							for (const std::string& path : imported)
							{
								auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), path);
								if (it != recentlyOpenedList.end()) 
								{
									recentlyOpenedList.erase(it);
								}
								recentlyOpenedList.push_front(path);
								if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) 
								{
									recentlyOpenedList.pop_back();
								}
								dynamicDragNDropAndMenuSelect.push_back(path);
							}
						}
					}
#else
					if (e.type == SDL_EVENT_DROP_FILE)
					{
						auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), std::string(e.drop.data));
						if (it != recentlyOpenedList.end()) 
						{
							recentlyOpenedList.erase(it);
						}
						recentlyOpenedList.push_front(e.drop.data);
						if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) 
						{
							recentlyOpenedList.pop_back();
						}
						dynamicDragNDropAndMenuSelect.push_back(e.drop.data);
					}
#endif
					if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP)
					{
						EmuKey       key = keyBindings.resolve(current_instance->getEmulationID(), (int)e.key.scancode);
						EmuKeyAction act = (e.type == SDL_EVENT_KEY_DOWN) ? EmuKeyAction::PRESSED : EmuKeyAction::RELEASED;
						if (key != EmuKey::UNKNOWN)
						{
							current_instance->onKeyEvent(key, act);
						}
					}
				};

			// Input-hint callback (called mid-frame from emulator)
			current_instance->setInputHintCallback([&]()
				{
					SDL_Event e;
					if (SDL_PollEvent(&e)) handleSDLEvent(e);
				});

#ifdef __EMSCRIPTEN__
			auto denominator = myFPS <= 60 ? myFPS : 60;
			const double timestep = 1.0 / denominator;
			EMSCRIPTEN_MAINLOOP_BEGIN
#else
			while (!done)
#endif
			{
				auto LOOP = [&]()
					{
						if (ENABLED)
						{
							static FLAG showEmuWin = YES;
							static FLAG focusEmuWindowOnStartup = YES;
							static FLAG showUpdWin = NO;
							static FLAG showAboutWin = NO;
							static FLAG showLoggerWin = NO;
							static FLAG showCheatWin = NO;
							static FLAG maintainAspectRatio = config.get<FLAG>("mods._MAINTAIN_ASPECT_RATIO", true);
							static FLAG accurateInputSampling = config.get<FLAG>("mods._ENABLE_ACCURATE_INPUT_SAMPLING", false);
#if !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__)
							static FLAG showBiosPrompt = !to_bool(config.get<std::string>("internal._first_boot_bios_prompt_done", "false"));
#else
							static const FLAG showBiosPrompt = NO;
#endif
							static FLAG barcodeWindowOpen = NO;
							static int  pendingWindowScale = RESET;
							static int  appliedWindowScale = _XSCALE;
							static FLAG showSgbTimingViewer = NO;

							tickAtStart = SDL_GetTicksNS();
#ifdef __EMSCRIPTEN__
							// SDL syncs the canvas drawing-buffer size to its CSS size only on a browser 'resize' event. On first load that
							// event may never fire, so the UI stays stretched until the tab moves to another monitor. Send it ourselves.
							static int webResizeSyncFrame = 0;
							if (webResizeSyncFrame < 120)
							{
								++webResizeSyncFrame;
								if (webResizeSyncFrame == 3 || webResizeSyncFrame == 60)
								{
									emscripten_run_script("window.dispatchEvent(new Event('resize'));");
								}
							}
#endif
#ifdef __ANDROID__
							std::lock_guard<std::mutex> lock(androidPendingRomsMutex);
							for (const std::string& pending : androidPendingRoms)
							{
								if (androidPendingRoms.size() == ONE)
								{
									auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), pending);
									if (it != recentlyOpenedList.end())
									{
										recentlyOpenedList.erase(it);
									}
									recentlyOpenedList.push_front(pending);
									if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) 
									{
										recentlyOpenedList.pop_back();
									}
								}
								dynamicDragNDropAndMenuSelect.push_back(pending);
							}
							androidPendingRoms.clear();
#endif

							if (pendingWindowScale != RESET)
							{
								int curW = 0, curH = 0;
								SDL_GetWindowSize(window, &curW, &curH);
								int newW = (curW * pendingWindowScale) / appliedWindowScale;
								int newH = (curH * pendingWindowScale) / appliedWindowScale;
								SDL_SetWindowSize(window, newW, newH);
								appliedWindowScale = pendingWindowScale;
								pendingWindowScale = RESET;
							}

#if (ENABLED_IMGUI_DEFAULT_THEME == NO)
							if (currentEmuTheme != previousEmuTheme)
							{
								setupThemes();
								previousEmuTheme = currentEmuTheme;
#if _WIN32
								SetDWMTitlebarColor(window, ImGui::GetStyle().Colors[ImGuiCol_WindowBg]);
#endif
							}
#endif
							SDL_SetWindowTitle(window, (appName + to_string_with_precision(io.Framerate, ONE)).c_str());
							_ACTUAL_FPS = io.Framerate;

							SDL_Event event;
							while (SDL_PollEvent(&event)) handleSDLEvent(event);

#ifdef __EMSCRIPTEN__
							if (false) // the browser already pauses rendering for hidden tabs; SDL's MINIMIZED flag can stay stuck (Firefox)
#else
							if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
#endif
							{
								SDL_Delay(10); RETURN;
							}

							// ---- Dear ImGui frame ---------------------------
							ImGui_ImplOpenGL3_NewFrame();
							ImGui_ImplSDL3_NewFrame();
#ifdef __ANDROID__
							{
								// Lay ImGui out inside the safe area only (re-queried every frame, so rotation just works)
								int winW = 0, winH = 0;
								SDL_GetWindowSize(window, &winW, &winH);
								// Curved-edge phones: keep the UI a fixed margin (logical units) away from the left/right edges.
								// Tune with mods._ANDROID_EDGE_MARGIN; mods._ANDROID_USE_SAFE_AREA=true uses SDL's cutout safe area instead.
								static const float androidEdgeMargin = config.get<float>("mods._ANDROID_EDGE_MARGIN", 32.0f);
								static const bool  androidUseSafeArea = config.get<bool>("mods._ANDROID_USE_SAFE_AREA", true);
								const int edgePx = (int)(androidEdgeMargin * androidUiScale);
								SDL_Rect safe = { 0, 0, winW, winH }; // full-bleed: backgrounds run edge to edge, only content is inset (DisplaySafeAreaPadding below)
								(void)edgePx;
								SDL_Rect queried = {};
								if (androidUseSafeArea && SDL_GetWindowSafeArea(window, &queried) && queried.w > 0 && queried.h > 0)
								{
									safe = queried;
								}
								androidSafeX = safe.x;
								androidSafeY = safe.y;
								io.DisplaySize = ImVec2((float)safe.w / androidUiScale, (float)safe.h / androidUiScale);
								io.DisplayFramebufferScale = ImVec2(androidUiScale, androidUiScale);
								{
									ImGuiStyle& touchStyle = ImGui::GetStyle();
									touchStyle.FramePadding = ImVec2(18.0f, 16.0f);
									touchStyle.ItemSpacing = ImVec2(18.0f, 22.0f);
									touchStyle.ItemInnerSpacing = ImVec2(10.0f, 8.0f);
									touchStyle.TouchExtraPadding = ImVec2(8.0f, 8.0f);
									touchStyle.ScrollbarSize = 24.0f;
									touchStyle.GrabMinSize = 24.0f;
									touchStyle.DisplaySafeAreaPadding = ImVec2(androidEdgeMargin, 0.0f); // moves the menu bar's items clear of the curved edge, bar background stays full-width
									gAndroidEdgeLogical = androidEdgeMargin;
								}
							}
#endif
							ImGui::NewFrame();
#ifdef __EMSCRIPTEN__
							{
								// First real mouse activity after the splash: tell the page the UI works, so its "not responding?" hint can close
								static bool webInputSeen = false;
								if (!webInputSeen && initScreen == NO && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || io.MouseDown[0]))
								{
									webInputSeen = true;
									EM_ASM({ if (window.masqInputOk) window.masqInputOk(); });
								}
							}
#endif
#ifdef __ANDROID__
							// Extend the menu bar colour into the edge margins so it still looks edge-to-edge
							{
								int winW = 0, winH = 0;
								SDL_GetWindowSize(window, &winW, &winH);
								const float leftM = (float)androidSafeX / androidUiScale;
								const float rightM = (float)(winW - androidSafeX) / androidUiScale - io.DisplaySize.x;
								const float barH = ImGui::GetFrameHeight();
								ImDrawList* edgeDraw = ImGui::GetBackgroundDrawList();
								const float topM = (float)androidSafeY / androidUiScale;
								edgeDraw->PushClipRect(ImVec2(-leftM, -topM), ImVec2(io.DisplaySize.x + rightM, io.DisplaySize.y), false);
								edgeDraw->AddRectFilled(ImVec2(-leftM, -topM), ImVec2(io.DisplaySize.x + rightM, 0.0f), ImGui::GetColorU32(ImGuiCol_MenuBarBg));
								const ImU32 barCol = ImGui::GetColorU32(ImGuiCol_MenuBarBg);
								edgeDraw->AddRectFilled(ImVec2(-leftM, 0.0f), ImVec2(0.0f, barH), barCol);
								edgeDraw->AddRectFilled(ImVec2(io.DisplaySize.x, 0.0f), ImVec2(io.DisplaySize.x + rightM, barH), barCol);
								edgeDraw->PopClipRect();
							}
#endif

							ImGuiDockNodeFlags dockSpaceFlags = ImGuiDockNodeFlags_AutoHideTabBar;
							if (!showUpdWin && !showAboutWin)
								dockSpaceFlags |= ImGuiDockNodeFlags_NoTabBar;
							ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), dockSpaceFlags);

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
							// Only show the prompt if it's the first boot AND the init splash screen is dismissed
							if (showBiosPrompt == YES && initScreen == NO)
							{
								ImGui::OpenPopup("Initial BIOS Setup");
							}

							ImVec2 center = ImGui::GetMainViewport()->GetCenter();
							ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

							if (ImGui::BeginPopupModal("Initial BIOS Setup", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking))
							{
								ImGui::Text("Welcome to Masquerade Emulator!");
								ImGui::Separator();
								ImGui::TextWrapped("To ensure the highest accuracy for Game Boy, Game Boy Color, and Game Boy Advance,");
								ImGui::TextWrapped("It is highly recommended to dump and provide the path to the official BIOS files now.");

								ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
								ImGui::TextWrapped("WARNING: If you skip this step, consoles which require BIOS will not work!");
								ImGui::PopStyleColor();
								ImGui::Separator();

								std::string gbPath = config.get<std::string>("gb_gbc._dmg_bios_location", "");
								std::string gbcPath = config.get<std::string>("gb_gbc._cgb_bios_location", "");
								std::string gbaPath = config.get<std::string>("gba._gba_bios_location", "");

								float btnWidth = 80.0f;
								// INCREASED WIDTH to prevent text cutoff
								float contentWidth = 650.0f;

								auto drawBiosRow = [&](const char* label, const std::string& path, ROM romType) {
									ImGui::Text("%s", label);
									ImGui::SameLine(100.0f);

									std::string displayPath = "Not Set";
									ImVec4 pathColor = ImVec4(0.6f, 0.6f, 0.6f, 1.0f);

									if (!path.empty())
									{
										pathColor = ImVec4(0.4f, 1.0f, 0.4f, 1.0f);
										try
										{
											// EXTRACT FILENAME ONLY: Removes absolute/relative paths entirely
											displayPath = std::filesystem::path(path).filename().string();
										}
										catch (const std::exception& e)
										{
											displayPath = "Valid Path Set";
											MASQ_UNUSED(e);
										}
									}

									ImGui::TextColored(pathColor, "%s", displayPath.c_str());

									ImGui::SameLine(contentWidth - btnWidth);
									if (ImGui::Button((std::string("Select##") + label).c_str(), ImVec2(btnWidth, 0)))
									{
										bootRomSelect(romType);
									}
									};

								drawBiosRow("GB BIOS:", gbPath, ROM::GAME_BOY);
								drawBiosRow("GBC BIOS:", gbcPath, ROM::GAME_BOY_COLOR);
								drawBiosRow("GBA BIOS:", gbaPath, ROM::GAME_BOY_ADVANCE);

								ImGui::Separator();

								ImGui::SetCursorPosX((contentWidth - 150.0f) * 0.5f);
								if (ImGui::Button("Finish & Continue", ImVec2(150.0f, 0)))
								{
									config.put("internal._first_boot_bios_prompt_done", "true");
									boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);

									showBiosPrompt = NO;
									ImGui::CloseCurrentPopup();
								}

								ImGui::EndPopup();
							}
#endif // !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)

							if (initScreen == NO)
							{
#ifdef __ANDROID__
								// Touch-sized menu: 1.4x text and roomier rows, applied only while the menu bar and its popups are submitted
								io.FontGlobalScale = 1.0f / androidUiScale;
								ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(28.0f, 26.0f));
								ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(28.0f, 34.0f));
								ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 16.0f));
#endif
								if (ImGui::BeginMainMenuBar())
								{
									// ---- File menu ----------------------------------
									if (ImGui::BeginMenu("File"))
									{
										if (ImGui::BeginMenu("Open Game Of Life##OpenGameOfLife", MASQ_ENABLE_GOL))
										{
											if (ImGui::MenuItem("Create New##CreateNew"))
											{
												dynamicDragNDropAndMenuSelect.push_back("dummy.gol");
#ifdef __EMSCRIPTEN__
												SavePersistentFSComplete = YES;
#endif
											}
											if (ImGui::MenuItem("Open GOL##OpenGOL")) romSelect(ROM::GAME_OF_LIFE);
											ImGui::EndMenu();
										}
										IMGUI_SEPARATOR_SKIP_ANDROID;
										if (ImGui::BeginMenu("Open Chip-8 Family##OpenChip-8 Family", MASQ_ENABLE_CHIP8))
										{
											auto menuOption = [&](const char* label, const char* key)
												{
													FLAG isTicked = to_bool(config.get<std::string>(key, "false")) == YES;
													if (ImGui::MenuItem(label, nullptr, isTicked))
													{
														config.put("chip8._chip8", CLEAR); 		
														config.put("chip8._chip8_tpd", CLEAR); 		
														config.put("chip8._chip8_fpd", CLEAR); 		
														config.put("chip8._chip8x", CLEAR);
														config.put("chip8._chip8x_tpd", CLEAR);
														config.put("chip8._chip8x_fpd", CLEAR);
														config.put("chip8._chip8e", CLEAR);
														config.put("chip8._chip10", CLEAR);
														config.put("chip8._chip48", CLEAR);
														config.put("chip8._modern_chip8", CLEAR); 
														config.put("chip8._schip_1p0", CLEAR); 
														config.put("chip8._schip_1p0_beta", CLEAR);
														config.put("chip8._schip_legacy", CLEAR);
														config.put("chip8._schip_modern", CLEAR);
														config.put("chip8._xo_chip", CLEAR);
														config.put(key, YES);
														boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
														romSelect(ROM::CHIP8);
													}
												};
											menuOption("Open Chip8", "chip8._chip8");
											menuOption("Open Chip8 TPD", "chip8._chip8_tpd");
											menuOption("Open Chip8 FPD", "chip8._chip8_fpd");
											menuOption("Open Chip8E", "chip8._chip8e");
											menuOption("Open Chip8X", "chip8._chip8x");
											menuOption("Open Chip8X TPD", "chip8._chip8x_tpd");
											menuOption("Open Chip8X FPD", "chip8._chip8x_fpd");
											menuOption("Open Chip10", "chip8._chip10");
											menuOption("Open Chip48", "chip8._chip48");
											menuOption("Open Modern-Chip8", "chip8._modern_chip8");
											menuOption("Open S-Chip (1.0)", "chip8._schip_1p0");
											menuOption("Open S-Chip (1.0 Beta)", "chip8._schip_1p0_beta");
											menuOption("Open S-Chip (Legacy)", "chip8._schip_legacy");
											menuOption("Open S-Chip (Modern)", "chip8._schip_modern");
											menuOption("Open XO-Chip", "chip8._xo_chip");
											ImGui::EndMenu();
										}
										IMGUI_SEPARATOR_SKIP_ANDROID;
										if (ImGui::MenuItem("Open Space Invaders##OpenSI", nullptr, false, MASQ_ENABLE_SI))
											romSelect(ROM::SPACE_INVADERS);
										if (ImGui::BeginMenu("Open Pacman/Ms Pacman##OpenPacman", MASQ_ENABLE_PACMAN))
										{
											if (ImGui::MenuItem("Open Midway/Namco Pacman##OpenPacmanVar")) romSelect(ROM::PAC_MAN);
											if (ImGui::MenuItem("Open Ms Pacman##OpenMsPacman"))            romSelect(ROM::MS_PAC_MAN);
											ImGui::EndMenu();
										}
										IMGUI_SEPARATOR_SKIP_ANDROID;
										if (ImGui::MenuItem("Open NES##OpenNES", nullptr, false, MASQ_ENABLE_NES))
											romSelect(ROM::NES);
										if (ImGui::BeginMenu("Open GB/GBC##OpenGB/GBC", MASQ_ENABLE_GBC))
										{
											if (ImGui::MenuItem("Open GB##OpenGB"))   romSelect(ROM::GAME_BOY);
											if (ImGui::MenuItem("Open GBC##OpenGBC")) romSelect(ROM::GAME_BOY_COLOR);
											ImGui::EndMenu();
										}
										if (ImGui::MenuItem("Open GBA##OpenGBA", nullptr, false, MASQ_ENABLE_GBA))
											romSelect(ROM::GAME_BOY_ADVANCE);
										IMGUI_SEPARATOR_SKIP_ANDROID;
										if (ImGui::BeginMenu("Open Recent##OpenRecent"))
										{
											if (recentlyOpenedList.empty())
											{
												ImGui::MenuItem("Nothing to display##Nothingtodisplay");
											}
											else
											{
												for (const auto& element : recentlyOpenedList)
												{
													if (ImGui::MenuItem(element.c_str()))
													{
														INFO("Opening : %s", element.c_str());
														std::string copyOfElement = element;
														auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), element);
														if (it != recentlyOpenedList.end()) recentlyOpenedList.erase(it);
														recentlyOpenedList.push_front(copyOfElement);
														if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) recentlyOpenedList.pop_back();

														std::string prefix = "/persistent/";
														if (copyOfElement.rfind(prefix, 0) == 0) copyOfElement.erase(0, prefix.length());
														dynamicDragNDropAndMenuSelect.push_back(copyOfElement);
#ifdef __EMSCRIPTEN__
														SavePersistentFSComplete = YES;
#endif
													}
												}
												IMGUI_SEPARATOR_SKIP_ANDROID;
												if (ImGui::MenuItem("Clear the recently opened item history##ClearHistory"))
													recentlyOpenedList.clear();
											}
											ImGui::EndMenu();
										}
										if (ImGui::MenuItem("Reset")) rebootNeededOnMenuClick = YES;
										if (ImGui::MenuItem("Quit"))
										{
#ifdef __EMSCRIPTEN__
											// Return to the home screen WITHOUT wiping stored ROMs/BIOS; wait for IndexedDB to finish saving first
											SavePersistentFSComplete = NO;
											savePersistentFS(onSavePersistentFSComplete);
											webQuitPending = YES;
#else
											done = YES;
#endif
										}
										ImGui::EndMenu();
									}

									// ---- Emulation menu -----------------------------
									if (ImGui::BeginMenu("Emulation"))
									{
										if (ImGui::BeginMenu("Bios"))
										{
											if (ImGui::BeginMenu("GB Bios##GBBios", MASQ_ENABLE_GBC))
											{
												if (ImGui::MenuItem("Load##GB Bios", NULL, NO)) bootRomSelect(ROM::GAME_BOY);
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GBC Bios##GBCBios", MASQ_ENABLE_GBC))
											{
												if (ImGui::MenuItem("Load##GBC Bios", NULL, NO)) bootRomSelect(ROM::GAME_BOY_COLOR);
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GBA Bios##GBABios", MASQ_ENABLE_GBA))
											{
												if (ImGui::MenuItem("Load##GBA Bios", NULL, NO)) bootRomSelect(ROM::GAME_BOY_ADVANCE);
												ImGui::EndMenu();
											}
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Audio"))
										{
											float volume = current_instance->getEmulationVolume();
											if (current_instance->getEmulationID() == EMULATION_ID::DEFAULT_ID)
											{
												ImGui::BeginDisabled();
												ImGui::SliderFloat("Volume", &volume, 0, 1);
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
													ImGui::SetTooltip("This setting is available only post game selection");
												ImGui::EndDisabled();
											}
											else
											{
												ImGui::SliderFloat("Volume", &volume, 0, 1);
											}
											current_instance->setEmulationVolume((float)volume);
											ImGui::Separator();
											if (ImGui::BeginMenu("Space Invaders##SpaceInvaders", MASQ_ENABLE_SI))
											{
												if (ImGui::BeginMenu("Load Space Invaders WAV##LoadSpaceInvadersWAV", inEnscriptenMode == NO))
												{
													const char* items[][2] = {
														{"UFO",         "UFO"},           {"Shot",         "Shot"},
														{"Player Dies", "PlayerDies"},    {"Invader Dies", "InvaderDies"},
														{"Fleet Move 1","FleetMovement1"},{"Fleet Move 2", "FleetMovement2"},
														{"Fleet Move 3","FleetMovement3"},{"Fleet Move 4", "FleetMovement4"},
														{"UFO Hit",     "UFOHit"}
													};
													size_t maxLabelLen = 0;
													for (auto& item : items) maxLabelLen = std::max(maxLabelLen, strlen(item[0]));
													for (auto& item : items)
													{
														char label[64];
														snprintf(label, sizeof(label), "%-*s", (int)maxLabelLen, item[0]);
														if (ImGui::MenuItem(label)) loadSIAudioWAV(item[1]);
													}
													ImGui::EndMenu();
												}
												ImGui::EndMenu();
											}
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Video"))
										{
											if (ImGui::MenuItem("Aspect Ratio##AspectRatio", NULL, maintainAspectRatio))
											{
												maintainAspectRatio = (maintainAspectRatio == YES ? NO : YES);
												config.put<FLAG>("mods._MAINTAIN_ASPECT_RATIO", maintainAspectRatio);
												boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
											}
											if (ImGui::BeginMenu("Shaders"))
											{
												static int selection = TO_INT(currEnVFilter);
												ImGui::RadioButton("Nearest", &selection, TO_INT(VIDEO_FILTERS::NEAREST_FILTER));
#ifdef __EMSCRIPTEN__
												ImGui::BeginDisabled();
#endif
												ImGui::RadioButton("Bilinear", &selection, TO_INT(VIDEO_FILTERS::BILINEAR_FILTER));
												ImGui::RadioButton("LCD", &selection, TO_INT(VIDEO_FILTERS::LCD_FILTER));
												ImGui::RadioButton("CRT", &selection, TO_INT(VIDEO_FILTERS::CRT_FILTER));
												if (selection == TO_INT(VIDEO_FILTERS::CRT_FILTER))
												{
													ImGui::SliderFloat("Hue Phase##NtscPhase", &ntscPhaseOffsetDegrees, -180.0f, 180.0f, "%.1f deg");
#if (ENABLE_SINGLE_PALETTE_NTSC_FILTER_DEBUG == YES)
													FLAG debugOn = (ntscDebugPaletteIndex >= 0);
													if (ImGui::Checkbox("Show Single Palette Entry##NtscDebugToggle", &debugOn))
													{
														ntscDebugPaletteIndex = debugOn ? 0 : -1;
													}
													if (debugOn)
													{
														ImGui::SliderInt("Palette Index##NtscDebugIndex", &ntscDebugPaletteIndex, 0, 63);
													}
#endif
												}
#ifdef __EMSCRIPTEN__
												ImGui::EndDisabled();
#endif
												if (currEnVFilter != (VIDEO_FILTERS)selection)
												{
													config.put<std::string>("mods._VIDEO_EFFECTS", vFiltersToConfig.at((VIDEO_FILTERS)selection));
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
												currEnVFilter = (VIDEO_FILTERS)selection;
												ImGui::EndMenu();
											}
											ImGui::Separator();
											if (ImGui::BeginMenu("NES", MASQ_ENABLE_NES))
											{
												if (ImGui::BeginMenu("TV Mode"))
												{
													if (ImGui::MenuItem("Auto-Detect", nullptr,forceNTSC == NO && forcePAL == NO))
													{
														forceNTSC = NO;
														forcePAL = NO;
														config.put<std::string>("nes._force_ntsc", "false");
														config.put<std::string>("nes._force_pal", "false");
													}
													if (ImGui::MenuItem("NTSC", nullptr, forceNTSC == YES))
													{
														forceNTSC = YES;
														forcePAL = NO;
														config.put<std::string>("nes._force_ntsc", "true");
														config.put<std::string>("nes._force_pal", "false");
													}
													if (ImGui::MenuItem("PAL", nullptr, forcePAL == YES))
													{
														forceNTSC = NO;
														forcePAL = YES;
														config.put<std::string>("nes._force_ntsc", "false");
														config.put<std::string>("nes._force_pal", "true");
													}
													ImGui::EndMenu();
												}

												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GB", MASQ_ENABLE_GBC))
											{
												if (ImGui::BeginMenu("GB Color Palette##gb_palette_menu"))
												{
													static int selection = TO_INT(currEnGbPalette);
													ImGui::RadioButton("GearBoy", &selection, TO_INT(PALETTE_ID::PALETTE_1));
													ImGui::RadioButton("Black/White", &selection, TO_INT(PALETTE_ID::PALETTE_2));
													ImGui::RadioButton("SameBoy", &selection, TO_INT(PALETTE_ID::PALETTE_3));
													ImGui::RadioButton("BGB", &selection, TO_INT(PALETTE_ID::PALETTE_4));
													if (currEnGbPalette != (PALETTE_ID)selection)
													{
														config.put<std::string>("gb_gbc._force_gb_palette", gbPaletteIDToConfig.at((PALETTE_ID)selection));
														boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
													}
													currEnGbPalette = (PALETTE_ID)selection;
													ImGui::EndMenu();
												}
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GBC", MASQ_ENABLE_GBC))
											{
												static FLAG isTicked = to_bool(config.get<std::string>("gb_gbc._enable_cgb_color_correction", "true"));
												if (ImGui::MenuItem("GBC Color Correction", "C", isTicked))
												{
													isTicked = !isTicked;
													config.put("gb_gbc._enable_cgb_color_correction", isTicked);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
													currEnGbcPalette = ((currEnGbcPalette == PALETTE_ID::PALETTE_1) ? PALETTE_ID::PALETTE_2 : PALETTE_ID::PALETTE_1);
												}
												ImGui::EndMenu();
											}
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Input"))
										{
											if (ImGui::MenuItem("Accurate Input Sampling", NULL, accurateInputSampling))
											{
												accurateInputSampling = (accurateInputSampling == YES ? NO : YES);
												_ENABLE_ACCURATE_INPUT_SAMPLING = accurateInputSampling;
												config.put<FLAG>("mods._ENABLE_ACCURATE_INPUT_SAMPLING", accurateInputSampling);
												boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
											}
											if (ImGui::IsItemHovered()) ImGui::SetTooltip("Some ROMs like \"tellinglys\" needs this to be enabled");
											ImGui::Separator();
											if (ImGui::BeginMenu("NES", MASQ_ENABLE_NES))
											{
												if (ImGui::MenuItem("Enable Zapper##EnableZapper", NULL, enableZapper))
												{
													enableZapper = (enableZapper == YES ? NO : YES);
													SDL_SetWindowMouseGrab(window, enableZapper == YES);
												}
												if (ImGui::MenuItem("Zapper Debug Overlay##ZapperDebugOverlay", NULL, showZapperDebugOverlay, enableZapper))
												{
													showZapperDebugOverlay = (showZapperDebugOverlay == YES ? NO : YES);
												}
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GBC", MASQ_ENABLE_GBC))
											{
												if (ImGui::MenuItem("Scan Barcode##ScanBarcode"))
												{
													if (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
													{
														barcodeWindowOpen = YES;
													}
												}
												ImGui::EndMenu();
											}
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Reset"))
										{
											if (ImGui::MenuItem("GB/GBC##Reset", NULL, NO, NO))
											{
												;
											}
											if (ImGui::MenuItem("NES##Reset", NULL, NO, MASQ_ENABLE_NES))
											{
												nesReset = YES;
											}
											if (ImGui::MenuItem("GBA##Reset", NULL, NO, NO))
											{
												;
											}
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Other Settings"))
										{
											if (ImGui::BeginMenu("Game Of Life", MASQ_ENABLE_GOL))
											{
												if (ImGui::BeginMenu("Boundary Condition"))
												{
													static FLAG isTicked = to_bool(config.get<std::string>("gameoflife._is_torroidal"));
													if (ImGui::MenuItem("Torroidal", NULL, isTicked))
													{
														isTicked = !isTicked;
														config.put("gameoflife._is_torroidal", isTicked);
														boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
													}
													ImGui::EndMenu();
												}
												if (ImGui::IsItemHovered()) ImGui::SetTooltip("Needs restart to take effect");
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("Chip8 Family##Chip8Family", MASQ_ENABLE_CHIP8))
											{
												static FLAG isTicked = to_bool(config.get<std::string>("chip8._enable_c8_db", "false"));
												if (ImGui::MenuItem("Enable ROM Database##EnableROMDatabase", NULL, isTicked))
												{
													isTicked = !isTicked;
													config.put("chip8._enable_c8_db", isTicked);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("Space Invaders##SpaceInvaders", MASQ_ENABLE_SI))
											{
												static FLAG DIP[FOUR] = {
													to_bool(config.get<std::string>("spaceinvaders._DIP3", "true")),
													to_bool(config.get<std::string>("spaceinvaders._DIP5", "true")),
													to_bool(config.get<std::string>("spaceinvaders._DIP6", "true")),
													to_bool(config.get<std::string>("spaceinvaders._DIP7", "true"))
												};
												static const STATE8 DIPLUT[4] = { 3, 5, 6, 7 };
												FLAG wasClicked = NO;
												for (INC8 ii = RESET; ii < (INC8)sizeof(DIP); ii++)
													if (ImGui::Checkbox(("DIP" + std::to_string(DIPLUT[ii])).c_str(), &DIP[ii])) wasClicked = YES;
												if (wasClicked)
												{
													config.put("spaceinvaders._DIP3", DIP[ZERO]); config.put("spaceinvaders._DIP5", DIP[ONE]);
													config.put("spaceinvaders._DIP6", DIP[TWO]);  config.put("spaceinvaders._DIP7", DIP[THREE]);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("NES##NESFamily", MASQ_ENABLE_NES))
											{
												static FLAG isTicked = to_bool(config.get<std::string>("nes._enable_nes_db", "false"));
												if (ImGui::MenuItem("Enable ROM Database##EnableROMDatabase2", NULL, isTicked))
												{
													isTicked = !isTicked;
													config.put("nes._enable_nes_db", isTicked);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
												ImGui::EndMenu();
											}
											if (ImGui::BeginMenu("GB##GBFamily", MASQ_ENABLE_GBC))
											{
												static FLAG isCgbTicked = to_bool(config.get<std::string>("gb_gbc._force_gbc_for_gb", "false"));
												static FLAG isSgbTicked = to_bool(config.get<std::string>("gb_gbc._force_sgb", "false"));

												if (ImGui::MenuItem("CGB Mode", NULL, isCgbTicked))
												{
													isCgbTicked = !isCgbTicked;
													config.put("gb_gbc._force_gbc_for_gb", isCgbTicked);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
												if (ImGui::MenuItem("SGB Mode", NULL, isSgbTicked))
												{
													isSgbTicked = !isSgbTicked;
													config.put("gb_gbc._force_sgb", isSgbTicked);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}

												if (current_instance && current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
												{
													ImGui::Separator();
													FLAG showViewer = (showSgbTimingViewer == YES);
													if (ImGui::MenuItem("SGB Timing Diagram Viewer", NULL, &showViewer))
													{
														showSgbTimingViewer = showViewer ? YES : NO;
													}
												}

												ImGui::EndMenu();
											}
											ImGui::Separator();
											if (ImGui::BeginMenu("Scale", YES))
											{
												static int scaleSelection = _XSCALE;
												const char* scaleLabels[FOUR] = { "1X", "2X", "3X", "4X" };
												FLAG scaleChanged = NO;
												for (INC8 ii = RESET; ii < FOUR; ii++)
												{
													if (ImGui::RadioButton(scaleLabels[ii], &scaleSelection, ii + 1))
														scaleChanged = YES;
												}
#ifndef __EMSCRIPTEN__
												if (scaleChanged == YES)
												{
													_XSCALE = scaleSelection;
													config.put("mods._XSCALE", _XSCALE);
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
													pendingWindowScale = scaleSelection;
												}
#else
												MASQ_UNUSED(scaleChanged);
#endif
												ImGui::EndMenu();
											}
											ImGui::EndMenu();
										}
										ImGui::EndMenu();
									}

									// ---- Option menu --------------------------------
									if (ImGui::BeginMenu("Option"))
									{
										ImGui::MenuItem("Log Configuration##LogConfiguration", NULL, NO, NO);
										if (ImGui::MenuItem("Console##LoggerConsole", NULL, showLoggerWin))
										{
											showLoggerWin = (showLoggerWin == NO) ? YES : NO;
										}
										if (current_instance->getEmulationID() == EMULATION_ID::DEFAULT_ID)
										{
											ImGui::MenuItem("Debugger", NULL, NO, DISABLED);
											if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
												ImGui::SetTooltip("This setting is available only post game selection");
										}
										else
										{
											if (ImGui::BeginMenu("Debugger"))
											{
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Coming soon");
												ImGui::MenuItem("GBA", NULL, NO, DISABLED);
#if MASQ_ENABLE_GBC
												if (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
												{
													GBc_t* gbc = static_cast<GBc_t*>(current_instance);
													if (ImGui::MenuItem("GB-GBC", NULL, gbc->gbcDebugger.windowOpen))
														gbc->gbcDebugger.windowOpen = (gbc->gbcDebugger.windowOpen == NO) ? YES : NO;
												}
												else
#endif
												{
													ImGui::MenuItem("GB-GBC", NULL, NO, DISABLED);
													if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
														ImGui::SetTooltip("Please load a GB/GBC ROM");
												}
#if MASQ_ENABLE_NES
												if (current_instance->getEmulationID() == EMULATION_ID::NES_ID)
												{
													NES_t* nes = static_cast<NES_t*>(current_instance);
													if (ImGui::MenuItem("NES", NULL, nes->nesDebugger.windowOpen))
														nes->nesDebugger.windowOpen = (nes->nesDebugger.windowOpen == NO) ? YES : NO;
												}
												else
#endif
												{
													ImGui::MenuItem("NES", NULL, NO, DISABLED);
													if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) 
														ImGui::SetTooltip("Please load a NES ROM");
												}
												ImGui::MenuItem("Pac-Man", NULL, NO, DISABLED);
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Coming soon");
												ImGui::MenuItem("Space Invaders", NULL, NO, DISABLED);
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Coming soon");
												ImGui::MenuItem("CHIP-8", NULL, NO, DISABLED);
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Coming soon");
												ImGui::EndMenu();
											}
										}
										if (ImGui::BeginMenu("Statistics"))
										{
#if MASQ_GBA_SCHEDULER_STATS_UI
#if MASQ_ENABLE_GBA
											if (current_instance->getEmulationID() == EMULATION_ID::GBA_ID)
											{
												GBA_t* gbaStats = static_cast<GBA_t*>(current_instance);
												if (ImGui::MenuItem("Scheduler", NULL, gbaStats->schedulerStatsWindowOpen))
													gbaStats->schedulerStatsWindowOpen = (gbaStats->schedulerStatsWindowOpen == NO) ? YES : NO;
											}
											else
#endif
											{
												ImGui::MenuItem("Scheduler", NULL, NO, DISABLED);
												if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
													ImGui::SetTooltip("Please load a GBA ROM");
											}
#else
											ImGui::MenuItem("Scheduler", NULL, NO, DISABLED);
#endif // MASQ_GBA_SCHEDULER_STATS_UI
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Cheats"))
										{
											// The hub only draws for NES, GB/GBC and GBA games, so say so instead of opening an invisible window
											const EMULATION_ID cheatEmulationID = current_instance->getEmulationID();
											const bool cheatsAvailable = (cheatEmulationID == EMULATION_ID::NES_ID) || (cheatEmulationID == EMULATION_ID::GB_GBC_ID) || (cheatEmulationID == EMULATION_ID::GBA_ID);
											if (ImGui::MenuItem(showCheatWin == NO ? "Open Cheat Hub" : "Close Cheat Hub", NULL, false, cheatsAvailable))
												showCheatWin = (showCheatWin == NO) ? YES : NO;
											if (!cheatsAvailable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
												ImGui::SetTooltip("Please load a NES, GB/GBC or GBA ROM");
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Load/Save"))
										{
											static FLAG isQLSTicked = to_bool(config.get<std::string>("mods._ENABLE_QUICK_SAVE", "true"));
											static FLAG isBESSTicked = to_bool(config.get<std::string>("mods._ENABLE_BESS_FORMAT", "false"));
											if (ImGui::MenuItem("Enable Save States", NULL, isQLSTicked))
											{
												isQLSTicked = !isQLSTicked; _ENABLE_QUICK_SAVE = isQLSTicked;
												config.put("mods._ENABLE_QUICK_SAVE", isQLSTicked);
												boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
											}
											if (ImGui::MenuItem("Enable BESS Format", NULL, isBESSTicked && _ENABLE_QUICK_SAVE))
											{
												isBESSTicked = !isBESSTicked; _ENABLE_BESS_FORMAT = isBESSTicked && _ENABLE_QUICK_SAVE;
												config.put("mods._ENABLE_BESS_FORMAT", isBESSTicked);
												boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
											}
											if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
												ImGui::SetTooltip("This setting is available only if Save States are enabled");
											ImGui::EndMenu();
										}
#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
										FLAG isNetworkOptionEnabled = YES;
#else
										FLAG isNetworkOptionEnabled = NO;
#endif // !__RPI_PICO__ && !__EMSCRIPTEN__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 
#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
										FLAG isCameraOptionEnabled = (camera_success == YES);
#else
										FLAG isCameraOptionEnabled = NO;
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 
										if (ImGui::BeginMenu("Network", isNetworkOptionEnabled))
										{
#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__)&& !defined(__ANDROID__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
											const LinkConnectionState connectionState = linkSession.getConnectionState();
											const FLAG connected = connectionState == LinkConnectionState::CONNECTED || connectionState == LinkConnectionState::LINK_READY;
											const FLAG linkReady = connectionState == LinkConnectionState::LINK_READY;
											if (ImGui::MenuItem("Connect...", nullptr, false, !connected))
											{
												networkUI.showConnectPopup = YES;
											}
											if (ImGui::MenuItem("Disconnect", nullptr, false, connected))
											{
												linkSession.disconnect();
												networkUI.showTestConsole = NO;
											}
											switch (connectionState)
											{
											case LinkConnectionState::DISCONNECTED:
												ImGui::TextDisabled("Status: Disconnected");
												BREAK;
											case LinkConnectionState::CONNECTING:
												ImGui::Text("Status: Connecting...");
												BREAK;
											case LinkConnectionState::CONNECTED:
												ImGui::Text("Status: Connected");
												BREAK;
											case LinkConnectionState::LINK_READY:
												ImGui::Text("Status: Link Ready");
												BREAK;
											}
											if (connected)
											{
												ImGui::Text("Slot: %u", linkSession.getAssignedSlot());
												ImGui::Text("Peers: %u", linkSession.getPeerCount());
											}
											if (ImGui::MenuItem("Test Console...", nullptr, false, linkReady))
											{
												networkUI.showTestConsole = YES;
											}
#endif // !__RPI_PICO__ && !__EMSCRIPTEN__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Camera", isCameraOptionEnabled))
										{
#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)
											// 1. Simple toggle to open/close the camera window panel
											if (ImGui::MenuItem("Show Camera Viewport", nullptr, &show_camera_hardware_window))
											{
												// Window state toggles automatically via pointer reference
											}

#if MASQ_ENABLE_GBC
											if (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
											{
												GBc_t* gbc = static_cast<GBc_t*>(current_instance);
												FLAG showCaptureStages =(gbc->show_gbc_capture_stages_window == YES);
												if (ImGui::Checkbox("GB/GBC Capture: All Stages", &showCaptureStages))
												{
													gbc->show_gbc_capture_stages_window = showCaptureStages ? YES : NO;
												}
												// Slider for the user-defined exposure divisor
												// Range set from min 0x0030 (48) to max 0xFFFF (65535)
												int exposure_divisor = gbc->cam_exposure_divisor;
												if (ImGui::SliderInt("Exposure Scaling Divisor", &exposure_divisor, 0x0030, 0xFFFF, "0x%04X"))
												{
													gbc->cam_exposure_divisor = exposure_divisor;
												}
												// Percentage of the genuine Game Boy Camera capture duration to simulate.
												// 100% = genuine hardware timing.
												// 0%   = instant capture.
												int percent = gbc->camera_capture_timing_percent;
												if (ImGui::SliderInt("Capture Timing", &percent, 0, 100, "%d%%"))
												{
													gbc->camera_capture_timing_percent = percent;
												}
											}
#endif // MASQ_ENABLE_GBC

											if (camera != nullptr)
											{
												if (ImGui::MenuItem("Disconnect Camera"))
												{
													SDL_CloseCamera(camera);
													camera = nullptr;
													camera_id = 0;
													show_camera_hardware_window = NO;
													camera_connected = NO;
												}
											}

											ImGui::TextDisabled("Available Devices:");

											if (!devices || devcount == 0)
											{
												ImGui::TextDisabled("  No cameras detected");
											}
											else
											{
												// Loop through the array populated during initialization
												for (int i = 0; i < devcount; i++)
												{
													const SDL_CameraID device = devices[i];
													const char* name = SDL_GetCameraName(device);

													// Check if this device is the one currently opened
													// (You can track this by comparing against a global active_id)
													bool is_current = (camera != nullptr && camera_id == device);

													if (ImGui::MenuItem(name, nullptr, is_current))
													{
														// If they click a different camera, switch to it
														if ((camera_id != device) || camera_connected == NO)
														{
															if (camera != nullptr)
															{
																SDL_CloseCamera(camera);
															}

															camera_id = device;
															camera_connected = YES;

															// Called cleanly without dragging an old renderer handle
															FLAG haveSpec = PickCameraSpec(camera_id, &spec);
															camera = SDL_OpenCamera(camera_id, haveSpec == YES ? &spec : NULL);
															current_instance->resetCamera(camera);
														}
													}
												}
											}
#endif  // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE 
											ImGui::EndMenu();
										}
										if (ImGui::BeginMenu("Theme"))
										{
											const char* themes[] = { "Dark", "Light", "Black", "Phosphor"};
											for (int i = 0; i < IM_ARRAYSIZE(themes); i++)
											{
												if (ImGui::MenuItem(themes[i], NULL, currentEmuTheme == i))
												{
													currentEmuTheme = i;
													config.put<std::string>("mods._EMULATOR_THEME", emuThemesToConfig.at((EMULATOR_THEME)i));
													boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
												}
											}
											ImGui::EndMenu();
										}
										ImGui::EndMenu();
									}

									// ---- Help menu ----------------------------------
									if (ImGui::BeginMenu("Help"))
									{
										if (ImGui::MenuItem("Masquerade-OTA for updates!##OTA")) showUpdWin = YES;
										IMGUI_SEPARATOR_SKIP_ANDROID;
										if (ImGui::MenuItem("About")) showAboutWin = YES;
										ImGui::EndMenu();
									}

									ImGui::EndMainMenuBar();
								} // BeginMainMenuBar
#ifdef __ANDROID__
								ImGui::PopStyleVar(3);
								io.FontGlobalScale = 1.0f / (androidUiScale * 1.4f);
#endif
#ifdef __ANDROID__
								if (ENABLED)
								{
									static const EmuKey androidPadKeys[8] = { EmuKey::UP, EmuKey::DOWN, EmuKey::LEFT, EmuKey::RIGHT, EmuKey::A, EmuKey::B, EmuKey::START, EmuKey::SELECT };
									static bool         androidPadPrev[8] = {};
									static const bool   androidTouchControls = config.get<bool>("mods._ANDROID_TOUCH_CONTROLS", true);

									bool padNow[8] = {};
									const bool padActive = androidTouchControls
										&& current_instance->getEmulationID() != EMULATION_ID::DEFAULT_ID
										&& !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);

									const float  W = io.DisplaySize.x, H = io.DisplaySize.y;
									const ImVec2 dpadC(150.0f, H - 190.0f);
									const float  dpadR = 110.0f;
									const float  arm = dpadR * 0.36f;
									const ImVec2 btnB(W - 270.0f, H - 120.0f);
									const ImVec2 btnA(W - 130.0f, H - 210.0f);
									const float  btnR = 62.0f;
									const ImVec2 selMin(W * 0.5f - 126.0f, H - 96.0f), selMax(W * 0.5f - 16.0f, H - 44.0f);
									const ImVec2 staMin(W * 0.5f + 16.0f, H - 96.0f), staMax(W * 0.5f + 126.0f, H - 44.0f);

									if (padActive)
									{
										for (const auto& f : androidFingers)
										{
											const ImVec2 p = f.second;
											const float dx = p.x - dpadC.x, dy = p.y - dpadC.y;
											if (dx * dx + dy * dy < (dpadR * 1.7f) * (dpadR * 1.7f))
											{
												if (dy < -0.35f * dpadR) padNow[0] = true;
												if (dy > 0.35f * dpadR) padNow[1] = true;
												if (dx < -0.35f * dpadR) padNow[2] = true;
												if (dx > 0.35f * dpadR) padNow[3] = true;
											}
											auto inCircle = [&](const ImVec2& c)
												{
													const float ax = p.x - c.x, ay = p.y - c.y;
													RETURN ax * ax + ay * ay < (btnR * 1.3f) * (btnR * 1.3f);
												};
											if (inCircle(btnA)) padNow[4] = true;
											if (inCircle(btnB)) padNow[5] = true;
											if (p.x >= staMin.x && p.x <= staMax.x && p.y >= staMin.y - 12.0f && p.y <= staMax.y + 12.0f) padNow[6] = true;
											if (p.x >= selMin.x && p.x <= selMax.x && p.y >= selMin.y - 12.0f && p.y <= selMax.y + 12.0f) padNow[7] = true;
										}
									}

									for (int i = 0; i < 8; ++i)
									{
										if (padNow[i] != androidPadPrev[i])
										{
											current_instance->onKeyEvent(androidPadKeys[i], padNow[i] ? EmuKeyAction::PRESSED : EmuKeyAction::RELEASED);
											androidPadPrev[i] = padNow[i];
										}
									}

									if (padActive)
									{
										ImDrawList* dl = ImGui::GetForegroundDrawList();
										const ImU32 cIdle = IM_COL32(255, 255, 255, 70);
										const ImU32 cDown = IM_COL32(255, 255, 255, 150);
										const ImU32 cLine = IM_COL32(255, 255, 255, 120);
										const ImU32 cText = IM_COL32(255, 255, 255, 220);

										// D-pad: plus shape, pressed arm highlighted
										dl->AddRectFilled(ImVec2(dpadC.x - dpadR, dpadC.y - arm), ImVec2(dpadC.x + dpadR, dpadC.y + arm), cIdle, 14.0f);
										dl->AddRectFilled(ImVec2(dpadC.x - arm, dpadC.y - dpadR), ImVec2(dpadC.x + arm, dpadC.y + dpadR), cIdle, 14.0f);
										if (padNow[0]) dl->AddRectFilled(ImVec2(dpadC.x - arm, dpadC.y - dpadR), ImVec2(dpadC.x + arm, dpadC.y - arm), cDown, 14.0f);
										if (padNow[1]) dl->AddRectFilled(ImVec2(dpadC.x - arm, dpadC.y + arm), ImVec2(dpadC.x + arm, dpadC.y + dpadR), cDown, 14.0f);
										if (padNow[2]) dl->AddRectFilled(ImVec2(dpadC.x - dpadR, dpadC.y - arm), ImVec2(dpadC.x - arm, dpadC.y + arm), cDown, 14.0f);
										if (padNow[3]) dl->AddRectFilled(ImVec2(dpadC.x + arm, dpadC.y - arm), ImVec2(dpadC.x + dpadR, dpadC.y + arm), cDown, 14.0f);

										auto label = [&](const ImVec2& c, const char* s, float size)
											{
												const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, s);
												dl->AddText(ImGui::GetFont(), size, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), cText, s);
											};

										dl->AddCircleFilled(btnA, btnR, padNow[4] ? cDown : cIdle, 48);
										dl->AddCircle(btnA, btnR, cLine, 48, 3.0f);
										label(btnA, "A", 30.0f);
										dl->AddCircleFilled(btnB, btnR, padNow[5] ? cDown : cIdle, 48);
										dl->AddCircle(btnB, btnR, cLine, 48, 3.0f);
										label(btnB, "B", 30.0f);

										dl->AddRectFilled(selMin, selMax, padNow[7] ? cDown : cIdle, 24.0f);
										dl->AddRect(selMin, selMax, cLine, 24.0f, 0, 3.0f);
										label(ImVec2((selMin.x + selMax.x) * 0.5f, (selMin.y + selMax.y) * 0.5f), "SELECT", 20.0f);
										dl->AddRectFilled(staMin, staMax, padNow[6] ? cDown : cIdle, 24.0f);
										dl->AddRect(staMin, staMax, cLine, 24.0f, 0, 3.0f);
										label(ImVec2((staMin.x + staMax.x) * 0.5f, (staMin.y + staMax.y) * 0.5f), "START", 20.0f);
									}
								}
#endif
								// ---- Emulation window ----------------------------
								ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 0.5f * ImGui::GetStyle().ScrollbarSize);
								ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
								if (focusEmuWindowOnStartup)
								{
									ImGui::SetNextWindowFocus();
									focusEmuWindowOnStartup = NO;
								}

								ImGui::Begin(emuWindow.c_str(), &showEmuWin,
									ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
									ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
									ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize);

								// Exact screen-space rect of the rendered emu framebuffer (used for zapper mouse mapping)
								ImVec2 renderedImagePos = ImVec2(0.0f, 0.0f);
								ImVec2 renderedImageSize = ImVec2(0.0f, 0.0f);

								if (maintainAspectRatio == NO || current_instance->getEmulationID() == EMULATION_ID::DEFAULT_ID)
								{
									if (current_instance->getEmulationID() == EMULATION_ID::DEFAULT_ID)
									{
										// --- Recently-played home screen ---------
										{
											const char* header = "Load Recently Played Game";
											ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
											float headerTopSpace = 10.0f;
											if (showUpdWin || showAboutWin || showLoggerWin) headerTopSpace *= 2.0f;
											const float homeHeroHeight = (ImGui::GetContentRegionAvail().y > 340.0f) ? MasqHomeHeroHeight() : 0.0f; // compact windows keep the old look
											headerTopSpace += homeHeroHeight;
											ImGui::Dummy(ImVec2(0.0f, headerTopSpace));

											ImDrawList* drawList = ImGui::GetWindowDrawList();
											ImVec2      winPos = ImGui::GetWindowPos();
											ImVec2      shiftedPos = { winPos.x, winPos.y + headerTopSpace };
											ImVec2      winSize = ImGui::GetWindowSize();
											ImVec2      winMax = { shiftedPos.x + winSize.x, shiftedPos.y + winSize.y };

											drawList->AddRectFilled(winPos, winMax, ImGui::GetColorU32(ImGuiCol_ChildBg));
											if (homeHeroHeight > 0.0f)
											{
												MasqDrawHomeHero(winPos, winSize.x, homeHeroHeight, "Masquerade", "Multi-system emulator", VERSION);
											}

											ImVec2 textSize = ImGui::CalcTextSize(header);
											float  headerHeight = textSize.y + ImGui::GetStyle().FramePadding.y * 2.0f;
											ImVec2 headerMax = { shiftedPos.x + winSize.x, shiftedPos.y + headerHeight };
											drawList->AddRectFilled(shiftedPos, headerMax, ImGui::GetColorU32(ImGuiCol_TitleBgActive));
											drawList->AddText({ shiftedPos.x + ImGui::GetStyle().FramePadding.x * 2.0f, shiftedPos.y + ImGui::GetStyle().FramePadding.y },
												ImGui::GetColorU32(ImGuiCol_Text), header);
											ImGui::Dummy(ImVec2(0.0f, headerHeight));
											ImGui::PopStyleVar();
										}

										ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyle().Colors[ImGuiCol_ChildBg]);
										ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
										ImGui::BeginChild("##Child1", ImGui::GetContentRegionAvail());

										if (recentlyOpenedList.empty())
										{
											// Friendly empty state instead of one dim line
											{
												const char* emptyTitle = "No recent games yet";
												const char* emptyHint = "Drop a ROM onto this window, or open one from the File menu";
												const float emptyWidth = ImGui::GetContentRegionAvail().x;
												float titleX = (emptyWidth - ImGui::CalcTextSize(emptyTitle).x) * 0.5f;
												float hintX = (emptyWidth - ImGui::CalcTextSize(emptyHint).x) * 0.5f;
												ImGui::SetCursorPosY(ImGui::GetStyle().FramePadding.y + 18.0f);
												ImGui::SetCursorPosX((titleX > 8.0f) ? titleX : 8.0f);
												ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", emptyTitle);
												ImGui::SetCursorPosX((hintX > 8.0f) ? hintX : 8.0f);
												ImGui::TextDisabled("%s", emptyHint);
											}
										}

										int ii = RESET;
										static FLAG isHoveringOverPath[_MAX_RECENTLY_USED_LIST_SIZE] = { NO };
										const FLAG  displayX = NO;

										for (auto it = recentlyOpenedList.begin(); it != recentlyOpenedList.end(); )
										{
											FLAG itemSelected = NO;
											const std::filesystem::path filePath = it->c_str();

											const char* romType = "Unknown";
											std::string ext = filePath.extension().string();
											if (ext == ".gba") romType = "GBA";
											else if (ext == ".gbc") romType = "GBC";
											else if (ext == ".gb")  romType = "GB";
											else if (ext == ".nes") romType = "NES";
											else if (ext == ".ch8") romType = "CH8";

											if (strcmp(romType, "Unknown") == 0)
											{
												++it; CONTINUE;
											}

											ImGui::PushID(ii);
											ImVec2 rowStartPos = ImGui::GetCursorPos();
											// One highlight rect for the whole row, drawn BEHIND the row's widgets from last frame's hover state and height.
											// (The old code stacked three translucent rects whose edges did not line up: seams and bright bands, most visible in Phosphor.)
											static float rowHeightCache[_MAX_RECENTLY_USED_LIST_SIZE] = { 0.0f };
											const ImVec2 rowTopLeft = ImGui::GetCursorScreenPos();
											const float  rowWidth = ImGui::GetContentRegionAvail().x;
											if (isHoveringOverPath[ii] == YES && rowHeightCache[ii] > 0.0f)
											{
												ImGui::GetWindowDrawList()->AddRectFilled(rowTopLeft, ImVec2(rowTopLeft.x + rowWidth, rowTopLeft.y + rowHeightCache[ii]), ImGui::GetColorU32(ImGuiCol_HeaderHovered));
											}
											FLAG   hoverOverGameType = NO;
											float  leftOffset = 40.0f;

											// Game-type label
											{
												ImVec2 romTypeSize = ImGui::CalcTextSize(romType);
												ImVec2 gameTypeBtn = { leftOffset, romTypeSize.y * 2.5f };
												ImGui::InvisibleButton(("##gameType_hover_zone_" + std::to_string(ii)).c_str(), gameTypeBtn);
												if (ImGui::IsItemHovered())
												{
													hoverOverGameType = YES;
													if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
													{
														dynamicDragNDropAndMenuSelect.push_back(filePath.string()); itemSelected = YES;
													}
													else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
													{
														it = recentlyOpenedList.erase(it); ImGui::PopID(); CONTINUE;
													}
												}
												ImGui::SetCursorPosX(rowStartPos.x + ImGui::GetStyle().FramePadding.x * 2.0f);
												ImGui::SetCursorPosY(rowStartPos.y + romTypeSize.y * 0.5f + ImGui::GetStyle().FramePadding.y);
												MasqDrawSystemChip(romType, leftOffset);
											}

											// File-name selectable
											ImGui::SetCursorPos(rowStartPos);
											ImVec2 xSize = ImGui::CalcTextSize("X");
											float  deleteButtonW = xSize.x;
											ImGui::SetCursorPosX(ImGui::GetCursorStartPos().x + leftOffset);
											float selectableWidth = displayX == NO
												? ImGui::GetContentRegionAvail().x
												: ImGui::GetContentRegionAvail().x - deleteButtonW - 10.0f;

											{
												ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.0f, 0.0f, 0.0f, 0.0f)); // the row highlight is drawn behind the row instead
												ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
												ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
												if (ImGui::Selectable((filePath.stem().string() + "##file").c_str(), false, 0, ImVec2(selectableWidth, 0)))
												{
													dynamicDragNDropAndMenuSelect.push_back(filePath.string()); itemSelected = YES;
												}
												ImGui::PopStyleColor(3);
												if (ImGui::IsItemHovered() || hoverOverGameType == YES)
												{
													isHoveringOverPath[ii] = YES;
													if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
													{
														it = recentlyOpenedList.erase(it); ImGui::PopID(); CONTINUE;
													}
												}
												else
												{
													isHoveringOverPath[ii] = NO;
												}
											}

											ImVec2 posSelectable = ImGui::GetItemRectMin();
											ImVec2 sizeSelectable = ImGui::GetItemRectSize();
											ImVec4 colorSelectable = ImGui::GetStyleColorVec4(ImGuiCol_HeaderHovered);

											// Path label
											{
												ImGui::SetCursorPosX(ImGui::GetCursorStartPos().x + leftOffset);
												ImVec2 pathInvbuttonPos = ImGui::GetCursorScreenPos();
												ImVec2 pathInvButton = ImGui::CalcTextSize(filePath.string().c_str());
												pathInvButton.x = ImGui::GetContentRegionAvail().x;
												ImGui::InvisibleButton(("##path_hover_zone_" + std::to_string(ii)).c_str(), pathInvButton);
												if (ImGui::IsItemHovered())
												{
													isHoveringOverPath[ii] = YES;
													if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
													{
														dynamicDragNDropAndMenuSelect.push_back(filePath.string()); itemSelected = YES;
													}
													else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
													{
														it = recentlyOpenedList.erase(it); ImGui::PopID(); CONTINUE;
													}
												}
												ImGui::SetCursorScreenPos(pathInvbuttonPos);
												ImGui::TextDisabled("%s", filePath.string().c_str());
											}

											// Remember this row's height so the highlight can be drawn behind it next frame
											rowHeightCache[ii] = (ImGui::GetItemRectMax().y - rowTopLeft.y) + ImGui::GetStyle().FramePadding.y + ImGui::GetStyle().ItemSpacing.y * 0.5f;
											MASQ_UNUSED(posSelectable);
											MASQ_UNUSED(sizeSelectable);
											MASQ_UNUSED(colorSelectable);

											ImGui::Separator();
											ImGui::PopID();
											++ii; ++it;
											if (itemSelected) BREAK;
										}

										ImGui::EndChild();
										ImGui::PopStyleColor();
										ImGui::PopStyleVar();
									}
									else
									{
										const ImVec2 imagePos = ImGui::GetCursorScreenPos();
										const ImVec2 imageSize = ImGui::GetContentRegionAvail();
										ImGui::Image((ImTextureID)(uintptr_t)masquerade_texture, imageSize);
										drawZapperDebugOverlay(imagePos, imageSize, current_instance->getTotalScreenWidth(), current_instance->getTotalScreenHeight());
										renderedImagePos = imagePos;
										renderedImageSize = imageSize;
									}
								}
								else
								{
									// Aspect-ratio preserving display
									ImVec2 avail_size = ImGui::GetContentRegionAvail();
									float  fbWidth = (float)(current_instance->getTotalScreenWidth() * FRAME_BUFFER_SCALE);
									float  fbHeight = (float)(current_instance->getTotalScreenHeight() * FRAME_BUFFER_SCALE);
									float  fbAspect = fbWidth / fbHeight;

									ImVec2 imageSize;
									if (avail_size.x / avail_size.y > fbAspect)
									{
										imageSize.y = avail_size.y; imageSize.x = imageSize.y * fbAspect;
									}
									else
									{
										imageSize.x = avail_size.x; imageSize.y = imageSize.x / fbAspect;
									}

									ImVec2 cursor_pos = ImGui::GetCursorPos();
									ImVec2 offset = { (avail_size.x - imageSize.x) * 0.5f, (avail_size.y - imageSize.y) * 0.5f };
									ImGui::SetCursorPos(ImVec2(cursor_pos.x + offset.x, cursor_pos.y + offset.y));
									const ImVec2 imagePos = ImGui::GetCursorScreenPos();
									ImGui::Image((ImTextureID)(uintptr_t)masquerade_texture, imageSize);
									drawZapperDebugOverlay(imagePos, imageSize, current_instance->getTotalScreenWidth(), current_instance->getTotalScreenHeight());
									renderedImagePos = imagePos;
									renderedImageSize = imageSize;
								}

								emuWindowX = renderedImagePos.x;
								emuWindowY = renderedImagePos.y;
								emuWindowMaxX = renderedImageSize.x;
								emuWindowMaxY = renderedImageSize.y;

#ifdef _WIN32
								if ((SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0)
								{
									setZapperMouseLock(enableZapper);
								}
								else
								{
									setZapperMouseLock(NO);
								}
#endif

								ImGui::End();
								ImGui::PopStyleVar(); // WindowPadding

								// ---- Updater window -------------------------
								if (showUpdWin == YES)
								{
#ifndef __EMSCRIPTEN__
									ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
									ImGui::SetNextWindowSizeConstraints(ImVec2(320.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
									ImGui::Begin("Updater", &showUpdWin, ImGuiWindowFlags_AlwaysAutoResize);
									ImGui::Text("Current Version : v%.4f", VERSION);
									ImGui::Text("Build Type : P0152 (Partial)");
									ImGui::Separator();
									ImGui::End();
#endif
								}

								// ---- About window ---------------------------
								if (showAboutWin == YES)
								{
									const float columnWidth = 150.0f;
									ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
									ImGui::SetNextWindowSizeConstraints(ImVec2(420.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
									ImGui::Begin("About", &showAboutWin, ImGuiWindowFlags_AlwaysAutoResize);

									if (ImGui::CollapsingHeader("Build Info"))
									{
										ImGui::BeginGroup();
										ImGui::Columns(2, nullptr, false);
										ImGui::SetColumnWidth(0, columnWidth);

										ImGui::Text("Build");       ImGui::NextColumn(); ImGui::Text(": P0152 (Partial)");               ImGui::NextColumn();
										ImGui::Text("Version");     ImGui::NextColumn(); ImGui::Text(": v%.4f", VERSION);      ImGui::NextColumn();
										ImGui::Text("Built On");    ImGui::NextColumn(); ImGui::Text(": %s at %s IST", __DATE__, __TIME__); ImGui::NextColumn();
#if defined(NDEBUG)
										ImGui::Text("Build Type");  ImGui::NextColumn(); ImGui::Text(": Release");             ImGui::NextColumn();
#else
										ImGui::Text("Build Type");  ImGui::NextColumn(); ImGui::Text(": Debug");               ImGui::NextColumn();
#endif
										ImGui::Text("Commit");      ImGui::NextColumn(); ImGui::Text(": %s", MASQ_GIT_HASH);  ImGui::NextColumn();

										ImGui::Text("C++ Standard"); ImGui::NextColumn();
#if   __cplusplus == 199711L 
										ImGui::Text(": C++98/03");
#elif __cplusplus == 201103L 
										ImGui::Text(": C++11");
#elif __cplusplus == 201402L 
										ImGui::Text(": C++14");
#elif __cplusplus == 201703L 
										ImGui::Text(": C++17");
#elif __cplusplus == 202002L 
										ImGui::Text(": C++20");
#elif __cplusplus >  202002L 
										ImGui::Text(": C++23 or newer");
#else                        
										ImGui::Text(": Unknown (%ld)", __cplusplus);
#endif
										ImGui::NextColumn();

										ImGui::Text("Compiler"); ImGui::NextColumn();
#if   defined(_MSC_VER)  
										ImGui::Text(": MSVC (%d)", _MSC_VER);
#elif defined(__clang__) 
										ImGui::Text(": Clang %d.%d.%d", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUG__)  
										ImGui::Text(": G++ %d.%d.%d", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#else                    
										ImGui::Text(": Unknown");
#endif
										ImGui::NextColumn();

										ImGui::Text("Architecture"); ImGui::NextColumn();
#if   defined(_M_X64) || defined(__x86_64__)   
										ImGui::Text(": x86_64");
#elif defined(_M_IX86) || defined(__i386__)    
										ImGui::Text(": x86 (32-bit)");
#elif defined(__aarch64__) || defined(_M_ARM64) 
										ImGui::Text(": ARM64");
#elif defined(__arm__) || defined(_M_ARM)      
										ImGui::Text(": ARM (32-bit)");
#else                                          
										ImGui::Text(": Unknown");
#endif
										ImGui::NextColumn();

										ImGui::Text("Platform"); ImGui::NextColumn();
#if defined(_WIN32)
										ImGui::Text(": Windows");
#elif defined(__ANDROID__)
										ImGui::Text(": Android");
#elif defined(__linux__)
										ImGui::Text(": Linux");
#elif defined(__APPLE__)
										ImGui::Text(": macOS");
#else
										ImGui::Text(": Unknown");
#endif
										ImGui::Columns(1);
										ImGui::EndGroup();
									}

									if (ImGui::CollapsingHeader("Library Info"))
									{
										ImGui::BeginGroup();
										ImGui::Columns(2, nullptr, false);
										ImGui::SetColumnWidth(0, columnWidth);
#ifdef IMGUI_VERSION
										ImGui::Text("Dear ImGui"); ImGui::NextColumn(); ImGui::Text(": v%s", IMGUI_VERSION); ImGui::NextColumn();
#endif
#ifdef SDL_MAJOR_VERSION
										ImGui::Text("SDL Header"); ImGui::NextColumn(); ImGui::Text(": %d.%d.%d", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION); ImGui::NextColumn();
#endif
#if defined(SDL_VERSIONNUM_MAJOR)
										{
											int sdlVer = SDL_GetVersion();
											ImGui::Text("SDL Linked"); ImGui::NextColumn(); ImGui::Text(": %d.%d.%d", SDL_VERSIONNUM_MAJOR(sdlVer), SDL_VERSIONNUM_MINOR(sdlVer), SDL_VERSIONNUM_MICRO(sdlVer)); ImGui::NextColumn();
										}
#endif
#ifdef GLAD_GL_VERSION_1_0
										if (GLAD_GL_VERSION_1_0)
										{
											ImGui::Text("Glad"); ImGui::NextColumn(); ImGui::Text(": %d.%d", GLVersion.major, GLVersion.minor); ImGui::NextColumn();
										}
#endif
#ifdef BOOST_VERSION
										ImGui::Text("Boost"); ImGui::NextColumn(); ImGui::Text(": %d.%d.%d", BOOST_VERSION / 100000, (BOOST_VERSION / 100) % 1000, BOOST_VERSION % 100); ImGui::NextColumn();
#endif
#ifdef MZ_VERSION
										ImGui::Text("Miniz"); ImGui::NextColumn(); ImGui::Text(": v%s", mz_version()); ImGui::NextColumn();
#endif
										ImGui::Text("Nativefiledialog-extended"); ImGui::NextColumn(); ImGui::Text(": 1.2.1"); ImGui::NextColumn();
#ifdef __EMSCRIPTEN__
										ImGui::Text("Emscripten-browser-file"); ImGui::NextColumn(); ImGui::Text(": 0.1.0"); ImGui::NextColumn();
#endif
#ifdef STB_IMAGE_IMPLEMENTATION
										ImGui::Text("STB (stb_image)"); ImGui::NextColumn(); ImGui::Text(": %.2f", 2.28); ImGui::NextColumn();
#endif
										ImGui::Text("Chip-8-database"); ImGui::NextColumn(); ImGui::Text(": 0.1.0"); ImGui::NextColumn();
										ImGui::Text("NES-database"); ImGui::NextColumn(); ImGui::Text(": 0.1.0"); ImGui::NextColumn();
										ImGui::Columns(1);
										ImGui::EndGroup();
									}

									if (ImGui::CollapsingHeader("SDL Info"))
									{
										ImGui::BeginGroup();
										ImGui::Columns(2, nullptr, false);
										ImGui::SetColumnWidth(0, columnWidth);
#ifdef SDL_VERSION
										ImGui::Text("SDL Header"); ImGui::NextColumn(); ImGui::Text(": %d.%d.%d", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION); ImGui::NextColumn();
#endif
#if defined(SDL_VERSIONNUM_MAJOR)
										{
											int sdlVer = SDL_GetVersion();
											ImGui::Text("SDL Linked"); ImGui::NextColumn(); ImGui::Text(": %d.%d.%d", SDL_VERSIONNUM_MAJOR(sdlVer), SDL_VERSIONNUM_MINOR(sdlVer), SDL_VERSIONNUM_MICRO(sdlVer)); ImGui::NextColumn();
										}
#endif
										{
											const char* rev = SDL_GetRevision();
											if (rev && *rev)
											{
												ImGui::Text("SDL Revision"); ImGui::NextColumn(); ImGui::Text(": %s", rev); ImGui::NextColumn();
											}
										}
										ImGui::Columns(1);
										ImGui::EndGroup();
									}

									if (ImGui::CollapsingHeader("CPU Info"))
									{
										ImGui::BeginGroup();
										ImGui::Columns(2, nullptr, false);
										ImGui::SetColumnWidth(0, columnWidth);
										ImGui::Text("Logical Cores"); ImGui::NextColumn(); ImGui::Text(": %d", SDL_GetNumLogicalCPUCores()); ImGui::NextColumn();
										ImGui::Text("L1 Cache");      ImGui::NextColumn(); ImGui::Text(": %d KB", SDL_GetCPUCacheLineSize());    ImGui::NextColumn();
										ImGui::Text("System RAM");    ImGui::NextColumn(); ImGui::Text(": %d MB", SDL_GetSystemRAM());           ImGui::NextColumn();
										ImGui::Dummy(ImVec2(0.0f, 6.0f));
										ImGui::Text("Features:"); ImGui::NextColumn(); ImGui::Text(""); ImGui::NextColumn();
										ImGui::Text("SSE");    ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasSSE() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("SSE2");   ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasSSE2() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("SSE3");   ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasSSE3() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("SSE4.1"); ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasSSE41() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("SSE4.2"); ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasSSE42() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("AVX");    ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasAVX() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("AVX2");   ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasAVX2() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Text("NEON");   ImGui::NextColumn(); ImGui::Text(": %s", SDL_HasNEON() ? "Yes" : "No"); ImGui::NextColumn();
										ImGui::Columns(1);
										ImGui::EndGroup();
									}

									if (ImGui::CollapsingHeader("GPU Info"))
									{
										ImGui::BeginGroup();
										ImGui::Columns(2, nullptr, false);
										ImGui::SetColumnWidth(0, columnWidth);
										const GLubyte* vendor = glGetString(GL_VENDOR);
										const GLubyte* renderer = glGetString(GL_RENDERER);
										const GLubyte* version = glGetString(GL_VERSION);
										const GLubyte* shading = glGetString(GL_SHADING_LANGUAGE_VERSION);
										if (vendor)
										{
											ImGui::Text("GL Vendor");    ImGui::NextColumn(); ImGui::Text(": %s", vendor);   ImGui::NextColumn();
										}
										if (renderer)
										{
											ImGui::Text("GL Renderer");  ImGui::NextColumn(); ImGui::Text(": %s", renderer); ImGui::NextColumn();
										}
										if (version)
										{
											ImGui::Text("GL Version");   ImGui::NextColumn(); ImGui::Text(": %s", version);  ImGui::NextColumn();
										}
										if (shading)
										{
											ImGui::Text("GLSL Version"); ImGui::NextColumn(); ImGui::Text(": %s", shading);  ImGui::NextColumn();
										}
										ImGui::Columns(1);
										ImGui::EndGroup();
									}

									if (ImGui::CollapsingHeader("Developer Info"))
									{
										ImGui::Text("By Kotambail-Hegde");
										ImGui::TextLinkOpenURL("Homepage", "https://kotambail-hegde.github.io/Masquerade-Emulator/");
										ImGui::SameLine(); ImGui::Text("|"); ImGui::SameLine();
										ImGui::TextLinkOpenURL("Releases", "https://github.com/Kotambail-Hegde/Masquerade-Emulator/releases");
										ImGui::Separator();
										ImGui::Text("(c) 2017-2026 Saurabh S Hegde");
										ImGui::Text("For licensing, refer to");
										ImGui::SameLine();
										ImGui::TextLinkOpenURL("License", "https://github.com/Kotambail-Hegde/Masquerade-Emulator/blob/main/LICENSE.md");
									}
									ImGui::End();
								}

								// ---- Logger console -------------------------
								if (showLoggerWin == YES && showBiosPrompt == NO)
								{
									ImGuiWindowClass consoleWindowClass;
									consoleWindowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge;
									ImGui::SetNextWindowClass(&consoleWindowClass);
									ImGui::SetNextWindowDockID(0, ImGuiCond_FirstUseEver);
									ImGui::SetNextWindowSize(ImVec2(920.0f, 480.0f), ImGuiCond_FirstUseEver);
									ImGui::SetNextWindowPos(ImVec2(120.0f, 120.0f), ImGuiCond_FirstUseEver);
									ImGui::SetNextWindowSizeConstraints(ImVec2(500.0f, 260.0f), ImVec2(FLT_MAX, FLT_MAX));

									ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
									ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
									ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(3, 7, 4, 255));
									ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(50, 180, 100, 140));
									ImGui::PushStyleColor(ImGuiCol_MenuBarBg, IM_COL32(6, 16, 9, 255));
									ImGui::PushStyleColor(ImGuiCol_TitleBg, IM_COL32(4, 10, 6, 255));
									ImGui::PushStyleColor(ImGuiCol_TitleBgActive, IM_COL32(6, 20, 11, 255));

									ImGui::Begin("Console##standalone", &showLoggerWin, ImGuiWindowFlags_MenuBar);

									if (ImGui::BeginMenuBar())
									{
										if (ImGui::BeginMenu("File"))
										{
											if (ImGui::MenuItem("Clear"))
												appLog.Clear();
											ImGui::Separator();
											if (ImGui::MenuItem("Close"))
												showLoggerWin = NO;
											ImGui::EndMenu();
										}
										ImGui::EndMenuBar();
									}

									appLog.Draw();
									ImGui::End();

									ImGui::PopStyleColor(5);
									ImGui::PopStyleVar(2);
								}

								// ---- PPU/CPU/APU/Event debugger ----------------
#if MASQ_ENABLE_GBC
								if (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
								{
									static_cast<GBc_t*>(current_instance)->renderGBCDebuggerUI();
								}
#endif // MASQ_ENABLE_GBC
#if MASQ_ENABLE_NES
								if (current_instance->getEmulationID() == EMULATION_ID::NES_ID)
								{
									static_cast<NES_t*>(current_instance)->renderNESDebuggerUI();
								}
#endif // MASQ_ENABLE_NES

								// ---- GBA scheduler stats window ---------------
#if MASQ_GBA_SCHEDULER_STATS_UI
#if MASQ_ENABLE_GBA
								if (current_instance->getEmulationID() == EMULATION_ID::GBA_ID)
								{
									renderGBASchedulerStatsWindow(static_cast<GBA_t*>(current_instance));
								}
#endif // MASQ_ENABLE_GBA
#endif // MASQ_GBA_SCHEDULER_STATS_UI

								// ---- Cheat hub ------------------------------
								if (showCheatWin == YES
									&& ((current_instance->getEmulationID() == EMULATION_ID::NES_ID)
										|| (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
										|| (current_instance->getEmulationID() == EMULATION_ID::GBA_ID)))
								{
									ImGui::SetNextWindowSize(ImVec2(470.0f, 430.0f), ImGuiCond_FirstUseEver);
									ImGui::SetNextWindowSizeConstraints(ImVec2(400.0f, 280.0f), ImVec2(FLT_MAX, FLT_MAX));
									ImGui::Begin("Cheats", &showCheatWin);
									ImGui::PushItemWidth(-100.0f); // input fields follow the window width, their labels stay visible
									ImGuiInputTextFlags input_text_flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll;
									FLAG atleastOneCE = NO;
									static std::string dgg, dgs, dgar, dcb, gamegenie, gameshark, actionreplay, codebreaker;

									static int32_t selectedCEMode = CheatEngine_t::CHEATING_ENGINE::GAMEGENIE;

									// Reset all per-game cheat UI state when the loaded game changes
									static EMULATION_ID lastEmuID = EMULATION_ID::DEFAULT_ID;
									if (current_instance->getEmulationID() != lastEmuID)
									{
										lastEmuID = current_instance->getEmulationID();
										dgg.clear(); dgs.clear(); dgar.clear(); dcb.clear();
										gamegenie.clear(); gameshark.clear(); actionreplay.clear(); codebreaker.clear();
										selectedCEMode = CheatEngine_t::CHEATING_ENGINE::GAMEGENIE;
									}

									bool isGBA = (current_instance->getEmulationID() == EMULATION_ID::GBA_ID);
									bool isGBGBC = (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID);

									// Radio buttons -- AR v3 only shown for GBA
									ImGui::RadioButton("GameGenie", &selectedCEMode, CheatEngine_t::CHEATING_ENGINE::GAMEGENIE);
									if (isGBA || isGBGBC)
									{
										MasqSameLineIfFits("GameShark");
										ImGui::RadioButton("GameShark", &selectedCEMode, CheatEngine_t::CHEATING_ENGINE::GAMESHARK);
									}
									if (isGBA)
									{
										MasqSameLineIfFits("Action Replay V3");
										ImGui::RadioButton("Action Replay V3", &selectedCEMode, CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3);
										MasqSameLineIfFits("CodeBreaker");
										ImGui::RadioButton("CodeBreaker", &selectedCEMode, CheatEngine_t::CHEATING_ENGINE::CODEBREAKER);
									}
									ImGui::Separator();

									ceMAS->setCheatEngineMode((CheatEngine_t::CHEATING_ENGINE)selectedCEMode, current_instance->getEmulationID());

									// GameGenie input
									{
										atleastOneCE = YES;
										MasqSectionLabel("GameGenie");
										ImGui::InputText("GG Name", &dgg, input_text_flags);
										if (ImGui::InputText("GG Code", &gamegenie, input_text_flags))
										{
											if (dgg.empty()) dgg = gamegenie;
											selectedCEMode = CheatEngine_t::CHEATING_ENGINE::GAMEGENIE;
											ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE, current_instance->getEmulationID());
											ceMAS->applyNewCheat(dgg, gamegenie);
											dgg.clear(); gamegenie.clear();
										}
										ImGui::Separator();
									}

									// GameShark input -- GB/GBC and GBA only
									if (isGBA || isGBGBC)
									{
										atleastOneCE = YES;
										MasqSectionLabel("GameShark");
										ImGui::InputText("GS Name", &dgs, input_text_flags);
										if (ImGui::InputText("GS Code", &gameshark, input_text_flags))
										{
											if (dgs.empty()) dgs = gameshark;
											selectedCEMode = CheatEngine_t::CHEATING_ENGINE::GAMESHARK;
											ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::GAMESHARK, current_instance->getEmulationID());
											ceMAS->applyNewCheat(dgs, gameshark);
											dgs.clear(); gameshark.clear();
										}
										ImGui::Separator();
									}

									// Action Replay V3 and Codebreaker input -- GBA only
									if (isGBA)
									{
										atleastOneCE = YES;
										MasqSectionLabel("Action Replay V3");
										ImGui::InputText("AR Name", &dgar, input_text_flags);
										if (ImGui::InputText("AR Code", &actionreplay, input_text_flags))
										{
											if (dgar.empty()) dgar = actionreplay;
											selectedCEMode = CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3;
											ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3, current_instance->getEmulationID());
											ceMAS->applyNewCheat(dgar, actionreplay);
											dgar.clear(); actionreplay.clear();
										}
										ImGui::Separator();
										MasqSectionLabel("CodeBreaker");
										ImGui::InputText("CB Name", &dcb, input_text_flags);
										if (ImGui::InputText("CB Code", &codebreaker, input_text_flags))
										{
											if (dcb.empty()) dcb = codebreaker;
											selectedCEMode = CheatEngine_t::CHEATING_ENGINE::CODEBREAKER;
											ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER, current_instance->getEmulationID());
											ceMAS->applyNewCheat(dcb, codebreaker);
											dcb.clear(); codebreaker.clear();
										}
										ImGui::Separator();
									}

									// Cheat list tabs
									if (atleastOneCE == YES)
									{
										if (ImGui::BeginTabBar("Cheat List", ImGuiTabBarFlags_None))
										{
											// GameGenie tab
											if (ImGui::BeginTabItem("GameGenie"))
											{
												INC8 ii = RESET;
												std::string ggKeyToDelete;
												auto ggState = ceMAS->getCheatEnDisList(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE);
												for (auto& [key, value] : ceMAS->getCheatList(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE))
												{
													if (ii < MAX_CHEAT_COUNT_PER_ENGINE)
													{
														FLAG enabledFlag = NO;
														if (ggState.find(key) != ggState.end())
															enabledFlag = ggState[key];
														bool enabledBool = (enabledFlag == YES);

														uint32_t codeCount = ceMAS->getSubCodeCount(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE, key);
														if (codeCount == 0) codeCount = 1;

														std::string displayLabel = value;
														if (codeCount > 1)
															displayLabel += " (" + std::to_string(codeCount) + " codes)";

														if (ImGui::Checkbox(displayLabel.c_str(), &enabledBool))
														{
															if (enabledBool == true)
															{
																selectedCEMode = TO_UINT(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE);
																ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::GAMEGENIE, current_instance->getEmulationID());
																ceMAS->enableCheat(key);
															}
															else
															{
																ceMAS->disableCheat(key);
															}
														}
														ImGui::SameLine();
														float btnW = ImGui::CalcTextSize("Delete##gg##").x + ImGui::GetStyle().FramePadding.x * 2.0f;
														ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - btnW);
														if (ImGui::Button(std::string("Delete##gg##" + std::to_string(ii)).c_str()))
														{
															if (ceMAS->getCheatEngineMode() == CheatEngine_t::CHEATING_ENGINE::GAMEGENIE)
																ggKeyToDelete = key;
														}
														ii++;
													}
												}
												if (!ggKeyToDelete.empty())
													ceMAS->deleteCheat(ggKeyToDelete);
												ImGui::EndTabItem();
											}

											// GameShark tab -- GB/GBC and GBA only
											if ((isGBA || isGBGBC) && ImGui::BeginTabItem("GameShark"))
											{
												INC8 ii = RESET;
												std::string gsKeyToDelete;
												auto gsState = ceMAS->getCheatEnDisList(CheatEngine_t::CHEATING_ENGINE::GAMESHARK);
												for (auto& [key, value] : ceMAS->getCheatList(CheatEngine_t::CHEATING_ENGINE::GAMESHARK))
												{
													if (ii < MAX_CHEAT_COUNT_PER_ENGINE)
													{
														FLAG enabledFlag = NO;
														if (gsState.find(key) != gsState.end())
															enabledFlag = gsState[key];
														bool enabledBool = (enabledFlag == YES);

														uint32_t codeCount = ceMAS->getSubCodeCount(CheatEngine_t::CHEATING_ENGINE::GAMESHARK, key);
														if (codeCount == 0) codeCount = 1;

														std::string displayLabel = value;
														if (codeCount > 1)
															displayLabel += " (" + std::to_string(codeCount) + " codes)";

														if (ImGui::Checkbox(displayLabel.c_str(), &enabledBool))
														{
															if (enabledBool == true)
															{
																selectedCEMode = TO_UINT(CheatEngine_t::CHEATING_ENGINE::GAMESHARK);
																ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::GAMESHARK, current_instance->getEmulationID());
																ceMAS->enableCheat(key);
															}
															else
															{
																ceMAS->disableCheat(key);
															}
														}
														ImGui::SameLine();
														float btnW = ImGui::CalcTextSize("Delete##gs##").x + ImGui::GetStyle().FramePadding.x * 2.0f;
														ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - btnW);
														if (ImGui::Button(std::string("Delete##gs##" + std::to_string(ii)).c_str()))
														{
															if (ceMAS->getCheatEngineMode() == CheatEngine_t::CHEATING_ENGINE::GAMESHARK)
																gsKeyToDelete = key;
														}
														ii++;
													}
												}
												if (!gsKeyToDelete.empty())
													ceMAS->deleteCheat(gsKeyToDelete);
												ImGui::EndTabItem();
											}

											// Action Replay V3 tab -- GBA only
											if (isGBA && ImGui::BeginTabItem("Action Replay V3"))
											{
												INC8 ii = RESET;
												std::string arKeyToDelete;
												auto arState = ceMAS->getCheatEnDisList(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3);
												for (auto& [key, value] : ceMAS->getCheatList(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3))
												{
													if (ii < MAX_CHEAT_COUNT_PER_ENGINE)
													{
														FLAG enabledFlag = NO;
														if (arState.find(key) != arState.end())
															enabledFlag = arState[key];
														bool enabledBool = (enabledFlag == YES);

														uint32_t codeCount = ceMAS->getSubCodeCount(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3, key);
														if (codeCount == 0) codeCount = 1;

														std::string displayLabel = value;
														if (codeCount > 1)
															displayLabel += " (" + std::to_string(codeCount) + " codes)";

														if (ImGui::Checkbox(displayLabel.c_str(), &enabledBool))
														{
															if (enabledBool == true)
															{
																selectedCEMode = TO_UINT(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3);
																ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3, current_instance->getEmulationID());
																ceMAS->enableCheat(key);
															}
															else
															{
																ceMAS->disableCheat(key);
															}
														}
														ImGui::SameLine();
														float btnW = ImGui::CalcTextSize("Delete##ar##").x + ImGui::GetStyle().FramePadding.x * 2.0f;
														ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - btnW);
														if (ImGui::Button(std::string("Delete##ar##" + std::to_string(ii)).c_str()))
														{
															if (ceMAS->getCheatEngineMode() == CheatEngine_t::CHEATING_ENGINE::ACTION_REPLAY_V3)
																arKeyToDelete = key;
														}
														ii++;
													}
												}
												if (!arKeyToDelete.empty())
													ceMAS->deleteCheat(arKeyToDelete);
												ImGui::EndTabItem();
											}

											// CodeBreaker tab -- GBA only
											if (isGBA && ImGui::BeginTabItem("CodeBreaker"))
											{
												INC8 ii = RESET;
												std::string cbKeyToDelete;
												auto cbState = ceMAS->getCheatEnDisList(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER);
												for (auto& [key, value] : ceMAS->getCheatList(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER))
												{
													if (ii < MAX_CHEAT_COUNT_PER_ENGINE)
													{
														FLAG enabledFlag = NO;
														if (cbState.find(key) != cbState.end())
															enabledFlag = cbState[key];
														bool enabledBool = (enabledFlag == YES);

														uint32_t codeCount = ceMAS->getSubCodeCount(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER, key);
														if (codeCount == 0) codeCount = 1;

														std::string displayLabel = value;
														if (codeCount > 1)
															displayLabel += " (" + std::to_string(codeCount) + " codes)";

														if (ImGui::Checkbox(displayLabel.c_str(), &enabledBool))
														{
															if (enabledBool == true)
															{
																selectedCEMode = TO_UINT(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER);
																ceMAS->setCheatEngineMode(CheatEngine_t::CHEATING_ENGINE::CODEBREAKER, current_instance->getEmulationID());
																ceMAS->enableCheat(key);
															}
															else
															{
																ceMAS->disableCheat(key);
															}
														}
														ImGui::SameLine();
														float btnW = ImGui::CalcTextSize("Delete##cb##").x + ImGui::GetStyle().FramePadding.x * 2.0f;
														ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - btnW);
														if (ImGui::Button(std::string("Delete##cb##" + std::to_string(ii)).c_str()))
														{
															if (ceMAS->getCheatEngineMode() == CheatEngine_t::CHEATING_ENGINE::CODEBREAKER)
																cbKeyToDelete = key;
														}
														ii++;
													}
												}
												if (!cbKeyToDelete.empty())
													ceMAS->deleteCheat(cbKeyToDelete);
												ImGui::EndTabItem();
											}

											ImGui::EndTabBar();
										}
									}

									ImGui::PopItemWidth();
									ImGui::End();
								}

								ImGui::PopStyleVar(); // ScrollbarSize

								if (showBiosPrompt == NO)
								{
									// ---- Per-frame emulation update --------------
									if (OnUserUpdate() != SUCCESS)
									{
#ifndef __EMSCRIPTEN__
										done = YES;
#else
										if (SavePersistentFSComplete == YES || ClearPersistentFSComplete == YES)
										{
											SavePersistentFSComplete = NO; ClearPersistentFSComplete = NO;
											done = YES;
										}
#endif // !__EMSCRIPTEN__
									}

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
									linkSession.update();

									while (linkSession.hasReceivedTestPacket() == YES)
									{
										networkUI.receivedTestBytes.push_back(linkSession.getLastReceivedTestPacket());
										linkSession.clearReceivedTestPacket();
									}
#endif // !__EMSCRIPTEN__

#if !defined(__RPI_PICO__) && !defined(ENABLE_OTA_EXECUTABLE) && !defined(ENABLE_SERVER_EXECUTABLE)

									// Called every 16.66ms to update the camera hardware texture
									// Below openGL processing needed only if we are showing the camera hardware window and have a valid frame
									if (show_camera_hardware_window == YES && camera != nullptr)
									{
										uint64_t timestampNS = 0;
										// 1. Grab the latest raw hardware video frame from SDL3
										SDL_Surface* camera_frame = SDL_AcquireCameraFrame(camera, &timestampNS);

										if (camera_frame != nullptr)
										{
											// Set unpack alignment to 1 to handle non-power-of-two hardware resolutions safely
											glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
											glBindTexture(GL_TEXTURE_2D, camera_gl_texture);

											GLint internalFormat = GL_RGBA;
											GLenum format = GL_RGBA;
											GLenum type = GL_UNSIGNED_BYTE;

											if (camera_frame->format == SDL_PIXELFORMAT_NV12)
											{
												// 1. Create a temporary destination surface matching standard RGBA
												SDL_Surface* converted_frame = SDL_ConvertSurface(camera_frame, SDL_PIXELFORMAT_RGBA32);

												if (converted_frame != nullptr)
												{
													// 2. Safely upload the standard converted pixel data array to OpenGL
													glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, converted_frame->w, converted_frame->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, converted_frame->pixels);
													// 3. Destroy the temporary surface container to prevent RAM memory leaks
													SDL_DestroySurface(converted_frame);
												}
											}
											else
											{
												// Detect format and translate to the appropriate OpenGL equivalents
												switch (camera_frame->format)
												{
												case SDL_PIXELFORMAT_RGBA32:
													internalFormat = GL_RGBA;
													format = GL_RGBA;
													BREAK;
												case SDL_PIXELFORMAT_BGRA32:
													internalFormat = GL_RGBA;
													format = GL_BGRA; // Flips Blue and Red channels to match hardware
													BREAK;
												case SDL_PIXELFORMAT_ARGB32:
													internalFormat = GL_RGBA;
													format = GL_BGRA; // OpenGL handles ARGB data via BGRA with proper byte shifts
													BREAK;
												case SDL_PIXELFORMAT_RGB24:
													internalFormat = GL_RGB;
													format = GL_RGB;
													BREAK;
												case SDL_PIXELFORMAT_BGR24:
													internalFormat = GL_RGB;
													format = GL_BGR;
													BREAK;
												default:
													DEBUG("Warning: Camera sent unmapped pixel format: %s", SDL_GetPixelFormatName(camera_frame->format));
													BREAK;
												}

												// Safely upload without crashing memory offsets
												glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, camera_frame->w, camera_frame->h, 0, format, type, camera_frame->pixels);
											}

											glBindTexture(GL_TEXTURE_2D, 0);
											SDL_ReleaseCameraFrame(camera, camera_frame);
										}
									}

#if MASQ_ENABLE_GBC
									if (current_instance->getEmulationID() == EMULATION_ID::GB_GBC_ID)
									{
										GBc_t* gbc = static_cast<GBc_t*>(current_instance);

										// Draw Camera Capture Debugger
										gbc->RenderGBCCaptureStagesUI();

										// Draw SGB Timing Diagram Viewer
										if (showSgbTimingViewer == YES)
										{
											bool open = true;
											gbc->renderSGBTimingDiagramWindow(&open);
											if (!open)
											{
												showSgbTimingViewer = NO; // Handle close button click (X)
											}
										}
									}
#endif // MASQ_ENABLE_GBC
									RenderCameraHardwareUI(camera);
#endif // !__RPI_PICO__ && !ENABLE_OTA_EXECUTABLE && !ENABLE_SERVER_EXECUTABLE
								}

#if MASQ_ENABLE_GBC
								if (barcodeWindowOpen == YES)
								{
									ImGui::OpenPopup("Scan Barcode Popup");
									barcodeWindowOpen = NO;
								}

								if (ImGui::BeginPopupModal("Scan Barcode Popup", NULL, ImGuiWindowFlags_AlwaysAutoResize))
								{
									if (ImGui::Button("Load Barcode .bin"))
									{
										GBc_t* gbc = static_cast<GBc_t*>(current_instance);

										BYTE barcode[13];

										if (barcodeUpload(barcode))
										{
											gbc->barcodeScan(barcode);
											ImGui::CloseCurrentPopup();
										}
									}

									ImGui::Separator();

									static char barcode[14] = {};

									ImGui::Text("Enter 13-digit barcode:");

									ImGui::InputText("##BarcodeInput", barcode, sizeof(barcode), ImGuiInputTextFlags_CharsDecimal);

									if (ImGui::Button("Scan"))
									{
										if (std::strlen(barcode) == 13)
										{
											BYTE barcodeData[13];

											for (BYTE i = ZERO; i < 13; i++)
											{
												barcodeData[i] = static_cast<BYTE>(barcode[i]);
											}

											GBc_t* gbc = static_cast<GBc_t*>(current_instance);
											gbc->barcodeScan(barcodeData);

											ImGui::CloseCurrentPopup();
										}
									}

									ImGui::SameLine();

									if (ImGui::Button("Cancel"))
									{
										ImGui::CloseCurrentPopup();
									}

									ImGui::EndPopup();
								}
#endif // MASQ_ENABLE_GBC
								// ---- Network link UI ------------------------

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
								if (networkUI.showConnectPopup)
								{
									ImGui::OpenPopup("Connect to Link Server");
									networkUI.showConnectPopup = NO;
								}

								if (ImGui::BeginPopupModal("Connect to Link Server", nullptr,ImGuiWindowFlags_AlwaysAutoResize))
								{
									ImGui::InputText("Host", networkUI.hostAddress, sizeof(networkUI.hostAddress));
									ImGui::InputText("Port", networkUI.portText, sizeof(networkUI.portText), ImGuiInputTextFlags_CharsDecimal);
									ImGui::Separator();
									if (ImGui::Button("Connect"))
									{
										char* endPointer = nullptr;
										const unsigned long port = std::strtoul(networkUI.portText, &endPointer, 10);
										if (endPointer == networkUI.portText || *endPointer != '\0' || port > UINT16_MAX)
										{
											// Set an appropriate UI error here if you want a dedicated
											// validation message.
										}
										else
										{
											if (linkSession.connect( networkUI.hostAddress, static_cast<uint16_t>(port)) == SUCCESS)
											{
												ImGui::CloseCurrentPopup();
											}
										}
									}
									ImGui::SameLine();
									if (ImGui::Button("Cancel"))
									{
										ImGui::CloseCurrentPopup();
									}
									const char* error = linkSession.getLastError();
									if (error != nullptr && error[0] != '\0')
									{
										ImGui::Separator();
										ImGui::TextWrapped("Error: %s", error);
									}
									ImGui::EndPopup();
								}

								if (networkUI.showTestConsole)
								{
									ImGui::SetNextWindowSize(ImVec2(500.0f, 400.0f), ImGuiCond_FirstUseEver);
									if (ImGui::Begin("Network Test Console", &networkUI.showTestConsole))
									{
										if (linkSession.getConnectionState() != LinkConnectionState::LINK_READY)
										{
											ImGui::TextDisabled("Network link is not ready.");
										}
										else
										{
											ImGui::Text( "Connected - Slot %u - %u peer(s)", linkSession.getAssignedSlot(), linkSession.getPeerCount());
											ImGui::Separator();
											ImGui::Text("Send byte:");
											ImGui::SetNextItemWidth(100.0f);
											ImGui::InputText( "##TestByte", networkUI.testByteText, sizeof(networkUI.testByteText), ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
											ImGui::SameLine();
											if (ImGui::Button("Send"))
											{
												char* endPointer = nullptr;
												const unsigned long value = std::strtoul(networkUI.testByteText, &endPointer, 16);
												if (endPointer != networkUI.testByteText && *endPointer == '\0' && value <= 0xFF)
												{
													linkSession.sendTestPacket( static_cast<BYTE>(value));
												}
											}
											ImGui::Separator();
											ImGui::Text("Received:");
											if (ImGui::Button("Clear"))
											{
												networkUI.receivedTestBytes.clear();
											}
											ImGui::BeginChild( "TestPacketLog", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
											for (BYTE byte : networkUI.receivedTestBytes)
											{
												ImGui::Text("0x%02X", byte);
											}
											ImGui::EndChild();
										}
									}
									ImGui::End();
								}
#endif
							}
							else // initScreen == YES
							{
								if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) || splashDismissRequested == YES)
								{
									initScreen = NO;
								}
								else
								{
									if (currentEmuTheme == SE_THEME_BLACK)
									{
										ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.14f, 0.14f, 0.14f, 1.00f));
									}

									ImGui::Begin(emuWindow.c_str(), &showEmuWin,
										ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
										ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_AlwaysAutoResize);

									ImVec2 image_size = ImVec2((float)clickWinWidth, (float)clickWinHeight);
									ImGui::SetCursorPosX((ImGui::GetWindowSize().x - image_size.x) * 0.5f);
									ImGui::SetCursorPosY((ImGui::GetWindowSize().y - image_size.y) * 0.5f);
									ImGui::Image((ImTextureID)(uintptr_t)clickWinTexture, image_size);
									ImGui::End();

									if (currentEmuTheme == SE_THEME_BLACK)
									{
										ImGui::PopStyleColor();
									}
								}
							}

							// ---- Render ----------------------------------
							ImGui::Render();
#ifdef __ANDROID__
							int winW = 0, winH = 0, pxW = 0, pxH = 0;
							SDL_GetWindowSize(window, &winW, &winH);
							SDL_GetWindowSizeInPixels(window, &pxW, &pxH);
							ImDrawData* androidDrawData = ImGui::GetDrawData();
							androidDrawData->DisplayPos = ImVec2((float)-androidSafeX / androidUiScale, (float)-androidSafeY / androidUiScale);
							androidDrawData->DisplaySize = ImVec2((float)winW / androidUiScale, (float)winH / androidUiScale);
							glViewport(0, 0, pxW, pxH);
							clear_color = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg); // edge-to-edge background: insets become invisible
							clear_color.w = 1.0f;
#else
							glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
#endif
							glClearColor(clear_color.x* clear_color.w, clear_color.y* clear_color.w,
								clear_color.z* clear_color.w, clear_color.w);
							glClear(GL_COLOR_BUFFER_BIT);

							// Call glow logic only when Phosphor theme is selected
							if (currentEmuTheme == SE_THEME_PHOSPHOR)
							{
								RenderDrawDataWithGlow(ImGui::GetDrawData());
							}
							else
							{
								ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
							}

							if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
							{
								SDL_Window* backup_win = SDL_GL_GetCurrentWindow();
								SDL_GLContext backup_ctx = SDL_GL_GetCurrentContext();
								ImGui::UpdatePlatformWindows();
								ImGui::RenderPlatformWindowsDefault();
								SDL_GL_MakeCurrent(backup_win, backup_ctx);
							}
							SDL_GL_SwapWindow(window);

#ifndef __EMSCRIPTEN__
							// Precise FPS limiter
							if (1000000000 / myFPS > SDL_GetTicksNS() - tickAtStart)
							{
								SDL_DelayPrecise((uint64_t)(1000000000.0f / myFPS) - (SDL_GetTicksNS() - tickAtStart));
							}
#endif

#ifdef __EMSCRIPTEN__
							if (webQuitPending == YES && SavePersistentFSComplete == YES)
							{
								webQuitPending = NO;
								SavePersistentFSComplete = NO;
								done = YES;
							}
#endif
							// ---- Emscripten restart handling --------------
							if (done == YES)
							{
#ifdef __EMSCRIPTEN__
								TODO("No cleanup of Masquerade, IMGUI, GLES3 or SDL3 is done here as doing so causes issues reloading .js/.wasm");
								INFO("Restarting Masquerade");
								emscripten_cancel_main_loop();

								if (rebootNeededOnMenuClick == YES)
								{
									emscripten_run_script("location.reload();");
								}
								else
								{
									BYTE numberOfInputs = RESET;
									if (dynamicDragNDropAndMenuSelect.size() != ZERO)
									{
										numberOfInputs = dynamicDragNDropAndMenuSelect.size();
										for (int ii = ZERO; ii < numberOfInputs; ii++)
											romsToRun[ii] = dynamicDragNDropAndMenuSelect[ii].c_str();

										if (numberOfInputs > ONE)
										{
											for (uint32_t ii = ZERO; ii < numberOfInputs; ii++)
											{
												if (numberOfInputs == FOUR)
												{
													std::string SI_ROMS_EXT_LIST[FOUR] = { ".e",".f",".g",".h" };
													for (uint32_t jj = ZERO; jj < MAX_NUMBER_ROMS_FOR_SI; jj++)
														if (dynamicDragNDropAndMenuSelect[ii].find(SI_ROMS_EXT_LIST[jj]) != std::string::npos)
															romsToRun[jj] = dynamicDragNDropAndMenuSelect[ii].c_str();
												}
												else if (numberOfInputs == TEN)
												{
													std::string PM_ROMS_EXT_LIST[TEN] = { "6e","6f","6h","6j","7f","4a","5e","5f","1m","3m" };
													for (uint32_t jj = ZERO; jj < MAX_NUMBER_ROMS_FOR_PM; jj++)
														if (dynamicDragNDropAndMenuSelect[ii].find(PM_ROMS_EXT_LIST[jj]) != std::string::npos)
															romsToRun[jj] = dynamicDragNDropAndMenuSelect[ii].c_str();
												}
												else if (numberOfInputs == THIRTEEN)
												{
													std::string MSPM_ROMS_EXT_LIST[THIRTEEN] = { ".6e",".6f",".6h",".6j",".7f",".4a","5e","5f",".1m",".3m","u5","u6","u7" };
													for (uint32_t jj = ZERO; jj < MAX_NUMBER_ROMS_FOR_MSPM; jj++)
														if (dynamicDragNDropAndMenuSelect[ii].find(MSPM_ROMS_EXT_LIST[jj]) != std::string::npos)
															romsToRun[jj] = dynamicDragNDropAndMenuSelect[ii].c_str();
												}
											}
										}

										dynamicDragNDropAndMenuSelect.clear();

										std::string js = "setTimeout(() => { let roms = [";
										for (int i = 0; i < numberOfInputs; ++i)
										{
											std::string romPath = romsToRun[i];
											if (romPath.rfind("/persistent/", 0) != 0) romPath = "/persistent/" + romPath;
											std::string urlRomPath = romPath.substr(1);
											js += "'" + urlRomPath + "'";
											if (i < numberOfInputs - 1) js += ",";
										}
										js += "]; let url = window.location.pathname.replace(/[^/]+$/, '') + 'masquerade.html?roms=' + roms.length;";
										js += "roms.forEach((rom, i) => url += '&rom' + i + '=' + encodeURIComponent(rom));";
										js += "location.href = url; }, 0);";
										emscripten_run_script(js.c_str());
									}
									else
									{
										emscripten_run_script("location.href = window.location.pathname.replace(/[^/]+$/, '') + 'masquerade.html';");
									}
								}
#endif // __EMSCRIPTEN__
							}
						}
					}; // LOOP lambda

#if defined(__EMSCRIPTEN__) && ENABLED
				static double accumulator = 0.0;
				static double previousTime = emscripten_get_now() / 1000.0;

				double currentTime = emscripten_get_now() / 1000.0;
				double deltaTime = currentTime - previousTime;
				previousTime = currentTime;
				deltaTime = std::clamp(deltaTime, 0.0, 0.1);
				accumulator += deltaTime;

				constexpr int MAX_UPDATES = 2;
				int numUpdates = 0;
				while (accumulator >= timestep && numUpdates < MAX_UPDATES)
				{
					LOOP();
					accumulator -= timestep;
					++numUpdates;
				}
#else
				LOOP();
#endif
			} // while (!done)

#ifdef __EMSCRIPTEN__
			EMSCRIPTEN_MAINLOOP_END;
#else
			if (camera != NULL)
			{
				SDL_CloseCamera(camera);
				glDeleteTextures(1, &camera_gl_texture);
				camera = NULL;
			}

			if (devices != nullptr)
			{
				SDL_free(devices);
				devices = nullptr;
			}

			glDeleteTextures(1, &masquerade_texture);
			masquerade_texture = 0; // Reset!

			OnUserDestroy(window);

#if (GL_FIXED_FUNCTION_PIPELINE == NO)
			glDeleteBuffers(1, &fullscreenVBO);
			fullscreenVBO = 0; // Reset!

			glDeleteVertexArrays(1, &fullscreenVAO);
			fullscreenVAO = 0; // Reset!

			glDeleteProgram(shaderProgramBasic);
			shaderProgramBasic = 0; // Reset!

			glDeleteProgram(shaderProgramBlend);
			shaderProgramBlend = 0; // Reset!
#endif
			glDeleteFramebuffers(1, &frame_buffer);
			frame_buffer = 0; // Reset!

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
			NET_Quit();
#endif
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplSDL3_Shutdown();
			ImGui::DestroyContext();
			SDL_GL_DestroyContext(gl_context);
			SDL_StopTextInput(window);
			SDL_DestroyWindow(window);
			SDL_Quit();
#endif
		} // else (not CLI)

		RETURN ZERO;
	} // Start()

#endif // __RPI_PICO__ / !__RPI_PICO__ (Start)

}; // class Emulation_t

#pragma endregion CORE

// =========================================================
// BOOT-UP
// =========================================================
#pragma region BOOT_UP

#ifndef __RPI_PICO__
// Reorder multi-file ROM sets (SI / PacMan / Ms PacMan) into
// the canonical slot order expected by each emulator.
// Used on all platforms.
void arrangeRoms(std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM>& romsToRun)
{
	const size_t numberOfInputs =
		std::count_if(romsToRun.begin(), romsToRun.end(),
			[](const std::string& s) { RETURN !s.empty(); });

	static constexpr std::array siExts = { ".e",".f",".g",".h" };
	static constexpr std::array pmExts = { "6e","6f","6h","6j","7f","4a","5e","5f","1m","3m" };
	static constexpr std::array mspmExts = { ".6e",".6f",".6h",".6j",".7f",".4a","5e","5f",".1m",".3m","u5","u6","u7" };

	std::array<std::string, 13> reordered{};
	reordered = romsToRun;

	if (numberOfInputs == siExts.size())
	{
		for (const auto& fname : romsToRun)
			for (size_t jj = RESET; jj < siExts.size(); ++jj)
				if (fname.ends_with(siExts[jj])) reordered[jj] = fname;
	}
	else if (numberOfInputs == pmExts.size())
	{
		for (const auto& fname : romsToRun)
			for (size_t jj = RESET; jj < pmExts.size(); ++jj)
				if (fname.ends_with(pmExts[jj])) reordered[jj] = fname;
	}
	else if (numberOfInputs == mspmExts.size())
	{
		for (const auto& fname : romsToRun)
			for (size_t jj = RESET; jj < mspmExts.size(); ++jj)
				if (fname.ends_with(mspmExts[jj])) reordered[jj] = fname;
	}

	romsToRun = reordered;
}
#endif // !__RPI_PICO__

inline EMULATION_ID getPlatformFromPath(const std::string& path)
{
#ifndef __RPI_PICO__

	// Desktop (keep your current behavior)
	std::filesystem::path filepath = path;

	auto it = _fileExtentionToEmulationPlatform.find(filepath.extension().string());
	if (it != _fileExtentionToEmulationPlatform.end())
		RETURN it->second;

	RETURN EMULATION_ID::DEFAULT_ID;

#else

	// -----------------------------
	// PICO IMPLEMENTATION (NO STL)
	// -----------------------------

	// Get extension (no allocation)
	const char* ext = nullptr;
	const char* cpath = path.c_str();

	for (const char* p = cpath; *p; ++p)
	{
		if (*p == '.')
			ext = p;
		else if (*p == '/' || *p == '\\')
			ext = nullptr;
	}

	if (!ext)
		ext = "";

	// Case-insensitive compare
	auto ieq = [](const char* a, const char* b) -> bool
		{
			while (*a && *b)
			{
				char ca = *a;
				char cb = *b;

				if (ca >= 'A' && ca <= 'Z') ca += ('a' - 'A');
				if (cb >= 'A' && cb <= 'Z') cb += ('a' - 'A');

				if (ca != cb)
					RETURN false;

				++a; ++b;
			}
			RETURN*a == *b;
		};

	// ---- lookup ----

	// CHIP8
	if (ieq(ext, ".ch8") || ieq(ext, ".c8") || ieq(ext, ".c48") || ieq(ext, ".sc8") || ieq(ext, ".xo8"))
		RETURN EMULATION_ID::CHIP8_ID;

	// GAME OF LIFE
	if (ieq(ext, ".gol"))
		RETURN EMULATION_ID::GAME_OF_LIFE_ID;

	// SPACE INVADERS
	if (ieq(ext, ".e") || ieq(ext, ".f") || ieq(ext, ".g") || ieq(ext, ".h"))
		RETURN EMULATION_ID::SPACE_INVADERS_ID;

	// PACMAN
	if (ieq(ext, ".1m") || ieq(ext, ".3m") || ieq(ext, ".4a") ||
		ieq(ext, ".5e") || ieq(ext, ".5f") ||
		ieq(ext, ".6e") || ieq(ext, ".6f") ||
		ieq(ext, ".6h") || ieq(ext, ".6j") ||
		ieq(ext, ".7f") || ext[0] == '\0')
		RETURN EMULATION_ID::PACMAN_ID;

	// NES
	if (ieq(ext, ".nes"))
		RETURN EMULATION_ID::NES_ID;

	// GB/GBC
	if (ieq(ext, ".gb") || ieq(ext, ".gbc"))
		RETURN EMULATION_ID::GB_GBC_ID;

	// GBA
	if (ieq(ext, ".gba"))
		RETURN EMULATION_ID::GBA_ID;

	// TEST CPU
	if (ieq(ext, ".com") || ieq(ext, ".cim") ||
		ieq(ext, ".tap") || ieq(ext, ".bin"))
		RETURN EMULATION_ID::TEST_CPU_ID;

	RETURN EMULATION_ID::DEFAULT_ID;

#endif
}

#if !defined(__RPI_PICO__) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#define DISABLE_HEADLESS_WITH_WARNING(msg) \
	do { \
		INFO(msg); \
		isHeadlessMode = NO; \
		isMasqHeadless = NO; \
	} while (0)
#else
#define DISABLE_HEADLESS_WITH_WARNING(msg)
#endif

// Detect ROM type from file count / extension and instantiate
// the correct emulator object.  Uses MasqConfig_t so it
// compiles with either boost::property_tree::ptree (desktop)
// or PicoConfig_t (Pico).
abstractEmulation_t* getType(int nFiles,
	std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> rom,
	MasqConfig_t& config,
	CheatEngine_t* ce = nullptr)
{
	FLAG isHeadlessMode = NO;

#ifndef __RPI_PICO__
	// Extract flags out of argument list regardless of order
	std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> cleanRoms{};
	int romCount = 0;

	for (int i = 0; i < nFiles; ++i)
	{
		if (rom[i] == "--headless")
		{
			isHeadlessMode = YES;
		}
		else if (rom[i] == "--sha1")
		{
			fbSHA1Enabled = YES;
			fbSHA1StartTime = std::chrono::steady_clock::now();
		}
		else if (rom[i] == "--timeout")
		{
			if (i + 1 < nFiles)
			{
				fbSHA1TimeoutSeconds = std::stoi(rom[i + 1]);
				i++; // Skip timeout value
			}
		}
		else
		{
			cleanRoms[romCount++] = rom[i];
		}
	}

	rom = cleanRoms;
	nFiles = romCount;
	isMasqHeadless = isHeadlessMode;

	if (_numberOfRomsToEmulationPlatform.count(nFiles) == ZERO)
		RETURN new defaults_t;
#endif // !__RPI_PICO__

	if (nFiles == SINGLE_ROM_FILE) /* one file as input */
	{
		EMULATION_ID suspectedID = getPlatformFromPath(rom[ZERO]);
#if MASQ_ENABLE_CHIP8
		if (suspectedID == EMULATION_ID::CHIP8_ID)
		{
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  
			RETURN new chip8_t(rom, config, isHeadlessMode);
		}
#endif
#if MASQ_ENABLE_NES
		if (suspectedID == EMULATION_ID::NES_ID)
		{
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  
			RETURN new NES_t(ONE, rom, config, ce, isHeadlessMode);
		}
#endif
#if MASQ_ENABLE_GBC
		if (suspectedID == EMULATION_ID::GB_GBC_ID)
		{
			RETURN new GBc_t(ONE, rom, config, ce, isHeadlessMode);
		}
#endif
#if MASQ_ENABLE_GBA
		if (suspectedID == EMULATION_ID::GBA_ID)
		{
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  
			RETURN new GBA_t(ONE, rom, config, ce, isHeadlessMode);
		}
#endif
#if MASQ_ENABLE_GOL
		if (suspectedID == EMULATION_ID::GAME_OF_LIFE_ID)
		{
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  
			RETURN new gameOfLife_t(config, isHeadlessMode);
		}
#endif
	}
#ifndef __RPI_PICO__
	else if (nFiles == TEST_ROM_FILE)  /* two files as input  */
	{
		EMULATION_ID suspectedID = getPlatformFromPath(rom[ONE]);
#if MASQ_ENABLE_SI
		if ((rom[ZERO] == "-8080SST") || (toUpper(rom[ZERO]) == "-I8080SST"))
		{
			INFO("Setting up the 8080 SST environment"); RETURN new spaceInvaders_t(nFiles, rom, config);
		}
		else if ((rom[ZERO] == "-8080") || (toUpper(rom[ZERO]) == "-I8080"))
		{
			INFO("Setting up the 8080 test environment"); RETURN new spaceInvaders_t(--nFiles, rom, config);
		}
#endif
#if MASQ_ENABLE_PACMAN
		if (toUpper(rom[ZERO]) == "-Z80SST")
		{
			INFO("Setting up the Z80 SST environment"); RETURN new pacMan_t(nFiles, rom, config);
		}
		else if (toUpper(rom[ZERO]) == "-Z80")
		{
			INFO("Setting up the Z80 test environment"); RETURN new pacMan_t(--nFiles, rom, config);
		}
#endif
#if MASQ_ENABLE_NES
		if ((toUpper(rom[ZERO]) == "-R6502SST") || (toUpper(rom[ZERO]) == "-N6502SST"))
		{
			INFO("Setting up the Ricoh2A03 / NES6502 SST environment"); RETURN new NES_t(nFiles, rom, config, ce);
		}
		else if (toUpper(rom[ZERO]) == "-6502")
		{
			INFO("Setting up the 6502 test environment"); RETURN new NES_t(--nFiles, rom, config, ce);
		}
#endif
#if MASQ_ENABLE_GBC
		if (toUpper(rom[ZERO]) == "-SM83SST")
		{
			INFO("Setting up the SM83 SST environment"); RETURN new GBc_t(nFiles, rom, config, ce);
		}
#endif
#if MASQ_ENABLE_GBA
		if (toUpper(rom[ZERO]) == "-ARM7TDMISST")
		{
			INFO("Setting up the ARM7TDMI SST environment"); RETURN new GBA_t(nFiles, rom, config);
		}
#endif
		INFO("ROM file is corrupted / Undefined Core");
	}
	else if (nFiles == COMPARE_OR_REPLAY_ROM_FILE) /* three files as input  */
	{
#if MASQ_ENABLE_GBA
		const std::string arg0 = toUpperCopy(rom[ZERO]);
		const std::string ext = toUpperCopy(std::filesystem::path(rom[ONE]).extension().string());

		const bool isReplay = (arg0 == "-R");
		const bool isCompare = (arg0 == "-C");

		if (!(isReplay || isCompare) || ext != ".GBA")
			RETURN new defaults_t;

		if (isReplay)
		{
			INFO("Replay Mode is not supported yet; Only Compare Mode is supported as of now");
			RETURN new defaults_t;
		}

		INFO("Setting up the GBA environment in compare mode");
		RETURN new GBA_t(nFiles, rom, config);
#else
		INFO("Not supported yet!");
#endif
	}
	else   /* four or more files as input  */
	{
		auto itPlatform = _numberOfRomsToEmulationPlatform.find(nFiles);
		if (itPlatform == _numberOfRomsToEmulationPlatform.end())
		{
			RETURN new defaults_t;
		}

		EMULATION_ID suspectedID = itPlatform->second;
		for (int count = 0; count < nFiles; ++count)
		{
			const std::filesystem::path filepath{ rom[count] };
			const std::string ext = filepath.extension().string();

			auto it = _fileExtentionToEmulationPlatform.find(ext);

			// Extension not supported
			if (it == _fileExtentionToEmulationPlatform.end())
			{
				RETURN new defaults_t;
			}

			// Mismatch in expected platform
			const EMULATION_ID fileID = it->second;
			if (fileID != suspectedID)
			{
				INFO("Some of the ROM files are corrupted");
				RETURN new defaults_t;
			}
		}
#if MASQ_ENABLE_SI
		if (suspectedID == EMULATION_ID::SPACE_INVADERS_ID)
		{
			arrangeRoms(rom);
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  RETURN new spaceInvaders_t(nFiles, rom, config, isHeadlessMode);
		}
#endif
#if MASQ_ENABLE_PACMAN
		if (suspectedID == EMULATION_ID::PACMAN_ID)
		{
			arrangeRoms(rom);
			DISABLE_HEADLESS_WITH_WARNING("Headless mode is not supported for this platform; falling back to non-headless mode");  RETURN new pacMan_t(nFiles, rom, config, isHeadlessMode);
		}
#endif
	}
#endif // !__RPI_PICO__

	MASQ_UNUSED(ce);
	RETURN new defaults_t;
}

FLAG startMasquerade(int nFiles,
	std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> rom,
	ID bootType = BOOT)
{
	FLAG status = SUCCESS;

	INFO("Running Masquerade Emulator!");
#ifndef __RPI_PICO__
	INFO("If you experience screen tearing -> Please ensure V-Sync is enabled");
	INFO("Nvidia Control Panel > 3D Settings > Global settings > V-Sync -> ON");
	INFO("If you experience low/limited FPS -> Please ensure V-Sync is disabled");
	INFO("Nvidia Control Panel > 3D Settings > Global settings > V-Sync -> OFF");
#endif // !__RPI_PICO__

#ifndef __RPI_PICO__
	// Read runtime tunables from CONFIG.ini
	_XSCALE = config.get<DIM32>("mods._XSCALE", 1);
	_XFPS = config.get<DIM32>("mods._XFPS", 1);

	debugConfig._DEBUG_PPU_VIEWER_GUI = to_bool(config.get<std::string>("debug._DEBUG_PPU_VIEWER_GUI", "false"));
	debugConfig._DEBUG_PPU_VIEWER_GUI_TRIGGER = config.get<INC64>("debug._DEBUG_PPU_VIEWER_GUI_TRIGGER", 71);
	debugConfig._DEBUG_LOGGER_CLI = to_bool(config.get<std::string>("debug._DEBUG_LOGGER_CLI", "false"));
	debugConfig._DEBUG_LOGGER_CLI_MASK = config.get<MAP64>("debug._DEBUG_LOGGER_CLI_MASK", 0);

	currentEmuTheme = TO_UINT8(configToEmuThemes.at(config.get<std::string>("mods._EMULATOR_THEME", "DARK")));
	previousEmuTheme = currentEmuTheme;
#ifndef __EMSCRIPTEN__
	// To improve the FPS in emscripten builds...
	currEnVFilter = configToVFilters.at(config.get<std::string>("mods._VIDEO_EFFECTS", "LCD_FILTER"));
#endif
#endif // !__RPI_PICO__

	numberOfRomsSelected = nFiles;

#ifndef __RPI_PICO__
	CheatEngine_t* ce = new CheatEngine_t();
	ce->loadCheatNames(_CHEAT_SAVE_LOCATION);
#endif // !__RPI_PICO__

	abstractEmulation_t* toEmulate = getType(
		nFiles
		, rom
		, config
#ifndef __RPI_PICO__
		, ce
#endif // !__RPI_PICO__
	);
	Emulation_t Emulation(
		toEmulate
		, config
#ifndef __RPI_PICO__
		, ce
#endif // !__RPI_PICO__
	);
	Emulation.Start();

#ifndef __RPI_PICO__
	ce->saveCheatNames(_CHEAT_SAVE_LOCATION);
#endif // !__RPI_PICO__

	delete toEmulate; toEmulate = nullptr;

#ifndef __RPI_PICO__
	delete ce;        ce = nullptr;
#endif // !__RPI_PICO__

	MASQ_UNUSED(bootType);
	RETURN status;
}

void secondaryBootLoader(int argc,
	std::array<std::string, MAX_NUMBER_ROMS_PER_PLATFORM> argv,
	ID bootType = BOOT)
{
	if (argc == SINGLE_ROM_FILE)
	{
		INFO("ROM loaded: %s", argv[ZERO].c_str());
		INFO("ROM length: %zu", argv[ZERO].length());
		INFO("ROM contains spaces: %s", (argv[ZERO].find(' ') != std::string::npos) ? "YES" : "NO");

#ifndef __RPI_PICO__
		auto it = std::find(recentlyOpenedList.begin(), recentlyOpenedList.end(), argv[ZERO].c_str());
		if (it != recentlyOpenedList.end()) recentlyOpenedList.erase(it);
		recentlyOpenedList.push_front(argv[ZERO].c_str());
		if (recentlyOpenedList.size() > _MAX_RECENTLY_USED_LIST_SIZE) recentlyOpenedList.pop_back();
#endif // !__RPI_PICO__
	}
	else if (argc > SINGLE_ROM_FILE)
	{
		INFO("ROM files loaded:");
		for (int count = ZERO; count < argc; count++)
			INFO("  %s", argv[count].c_str());
	}

	startMasquerade(argc, argv, bootType);
}

// =========================================================
// postPrimaryBootLoader: two complete versions
//
// Desktop  : reads CONFIG.ini, sets up all paths, runs the
//            BOOT / REBOOT loop.
// RPI Pico : ROM and settings are compiled-in; just call
//            secondaryBootLoader with the built-in ROM name.
//            Populate PICO_ROM_NAME via pico_rom.h.
// =========================================================

#ifdef __RPI_PICO__

void postPrimaryBootLoader()
{
	// --- Pico boot: ROM compiled-in via pico_rom.h --------
	// Include your generated header before masquerade.cpp:
	//   #include "pico_rom.h"     // defines PICO_ROM_NAME (the ROM label string)
	//   #include "pico_config.h"  // optional: #define overrides for emulator tunables

	SETBIT(ENABLE_LOGS, LOG_VERBOSITY);
	SETBIT(ENABLE_LOGS, LOG_VERBOSITY_INFO);

	createLUTForCRC();

	romsToRun.fill("");
	romsToRun[0] = PICO_ROM_NAME; // defined in pico_rom.h

	secondaryBootLoader(1, romsToRun);
}

#else // !__RPI_PICO__ — full desktop / Emscripten version

void postPrimaryBootLoader()
{
#ifdef __EMSCRIPTEN__
	listEmFiles();
#endif

	// --- Setup all the paths ---------------------------------
#ifdef __ANDROID__
	char* prefPath = SDL_GetPrefPath("Kotambail-Hegde", "Masquerade");
	if (!prefPath)
		throw std::runtime_error(SDL_GetError());

	std::string writableDir(prefPath);
	SDL_free(prefPath);

	_CONFIG_LOCATION = writableDir + "CONFIG.ini";
	_IMGUI_LOCATION = writableDir + "IMGUI.ini";
	_FONT_LOCATION = "";
#elif defined(__EMSCRIPTEN__)
	_CONFIG_LOCATION = "/persistent/assets/CONFIG.ini";
	_FONT_LOCATION = "assets/ui/fonts/";
	_IMGUI_LOCATION = "/persistent/assets/ui/config/IMGUI.ini";
#else
	_EXE_LOCATION = getexepath().parent_path().string();
	_CONFIG_LOCATION = (std::filesystem::path(_EXE_LOCATION) / "assets" / "CONFIG.ini").string();
	_FONT_LOCATION = (std::filesystem::path(_EXE_LOCATION) / "assets" / "ui" / "fonts").string();

	// CONFIG.ini stores paths relative to the executable ("assets\saves", ...). Make that folder the working directory so they
	// resolve however the app was started (a ROM dropped on the exe, a shortcut, a terminal in another folder ...).
	// Command-line ROM paths are relative to the launch folder, so make them absolute first.
	{
		static std::vector<std::string> absoluteArgs;
		static std::vector<char*> absoluteArgv;
		std::error_code ec;
		for (int ii = ZERO; ii < gArgc; ii++)
		{
			std::string arg = gArgv[ii];
			if (ii > ZERO && std::filesystem::exists(arg, ec))
				arg = std::filesystem::absolute(arg, ec).string();
			absoluteArgs.push_back(arg);
		}
		for (auto& arg : absoluteArgs)
			absoluteArgv.push_back(arg.data());
		absoluteArgv.push_back(nullptr);
		gArgv = absoluteArgv.data();

		std::filesystem::current_path(_EXE_LOCATION, ec);
		if (ec) WARN("Could not switch the working directory to %s: %s", _EXE_LOCATION.c_str(), ec.message().c_str());
	}
#endif

	INFO("Searching for %s", _CONFIG_LOCATION.c_str());

	// Read CONFIG.ini
#ifdef __ANDROID__
	SDL_IOStream* file = SDL_IOFromFile("CONFIG.ini", "rb");

	if (!file)
	{
		throw std::runtime_error(SDL_GetError());
	}

	std::string contents;
	char buffer[4096];
	size_t bytesRead;

	while ((bytesRead = SDL_ReadIO(file, buffer, sizeof(buffer))) > ZERO)
	{
		contents.append(buffer, bytesRead);
	}

	SDL_CloseIO(file);

	std::istringstream stream(contents);
	boost::property_tree::ini_parser::read_ini(stream, config);

	// Overlay the settings saved earlier (CONFIG.ini in the app's writable folder) on top of the packaged defaults
	{
		std::string savedText;
		if (masquerade_io::readTextFile(_CONFIG_LOCATION, savedText))
		{
			try
			{
				MasqConfig_t saved;
				std::istringstream savedStream(savedText);
				boost::property_tree::ini_parser::read_ini(savedStream, saved);
				for (const auto& section : saved)
					for (const auto& item : section.second)
						config.put(section.first + "." + item.first, item.second.data());
			}
			catch (const std::exception& ex)
			{
				WARN("Ignoring the saved CONFIG.ini: %s", ex.what());
			}
		}
	}
#else
	try
	{
#ifdef __EMSCRIPTEN__
		boost::property_tree::ini_parser::read_ini("assets/CONFIG.ini", config);
#else
		boost::property_tree::ini_parser::read_ini(_CONFIG_LOCATION, config);
#endif
	}
	catch (std::exception& ex)
	{
		std::cout << ex.what() << std::endl;
		FATAL("Unable to read the CONFIG.ini");
	}

#ifdef __EMSCRIPTEN__
	{
		std::string savedText;
		if (masquerade_io::readTextFile(_CONFIG_LOCATION, savedText))
		{
			try
			{
				MasqConfig_t saved;
				std::istringstream savedStream(savedText);
				boost::property_tree::ini_parser::read_ini(savedStream, saved);
				for (const auto& section : saved)
					for (const auto& item : section.second)
						config.put(section.first + "." + item.first, item.second.data());
			}
			catch (const std::exception& ex)
			{
				WARN("Ignoring the saved CONFIG.ini: %s", ex.what());
			}
		}
	}
#endif
#endif

	// Normalize CONFIG.ini paths
	auto normalizePath = [](std::string& p) { std::replace(p.begin(), p.end(), '\\', '/'); };

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
	std::string uiWorkingDir = config.get<std::string>("internal._ui_working_directory", "");
	if (uiWorkingDir.empty()) FATAL("Could not locate the UI working directory");
	normalizePath(uiWorkingDir);
	_IMGUI_LOCATION = (std::filesystem::path(uiWorkingDir) / "IMGUI.ini").string();
#endif

	// Ensure IMGUI directory exists
	std::filesystem::create_directories(std::filesystem::path(_IMGUI_LOCATION).parent_path());

	// Create default IMGUI.ini if absent
	struct stat imguiStat;
	if (stat(_IMGUI_LOCATION.c_str(), &imguiStat) != ZERO)
	{
#ifdef __EMSCRIPTEN__
		std::filesystem::copy_file(
			"assets/ui/config/IMGUI.ini",
			_IMGUI_LOCATION,
			std::filesystem::copy_options::skip_existing
		);
#else
		std::ofstream out(_IMGUI_LOCATION);
		if (!out) throw std::runtime_error("Failed to open file: " + _IMGUI_LOCATION);

		INFO("Not able to find IMGUI.ini");
		INFO("Creating a masquerade default for now!");

		out << imguiDefaultIni;
		out.close();
#endif
	}

	INFO("Searching for %s", _IMGUI_LOCATION.c_str());
	createLUTForCRC();

#ifdef __ANDROID__
	recentlyOpenedListPath = (std::filesystem::path(writableDir) / "internal").string();
#elif defined(__EMSCRIPTEN__)
	recentlyOpenedListPath = "/persistent/assets/internal";
#else
	std::string workingDir = config.get<std::string>("internal._working_directory", "");
	if (workingDir.empty())
	{
		FATAL("Could not locate the working directory"); RETURN;
	}
	normalizePath(workingDir);
	recentlyOpenedListPath = workingDir;
#endif

	ifNoDirectoryThenCreate(recentlyOpenedListPath);

	recentlyOpenedListPath = (std::filesystem::path(recentlyOpenedListPath) / "recentlyOpenedListPath.dir").string();
	recentlyOpenedList = readDequeFromFile(recentlyOpenedListPath);

#ifdef __ANDROID__
	_CHEAT_SAVE_LOCATION = (std::filesystem::path(writableDir) / "cheats.txt").string();
#elif defined(__EMSCRIPTEN__)
	_CHEAT_SAVE_LOCATION = "/persistent/assets/internal/cheats.txt";
#else
	_CHEAT_SAVE_LOCATION = (std::filesystem::path(workingDir) / "cheats.txt").string();
	normalizePath(_CHEAT_SAVE_LOCATION);
#endif

	// --- Boot / reboot loop ----------------------------------
	BYTE bootType = BOOT;

BOOT_AGAIN:

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
	{
		// Native file dialogs can change the working directory; relative paths from CONFIG.ini expect the executable's folder
		std::error_code ec;
		std::filesystem::current_path(_EXE_LOCATION, ec);
	}
#endif

	if ((dynamicDragNDropAndMenuSelect.size() != ZERO) || (saveContextOnReboot == NO))
		romsToRun.fill("");

	if (bootType == BOOT)
	{
		for (int ii = ZERO; ii < gArgc - ONE; ii++)
			romsToRun[ii] = gArgv[ii + ONE];
		secondaryBootLoader(gArgc - ONE, romsToRun);
	}
	else
	{
		if (dynamicDragNDropAndMenuSelect.size() != ZERO)
		{
			const DIM8 numberOfInputs = static_cast<DIM8>(dynamicDragNDropAndMenuSelect.size());
			for (DIM8 ii = ZERO; ii < numberOfInputs; ii++)
				romsToRun[ii] = dynamicDragNDropAndMenuSelect[ii].c_str();
			arrangeRoms(romsToRun);
			dynamicDragNDropAndMenuSelect.clear();
			bootType = BOOT;
			secondaryBootLoader(numberOfInputs, romsToRun, bootType);
		}
		else if (rebootNeededOnMenuClick == YES)
		{
			rebootNeededOnMenuClick = NO;
			saveContextOnReboot = NO;
			secondaryBootLoader(numberOfRomsSelected, romsToRun, bootType);
		}
	}

	if (dynamicDragNDropAndMenuSelect.size() != ZERO || rebootNeededOnMenuClick == YES)
	{
		bootType = REBOOT;

		// TODO: Need a better way to handle this, platform agnostic...
		if (_DISABLE_SGB_IN_NEXT_RUN == YES)
		{
			_DISABLE_SGB_IN_NEXT_RUN = NO;
			config.put("gb_gbc._force_sgb", false);
			boost::property_tree::ini_parser::write_ini(_CONFIG_LOCATION, config);
		}

		goto BOOT_AGAIN;
	}
}

#endif // __RPI_PICO__ / !__RPI_PICO__ (postPrimaryBootLoader)

// =========================================================
// main
// =========================================================
int main(int argc, char* argv[])
{
	gArgc = argc;
	gArgv = argv;

	SETBIT(ENABLE_LOGS, LOG_VERBOSITY);
	SETBIT(ENABLE_LOGS, LOG_VERBOSITY_INFO);

#ifndef __RPI_PICO__
	// Handle --version / --help flags (desktop / CLI only)
	if (argc > ONE)
	{
		std::string arg = argv[1];
		if (arg == "--version" || arg == "-v")
		{
			LOG("%.4f\n", VERSION);
			fflush(stdout);
			RETURN 0;
		}
		else if (arg == "--help" || arg == "-h")
		{
			LOG("Masquerade Multi-System Emulator v%.4f", VERSION);

			LOG("\nUsage:");
			LOG("  masquerade [ROM_FILE...]									Load and run ROM(s)");
			LOG("  masquerade [ROM_FILE...] --headless						Load and run ROM(s) in headless mode");
			LOG("  masquerade --sha1 [ROM_FILE...] --timeout <seconds>		Load and run ROM(s) and outputs sha1(screenbuffer) at <timeout>");
			LOG("  masquerade --version										Print version and exit");
			LOG("  masquerade --help										Show this help message");

#ifndef __RPI_PICO__
			LOG("\nCPU Test / SST Modes:");

#if MASQ_ENABLE_SI
			LOG("  masquerade -8080 <test.rom>								Run Intel 8080 test");
			LOG("  masquerade -8080SST <rom> <test>							Run Intel 8080 SST");
			LOG("  masquerade -I8080SST <rom> <test>						Run Intel 8080 SST");
#endif

#if MASQ_ENABLE_PACMAN
			LOG("  masquerade -Z80 <test.rom>								Run Z80 test");
			LOG("  masquerade -Z80SST <rom> <test>							Run Z80 SST");
#endif

#if MASQ_ENABLE_NES
			LOG("  masquerade -6502 <test.rom>								Run 6502 test");
			LOG("  masquerade -R6502SST <rom> <test>						Run Ricoh 2A03 / NES 6502 SST");
			LOG("  masquerade -N6502SST <rom> <test>						Run Ricoh 2A03 / NES 6502 SST");
#endif

#if MASQ_ENABLE_GBC
			LOG("  masquerade -SM83SST <rom> <test>							Run SM83 SST");
#endif

#if MASQ_ENABLE_GBA
			LOG("  masquerade -ARM7TDMISST <rom> <test>						Run ARM7TDMI SST");
#endif

			LOG("\nGBA Compare / Replay:");

#if MASQ_ENABLE_GBA
			LOG("  masquerade -C <rom.gba> <reference>						Compare against reference");
			LOG("  masquerade -R <rom.gba> <reference>						Replay mode (not supported)");
#endif

			LOG("\nMulti-ROM Systems:");
			LOG("  masquerade <4 ROMs>										Space Invaders");
			LOG("  masquerade <10 ROMs>										Pac-Man");
			LOG("  masquerade <13 ROMs>										Ms. Pac-Man");
#endif // !__RPI_PICO__

			RETURN ZERO;
		}
	}

#ifdef __EMSCRIPTEN__
	INFO("Masquerade running in emscripten mode");
	mountPersistentFS(postPrimaryBootLoader);
#else
	postPrimaryBootLoader();
#endif

#else // __RPI_PICO__
	if (PANEL_INIT() != SUCCESS)
	{
		FATAL("Failed to initialize panel"); RETURN -ONE;
	}
	PANEL_BACKEND_INIT();
	PANEL_BACKEND_CLEAR(PixelToRGB565_fast(WHITE));

	// Pico: no arg parsing, no OS, no filesystem.
	// postPrimaryBootLoader() boots directly from compiled-in ROM.
	postPrimaryBootLoader();

#endif // __RPI_PICO__

	RETURN ZERO;
}

#pragma endregion BOOT_UP