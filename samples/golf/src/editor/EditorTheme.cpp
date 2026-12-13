/*-----------------------------------------------------------------------

Matt Marchant 2026
http://trederia.blogspot.com

Super Video Golf - zlib licence.

This software is provided 'as-is', without any express or
implied warranty.In no event will the authors be held
liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions :

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but
is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any
source distribution.

-----------------------------------------------------------------------*/

#include "SharedProjectData.hpp"

#include <crogine/gui/Gui.hpp>

void applyEgaStyle()
{
	//DOS-EGA style
	ImGuiStyle& style = ImGui::GetStyle();

	style.Alpha = 1.0f;
	style.DisabledAlpha = 0.6f;
	style.WindowPadding = ImVec2(8.0f, 8.0f);
	style.WindowRounding = 0.0f;
	style.WindowBorderSize = 1.0f;
	style.WindowMinSize = ImVec2(32.0f, 32.0f);
	style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
	style.WindowMenuButtonPosition = ImGuiDir_Left;
	style.ChildRounding = 0.0f;
	style.ChildBorderSize = 1.0f;
	style.PopupRounding = 0.0f;
	style.PopupBorderSize = 1.0f;
	style.FramePadding = ImVec2(4.0f, 3.0f);
	style.FrameRounding = 0.0f;
	style.FrameBorderSize = 0.0f;
	style.ItemSpacing = ImVec2(8.0f, 4.0f);
	style.ItemInnerSpacing = ImVec2(4.0f, 4.0f);
	style.CellPadding = ImVec2(4.0f, 2.0f);
	style.IndentSpacing = 21.0f;
	style.ColumnsMinSpacing = 6.0f;
	style.ScrollbarSize = 16.0f;
	style.ScrollbarRounding = 0.0f;
	style.GrabMinSize = 10.0f;
	style.GrabRounding = 0.0f;
	style.TabRounding = 0.0f;
	style.TabBorderSize = 0.0f;
	//style.TabMinWidthForCloseButton = 0.0f;
	style.ColorButtonPosition = ImGuiDir_Right;
	style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
	style.SelectableTextAlign = ImVec2(0.0f, 0.0f);

	style.Colors[ImGuiCol_Text] = ImVec4(1.0f, 0.99999f, 0.99999f, 1.0f);
	style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.33333334f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_WindowBg] = ImVec4(0.0f, 0.0f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_ChildBg] = ImVec4(0.33333334f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_PopupBg] = ImVec4(0.0f, 0.0f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_Border] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	style.Colors[ImGuiCol_FrameBg] = ImVec4(0.33333334f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.0f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TitleBg] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(1.0f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.33333334f, 0.33333334f, 1.0f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_Button] = ImVec4(0.0f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.33333334f, 1.0f, 1.0f, 1.0f);
	style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_Header] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.0f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_HeaderActive] = ImVec4(1.0f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_Separator] = ImVec4(0.33333334f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(1.0f, 0.99999f, 0.99999f, 1.0f);
	style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(1.0f, 0.99999f, 0.99999f, 1.0f);
	style.Colors[ImGuiCol_Tab] = ImVec4(0.0f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_TabHovered] = ImVec4(0.33333334f, 1.0f, 1.0f, 1.0f);
	style.Colors[ImGuiCol_TabActive] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.28235295f, 0.28235295f, 0.5686275f, 0.8212f);
	style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.34901962f, 0.34901962f, 0.6509804f, 0.8372f);
	style.Colors[ImGuiCol_PlotLines] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_PlotHistogram] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.6666667f, 0.33333334f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.6666667f, 0.0f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TableBorderStrong] = ImVec4(0.33333334f, 0.33333334f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.6666667f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.07f);
	style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.0f, 0.0f, 1.0f, 0.35f);
	style.Colors[ImGuiCol_DragDropTarget] = ImVec4(1.0f, 1.0f, 0.33333334f, 1.0f);
	style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.0f, 0.6666667f, 0.6666667f, 1.0f);
	style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.0f, 1.0f, 1.0f, 0.7f);
	style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.8f, 0.8f, 0.8f, 0.2f);
	style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.2f, 0.2f, 0.2f, 0.35f);

	//load specific fonts
	auto* fonts = ImGui::GetIO().Fonts;

	ImFontConfig config;
	config.MergeMode = false;
	config.Flags &= ~ImFontFlags_ImplicitRefSize;
	config.FontLoaderFlags |= (1 << 8) | (1 << 9); /*ImGuiFreeTypeBuilderFlags_LoadColor | ImGuiFreeTypeBuilderFlags_LoadBitmap*/;
	//config.OversampleH = config.OversampleV = 1;

	const auto rp = cro::FileSystem::getResourcePath();
	auto* defaultFont = fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/IBM_CGA.ttf")), 0.f, &config);

	if (!defaultFont)
	{
		LogI << "[ImGui] Failed loading default font - this can and will lead to crashes!" << std::endl;
	}

	fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSans-Regular.ttf")), 0.f, &config); //cyrillic, greek, vietnamese
	//fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSans-Regular.ttf")), 0.f, &config/*, fonts->GetGlyphRangesGreek()*/);
	//fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSans-Regular.ttf")), 0.f, &config/*, fonts->GetGlyphRangesVietnamese()*/);
	fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSansThai-Regular.ttf")), 0.f, &config);
	fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSansKR-Regular.ttf")), 0.f, &config);
	fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSansJP-Regular.ttf")), 0.f, &config);
	fonts->AddFontFromFileTTF(U8PATH_CAST((rp / "assets/golf/fonts/NotoSansTC-Regular.ttf")), 0.f, &config);

	//ImFontConfig configB;
	//configB.FontLoaderFlags |= (1 << 8) | (1 << 9);

	config.ExtraSizeScale = 0.75f;

	std::filesystem::path emojiFontPath = "C:/Windows/Fonts/seguiemj.ttf";
#ifdef _WIN32
	if (cro::FileSystem::fileExists(emojiFontPath))
	{
		fonts->AddFontFromFileTTF(U8PATH_CAST(emojiFontPath), 0.f, &config);
	}
	else
#endif
	{
		emojiFontPath = rp / "assets/golf/fonts/TwemojiCOLRv0.ttf";
		if (!fonts->AddFontFromFileTTF(U8PATH_CAST(emojiFontPath), 0.f, &config))
		{
			LogW << "failed loading emoji font - this will probably cause a crash when trying to send chat messages!" << std::endl;
		}
	}

	fonts->Build();
}