/**************************************************************************/
/*  main_editor_ui.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/
/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.h"
#include "core/version_generated.gen.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/os/condition_variable.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/templates/rb_set.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

extern bool s_quit_requested;

#ifdef TOOLS_ENABLED
/**
 * "Tools TRanslate". Performs string replacement for internationalization
 * within the editor. A translation context can optionally be specified to
 * disambiguate between identical source strings in translations. When
 * placeholders are desired, use `vformat(TTR("Example: %s"), some_string)`.
 * If a string mentions a quantity (and may therefore need a dynamic plural form),
 * use `TTRN()` instead of `TTR()`.
 *
 * NOTE: Only use `TTR()` in editor-only code (typically within the `editor/` folder).
 * For translations that can be supplied by exported projects, use `RTR()` instead.
 */
String TTR(const String& p_text, const String& p_context)
{
	if (TranslationServer::is_initialized()) {
		return TranslationServer::get_editor_domain()->translate(
			p_text, p_context);
	}

	return p_text;
}

/**
 * "Tools TRanslate for N items". Performs string replacement for
 * internationalization within the editor. A translation context can optionally
 * be specified to disambiguate between identical source strings in
 * translations. Use `TTR()` if the string doesn't need dynamic plural form.
 * When placeholders are desired, use
 * `vformat(TTRN("%d item", "%d items", some_integer), some_integer)`.
 * The placeholder must be present in both strings to avoid run-time warnings in `vformat()`.
 *
 * NOTE: Only use `TTRN()` in editor-only code (typically within the `editor/` folder).
 * For translations that can be supplied by exported projects, use `RTRN()` instead.
 */
String TTRN(const String& p_text, const String& p_text_plural, int p_n, const String& p_context)
{
	if (TranslationServer::is_initialized()) {
		return TranslationServer::get_editor_domain()->translate_plural(
			p_text, p_text_plural, p_n, p_context);
	}

	// Return message based on English plural rule if translation is not possible.
	if (p_n == 1) {
		return p_text;
	}
	return p_text_plural;
}

/**
 * "Docs TRanslate". Used for the editor class reference documentation,
 * handling descriptions extracted from the XML.
 * It also replaces `$DOCS_URL` with the actual URL to the documentation's branch,
 * to allow dehardcoding it in the XML and doing proper substitutions everywhere.
 */
String DTR(const String& p_text, const String& p_context)
{
	// Comes straight from the XML, so remove indentation and any trailing whitespace.
	const String text = p_text.dedent().strip_edges();

	if (TranslationServer::is_initialized()) {
		return String(
			TranslationServer::get_doc_domain()->translate(text, p_context))
			.replace("$DOCS_URL", VLTR_VERSION_DOCS_URL);
	}

	return text.replace("$DOCS_URL", VLTR_VERSION_DOCS_URL);
}

/**
 * "Docs TRanslate for N items". Used for the editor class reference documentation
 * (with support for plurals), handling descriptions extracted from the XML.
 * It also replaces `$DOCS_URL` with the actual URL to the documentation's branch,
 * to allow dehardcoding it in the XML and doing proper substitutions everywhere.
 */
String DTRN(const String& p_text, const String& p_text_plural, int p_n, const String& p_context)
{
	const String text = p_text.dedent().strip_edges();
	const String text_plural = p_text_plural.dedent().strip_edges();

	if (TranslationServer::is_initialized()) {
		return String(TranslationServer::get_doc_domain()->translate_plural(
						  text, text_plural, p_n, p_context))
			.replace("$DOCS_URL", VLTR_VERSION_DOCS_URL);
	}

	// Return message based on English plural rule if translation is not possible.
	if (p_n == 1) {
		return text.replace("$DOCS_URL", VLTR_VERSION_DOCS_URL);
	}
	return text_plural.replace("$DOCS_URL", VLTR_VERSION_DOCS_URL);
}
#endif

/**
 * "Run-time TRanslate". Performs string replacement f
or internationalization
 * without the editor. A translation context can optionally be specified to
 * disambiguate between identical source strings in translations. When
 * placeholders are desired, use `vformat(RTR("Example: %s"), some_string)`.
 * If a string mentions a quantity (and may therefore need a dynamic plural form),
 * use `RTRN()` instead of `RTR()`.
 *
 * NOTE: Do not use `RTR()` in editor-only code (typically within the `editor/`
 * folder). For editor translations, use `TTR()` instead.
 */
String RTR(const String& p_text, const String& p_context)
{
	if (TranslationServer::is_initialized()) {
#ifdef TOOLS_ENABLED
		String rtr =
			TranslationServer::get_editor_domain()->translate(p_text, p_context);
		if (!rtr.is_empty() && rtr != p_text) {
			return rtr;
		}
#endif // TOOLS_ENABLED
		return TranslationServer::translate(p_text, p_context);
	}

	return p_text;
}

/**
 * "Run-time TRanslate for N items". Performs string replacement for
 * internationalization without the editor. A translation context can optionally
 * be specified to disambiguate between identical source strings in translations.
 * Use `RTR()` if the string doesn't need dynamic plural form. When placeholders
 * are desired, use `vformat(RTRN("%d item", "%d items", some_integer), some_integer)`.
 * The placeholder must be present in both strings to avoid run-time warnings in `vformat()`.
 *
 * NOTE: Do not use `RTRN()` in editor-only code (typically within the `editor/`
 * folder). For editor translations, use `TTRN()` instead.
 */
String RTRN(const String& p_text, const String& p_text_plural, int p_n, const String& p_context)
{
	if (TranslationServer::is_initialized()) {
#ifdef TOOLS_ENABLED
		String rtr = TranslationServer::get_editor_domain()->translate_plural(
			p_text, p_text_plural, p_n, p_context);
		if (!rtr.is_empty() && rtr != p_text && rtr != p_text_plural) {
			return rtr;
		}
#endif // TOOLS_ENABLED
		return TranslationServer::translate_plural(
			p_text, p_text_plural, p_n, p_context);
	}

	// Return message based on English plural rule if translation is not possible.
	if (p_n == 1) {
		return p_text;
	}
	return p_text_plural;
}

// This file was generated using the `misc/scripts/char_range_fetch.py` script.

// Unicode Derived Core Properties
// Source: https://www.unicode.org/Public/17.0.0/ucd/DerivedCoreProperties.txt

const int xid_start_size = 692;
const CharRange xid_start[xid_start_size] = {
	{ 0x41, 0x5a },
	{ 0x5f, 0x5f },
	{ 0x61, 0x7a },
	{ 0xaa, 0xaa },
	{ 0xb5, 0xb5 },
	{ 0xba, 0xba },
	{ 0xc0, 0xd6 },
	{ 0xd8, 0xf6 },
	{ 0xf8, 0x2c1 },
	{ 0x2c6, 0x2d1 },
	{ 0x2e0, 0x2e4 },
	{ 0x2ec, 0x2ec },
	{ 0x2ee, 0x2ee },
	{ 0x370, 0x374 },
	{ 0x376, 0x377 },
	{ 0x37b, 0x37d },
	{ 0x37f, 0x37f },
	{ 0x386, 0x386 },
	{ 0x388, 0x38a },
	{ 0x38c, 0x38c },
	{ 0x38e, 0x3a1 },
	{ 0x3a3, 0x3f5 },
	{ 0x3f7, 0x481 },
	{ 0x48a, 0x52f },
	{ 0x531, 0x556 },
	{ 0x559, 0x559 },
	{ 0x560, 0x588 },
	{ 0x5d0, 0x5ea },
	{ 0x5ef, 0x5f2 },
	{ 0x620, 0x64a },
	{ 0x66e, 0x66f },
	{ 0x671, 0x6d3 },
	{ 0x6d5, 0x6d5 },
	{ 0x6e5, 0x6e6 },
	{ 0x6ee, 0x6ef },
	{ 0x6fa, 0x6fc },
	{ 0x6ff, 0x6ff },
	{ 0x710, 0x710 },
	{ 0x712, 0x72f },
	{ 0x74d, 0x7a5 },
	{ 0x7b1, 0x7b1 },
	{ 0x7ca, 0x7ea },
	{ 0x7f4, 0x7f5 },
	{ 0x7fa, 0x7fa },
	{ 0x800, 0x815 },
	{ 0x81a, 0x81a },
	{ 0x824, 0x824 },
	{ 0x828, 0x828 },
	{ 0x840, 0x858 },
	{ 0x860, 0x86a },
	{ 0x870, 0x887 },
	{ 0x889, 0x88f },
	{ 0x8a0, 0x8c9 },
	{ 0x904, 0x939 },
	{ 0x93d, 0x93d },
	{ 0x950, 0x950 },
	{ 0x958, 0x961 },
	{ 0x971, 0x980 },
	{ 0x985, 0x98c },
	{ 0x98f, 0x990 },
	{ 0x993, 0x9a8 },
	{ 0x9aa, 0x9b0 },
	{ 0x9b2, 0x9b2 },
	{ 0x9b6, 0x9b9 },
	{ 0x9bd, 0x9bd },
	{ 0x9ce, 0x9ce },
	{ 0x9dc, 0x9dd },
	{ 0x9df, 0x9e1 },
	{ 0x9f0, 0x9f1 },
	{ 0x9fc, 0x9fc },
	{ 0xa05, 0xa0a },
	{ 0xa0f, 0xa10 },
	{ 0xa13, 0xa28 },
	{ 0xa2a, 0xa30 },
	{ 0xa32, 0xa33 },
	{ 0xa35, 0xa36 },
	{ 0xa38, 0xa39 },
	{ 0xa59, 0xa5c },
	{ 0xa5e, 0xa5e },
	{ 0xa72, 0xa74 },
	{ 0xa85, 0xa8d },
	{ 0xa8f, 0xa91 },
	{ 0xa93, 0xaa8 },
	{ 0xaaa, 0xab0 },
	{ 0xab2, 0xab3 },
	{ 0xab5, 0xab9 },
	{ 0xabd, 0xabd },
	{ 0xad0, 0xad0 },
	{ 0xae0, 0xae1 },
	{ 0xaf9, 0xaf9 },
	{ 0xb05, 0xb0c },
	{ 0xb0f, 0xb10 },
	{ 0xb13, 0xb28 },
	{ 0xb2a, 0xb30 },
	{ 0xb32, 0xb33 },
	{ 0xb35, 0xb39 },
	{ 0xb3d, 0xb3d },
	{ 0xb5c, 0xb5d },
	{ 0xb5f, 0xb61 },
	{ 0xb71, 0xb71 },
	{ 0xb83, 0xb83 },
	{ 0xb85, 0xb8a },
	{ 0xb8e, 0xb90 },
	{ 0xb92, 0xb95 },
	{ 0xb99, 0xb9a },
	{ 0xb9c, 0xb9c },
	{ 0xb9e, 0xb9f },
	{ 0xba3, 0xba4 },
	{ 0xba8, 0xbaa },
	{ 0xbae, 0xbb9 },
	{ 0xbd0, 0xbd0 },
	{ 0xc05, 0xc0c },
	{ 0xc0e, 0xc10 },
	{ 0xc12, 0xc28 },
	{ 0xc2a, 0xc39 },
	{ 0xc3d, 0xc3d },
	{ 0xc58, 0xc5a },
	{ 0xc5c, 0xc5d },
	{ 0xc60, 0xc61 },
	{ 0xc80, 0xc80 },
	{ 0xc85, 0xc8c },
	{ 0xc8e, 0xc90 },
	{ 0xc92, 0xca8 },
	{ 0xcaa, 0xcb3 },
	{ 0xcb5, 0xcb9 },
	{ 0xcbd, 0xcbd },
	{ 0xcdc, 0xcde },
	{ 0xce0, 0xce1 },
	{ 0xcf1, 0xcf2 },
	{ 0xd04, 0xd0c },
	{ 0xd0e, 0xd10 },
	{ 0xd12, 0xd3a },
	{ 0xd3d, 0xd3d },
	{ 0xd4e, 0xd4e },
	{ 0xd54, 0xd56 },
	{ 0xd5f, 0xd61 },
	{ 0xd7a, 0xd7f },
	{ 0xd85, 0xd96 },
	{ 0xd9a, 0xdb1 },
	{ 0xdb3, 0xdbb },
	{ 0xdbd, 0xdbd },
	{ 0xdc0, 0xdc6 },
	{ 0xe01, 0xe30 },
	{ 0xe32, 0xe32 },
	{ 0xe40, 0xe46 },
	{ 0xe81, 0xe82 },
	{ 0xe84, 0xe84 },
	{ 0xe86, 0xe8a },
	{ 0xe8c, 0xea3 },
	{ 0xea5, 0xea5 },
	{ 0xea7, 0xeb0 },
	{ 0xeb2, 0xeb2 },
	{ 0xebd, 0xebd },
	{ 0xec0, 0xec4 },
	{ 0xec6, 0xec6 },
	{ 0xedc, 0xedf },
	{ 0xf00, 0xf00 },
	{ 0xf40, 0xf47 },
	{ 0xf49, 0xf6c },
	{ 0xf88, 0xf8c },
	{ 0x1000, 0x102a },
	{ 0x103f, 0x103f },
	{ 0x1050, 0x1055 },
	{ 0x105a, 0x105d },
	{ 0x1061, 0x1061 },
	{ 0x1065, 0x1066 },
	{ 0x106e, 0x1070 },
	{ 0x1075, 0x1081 },
	{ 0x108e, 0x108e },
	{ 0x10a0, 0x10c5 },
	{ 0x10c7, 0x10c7 },
	{ 0x10cd, 0x10cd },
	{ 0x10d0, 0x10fa },
	{ 0x10fc, 0x1248 },
	{ 0x124a, 0x124d },
	{ 0x1250, 0x1256 },
	{ 0x1258, 0x1258 },
	{ 0x125a, 0x125d },
	{ 0x1260, 0x1288 },
	{ 0x128a, 0x128d },
	{ 0x1290, 0x12b0 },
	{ 0x12b2, 0x12b5 },
	{ 0x12b8, 0x12be },
	{ 0x12c0, 0x12c0 },
	{ 0x12c2, 0x12c5 },
	{ 0x12c8, 0x12d6 },
	{ 0x12d8, 0x1310 },
	{ 0x1312, 0x1315 },
	{ 0x1318, 0x135a },
	{ 0x1380, 0x138f },
	{ 0x13a0, 0x13f5 },
	{ 0x13f8, 0x13fd },
	{ 0x1401, 0x166c },
	{ 0x166f, 0x167f },
	{ 0x1681, 0x169a },
	{ 0x16a0, 0x16ea },
	{ 0x16ee, 0x16f8 },
	{ 0x1700, 0x1711 },
	{ 0x171f, 0x1731 },
	{ 0x1740, 0x1751 },
	{ 0x1760, 0x176c },
	{ 0x176e, 0x1770 },
	{ 0x1780, 0x17b3 },
	{ 0x17d7, 0x17d7 },
	{ 0x17dc, 0x17dc },
	{ 0x1820, 0x1878 },
	{ 0x1880, 0x18a8 },
	{ 0x18aa, 0x18aa },
	{ 0x18b0, 0x18f5 },
	{ 0x1900, 0x191e },
	{ 0x1950, 0x196d },
	{ 0x1970, 0x1974 },
	{ 0x1980, 0x19ab },
	{ 0x19b0, 0x19c9 },
	{ 0x1a00, 0x1a16 },
	{ 0x1a20, 0x1a54 },
	{ 0x1aa7, 0x1aa7 },
	{ 0x1b05, 0x1b33 },
	{ 0x1b45, 0x1b4c },
	{ 0x1b83, 0x1ba0 },
	{ 0x1bae, 0x1baf },
	{ 0x1bba, 0x1be5 },
	{ 0x1c00, 0x1c23 },
	{ 0x1c4d, 0x1c4f },
	{ 0x1c5a, 0x1c7d },
	{ 0x1c80, 0x1c8a },
	{ 0x1c90, 0x1cba },
	{ 0x1cbd, 0x1cbf },
	{ 0x1ce9, 0x1cec },
	{ 0x1cee, 0x1cf3 },
	{ 0x1cf5, 0x1cf6 },
	{ 0x1cfa, 0x1cfa },
	{ 0x1d00, 0x1dbf },
	{ 0x1e00, 0x1f15 },
	{ 0x1f18, 0x1f1d },
	{ 0x1f20, 0x1f45 },
	{ 0x1f48, 0x1f4d },
	{ 0x1f50, 0x1f57 },
	{ 0x1f59, 0x1f59 },
	{ 0x1f5b, 0x1f5b },
	{ 0x1f5d, 0x1f5d },
	{ 0x1f5f, 0x1f7d },
	{ 0x1f80, 0x1fb4 },
	{ 0x1fb6, 0x1fbc },
	{ 0x1fbe, 0x1fbe },
	{ 0x1fc2, 0x1fc4 },
	{ 0x1fc6, 0x1fcc },
	{ 0x1fd0, 0x1fd3 },
	{ 0x1fd6, 0x1fdb },
	{ 0x1fe0, 0x1fec },
	{ 0x1ff2, 0x1ff4 },
	{ 0x1ff6, 0x1ffc },
	{ 0x2071, 0x2071 },
	{ 0x207f, 0x207f },
	{ 0x2090, 0x209c },
	{ 0x2102, 0x2102 },
	{ 0x2107, 0x2107 },
	{ 0x210a, 0x2113 },
	{ 0x2115, 0x2115 },
	{ 0x2118, 0x211d },
	{ 0x2124, 0x2124 },
	{ 0x2126, 0x2126 },
	{ 0x2128, 0x2128 },
	{ 0x212a, 0x2139 },
	{ 0x213c, 0x213f },
	{ 0x2145, 0x2149 },
	{ 0x214e, 0x214e },
	{ 0x2160, 0x2188 },
	{ 0x2c00, 0x2ce4 },
	{ 0x2ceb, 0x2cee },
	{ 0x2cf2, 0x2cf3 },
	{ 0x2d00, 0x2d25 },
	{ 0x2d27, 0x2d27 },
	{ 0x2d2d, 0x2d2d },
	{ 0x2d30, 0x2d67 },
	{ 0x2d6f, 0x2d6f },
	{ 0x2d80, 0x2d96 },
	{ 0x2da0, 0x2da6 },
	{ 0x2da8, 0x2dae },
	{ 0x2db0, 0x2db6 },
	{ 0x2db8, 0x2dbe },
	{ 0x2dc0, 0x2dc6 },
	{ 0x2dc8, 0x2dce },
	{ 0x2dd0, 0x2dd6 },
	{ 0x2dd8, 0x2dde },
	{ 0x3005, 0x3007 },
	{ 0x3021, 0x3029 },
	{ 0x3031, 0x3035 },
	{ 0x3038, 0x303c },
	{ 0x3041, 0x3096 },
	{ 0x309d, 0x309f },
	{ 0x30a1, 0x30fa },
	{ 0x30fc, 0x30ff },
	{ 0x3105, 0x312f },
	{ 0x3131, 0x318e },
	{ 0x31a0, 0x31bf },
	{ 0x31f0, 0x31ff },
	{ 0x3400, 0x4dbf },
	{ 0x4e00, 0xa48c },
	{ 0xa4d0, 0xa4fd },
	{ 0xa500, 0xa60c },
	{ 0xa610, 0xa61f },
	{ 0xa62a, 0xa62b },
	{ 0xa640, 0xa66e },
	{ 0xa67f, 0xa69d },
	{ 0xa6a0, 0xa6ef },
	{ 0xa717, 0xa71f },
	{ 0xa722, 0xa788 },
	{ 0xa78b, 0xa7dc },
	{ 0xa7f1, 0xa801 },
	{ 0xa803, 0xa805 },
	{ 0xa807, 0xa80a },
	{ 0xa80c, 0xa822 },
	{ 0xa840, 0xa873 },
	{ 0xa882, 0xa8b3 },
	{ 0xa8f2, 0xa8f7 },
	{ 0xa8fb, 0xa8fb },
	{ 0xa8fd, 0xa8fe },
	{ 0xa90a, 0xa925 },
	{ 0xa930, 0xa946 },
	{ 0xa960, 0xa97c },
	{ 0xa984, 0xa9b2 },
	{ 0xa9cf, 0xa9cf },
	{ 0xa9e0, 0xa9e4 },
	{ 0xa9e6, 0xa9ef },
	{ 0xa9fa, 0xa9fe },
	{ 0xaa00, 0xaa28 },
	{ 0xaa40, 0xaa42 },
	{ 0xaa44, 0xaa4b },
	{ 0xaa60, 0xaa76 },
	{ 0xaa7a, 0xaa7a },
	{ 0xaa7e, 0xaaaf },
	{ 0xaab1, 0xaab1 },
	{ 0xaab5, 0xaab6 },
	{ 0xaab9, 0xaabd },
	{ 0xaac0, 0xaac0 },
	{ 0xaac2, 0xaac2 },
	{ 0xaadb, 0xaadd },
	{ 0xaae0, 0xaaea },
	{ 0xaaf2, 0xaaf4 },
	{ 0xab01, 0xab06 },
	{ 0xab09, 0xab0e },
	{ 0xab11, 0xab16 },
	{ 0xab20, 0xab26 },
	{ 0xab28, 0xab2e },
	{ 0xab30, 0xab5a },
	{ 0xab5c, 0xab69 },
	{ 0xab70, 0xabe2 },
	{ 0xac00, 0xd7a3 },
	{ 0xd7b0, 0xd7c6 },
	{ 0xd7cb, 0xd7fb },
	{ 0xf900, 0xfa6d },
	{ 0xfa70, 0xfad9 },
	{ 0xfb00, 0xfb06 },
	{ 0xfb13, 0xfb17 },
	{ 0xfb1d, 0xfb1d },
	{ 0xfb1f, 0xfb28 },
	{ 0xfb2a, 0xfb36 },
	{ 0xfb38, 0xfb3c },
	{ 0xfb3e, 0xfb3e },
	{ 0xfb40, 0xfb41 },
	{ 0xfb43, 0xfb44 },
	{ 0xfb46, 0xfbb1 },
	{ 0xfbd3, 0xfc5d },
	{ 0xfc64, 0xfd3d },
	{ 0xfd50, 0xfd8f },
	{ 0xfd92, 0xfdc7 },
	{ 0xfdf0, 0xfdf9 },
	{ 0xfe71, 0xfe71 },
	{ 0xfe73, 0xfe73 },
	{ 0xfe77, 0xfe77 },
	{ 0xfe79, 0xfe79 },
	{ 0xfe7b, 0xfe7b },
	{ 0xfe7d, 0xfe7d },
	{ 0xfe7f, 0xfefc },
	{ 0xff21, 0xff3a },
	{ 0xff41, 0xff5a },
	{ 0xff66, 0xff9d },
	{ 0xffa0, 0xffbe },
	{ 0xffc2, 0xffc7 },
	{ 0xffca, 0xffcf },
	{ 0xffd2, 0xffd7 },
	{ 0xffda, 0xffdc },
	{ 0x10000, 0x1000b },
	{ 0x1000d, 0x10026 },
	{ 0x10028, 0x1003a },
	{ 0x1003c, 0x1003d },
	{ 0x1003f, 0x1004d },
	{ 0x10050, 0x1005d },
	{ 0x10080, 0x100fa },
	{ 0x10140, 0x10174 },
	{ 0x10280, 0x1029c },
	{ 0x102a0, 0x102d0 },
	{ 0x10300, 0x1031f },
	{ 0x1032d, 0x1034a },
	{ 0x10350, 0x10375 },
	{ 0x10380, 0x1039d },
	{ 0x103a0, 0x103c3 },
	{ 0x103c8, 0x103cf },
	{ 0x103d1, 0x103d5 },
	{ 0x10400, 0x1049d },
	{ 0x104b0, 0x104d3 },
	{ 0x104d8, 0x104fb },
	{ 0x10500, 0x10527 },
	{ 0x10530, 0x10563 },
	{ 0x10570, 0x1057a },
	{ 0x1057c, 0x1058a },
	{ 0x1058c, 0x10592 },
	{ 0x10594, 0x10595 },
	{ 0x10597, 0x105a1 },
	{ 0x105a3, 0x105b1 },
	{ 0x105b3, 0x105b9 },
	{ 0x105bb, 0x105bc },
	{ 0x105c0, 0x105f3 },
	{ 0x10600, 0x10736 },
	{ 0x10740, 0x10755 },
	{ 0x10760, 0x10767 },
	{ 0x10780, 0x10785 },
	{ 0x10787, 0x107b0 },
	{ 0x107b2, 0x107ba },
	{ 0x10800, 0x10805 },
	{ 0x10808, 0x10808 },
	{ 0x1080a, 0x10835 },
	{ 0x10837, 0x10838 },
	{ 0x1083c, 0x1083c },
	{ 0x1083f, 0x10855 },
	{ 0x10860, 0x10876 },
	{ 0x10880, 0x1089e },
	{ 0x108e0, 0x108f2 },
	{ 0x108f4, 0x108f5 },
	{ 0x10900, 0x10915 },
	{ 0x10920, 0x10939 },
	{ 0x10940, 0x10959 },
	{ 0x10980, 0x109b7 },
	{ 0x109be, 0x109bf },
	{ 0x10a00, 0x10a00 },
	{ 0x10a10, 0x10a13 },
	{ 0x10a15, 0x10a17 },
	{ 0x10a19, 0x10a35 },
	{ 0x10a60, 0x10a7c },
	{ 0x10a80, 0x10a9c },
	{ 0x10ac0, 0x10ac7 },
	{ 0x10ac9, 0x10ae4 },
	{ 0x10b00, 0x10b35 },
	{ 0x10b40, 0x10b55 },
	{ 0x10b60, 0x10b72 },
	{ 0x10b80, 0x10b91 },
	{ 0x10c00, 0x10c48 },
	{ 0x10c80, 0x10cb2 },
	{ 0x10cc0, 0x10cf2 },
	{ 0x10d00, 0x10d23 },
	{ 0x10d4a, 0x10d65 },
	{ 0x10d6f, 0x10d85 },
	{ 0x10e80, 0x10ea9 },
	{ 0x10eb0, 0x10eb1 },
	{ 0x10ec2, 0x10ec7 },
	{ 0x10f00, 0x10f1c },
	{ 0x10f27, 0x10f27 },
	{ 0x10f30, 0x10f45 },
	{ 0x10f70, 0x10f81 },
	{ 0x10fb0, 0x10fc4 },
	{ 0x10fe0, 0x10ff6 },
	{ 0x11003, 0x11037 },
	{ 0x11071, 0x11072 },
	{ 0x11075, 0x11075 },
	{ 0x11083, 0x110af },
	{ 0x110d0, 0x110e8 },
	{ 0x11103, 0x11126 },
	{ 0x11144, 0x11144 },
	{ 0x11147, 0x11147 },
	{ 0x11150, 0x11172 },
	{ 0x11176, 0x11176 },
	{ 0x11183, 0x111b2 },
	{ 0x111c1, 0x111c4 },
	{ 0x111da, 0x111da },
	{ 0x111dc, 0x111dc },
	{ 0x11200, 0x11211 },
	{ 0x11213, 0x1122b },
	{ 0x1123f, 0x11240 },
	{ 0x11280, 0x11286 },
	{ 0x11288, 0x11288 },
	{ 0x1128a, 0x1128d },
	{ 0x1128f, 0x1129d },
	{ 0x1129f, 0x112a8 },
	{ 0x112b0, 0x112de },
	{ 0x11305, 0x1130c },
	{ 0x1130f, 0x11310 },
	{ 0x11313, 0x11328 },
	{ 0x1132a, 0x11330 },
	{ 0x11332, 0x11333 },
	{ 0x11335, 0x11339 },
	{ 0x1133d, 0x1133d },
	{ 0x11350, 0x11350 },
	{ 0x1135d, 0x11361 },
	{ 0x11380, 0x11389 },
	{ 0x1138b, 0x1138b },
	{ 0x1138e, 0x1138e },
	{ 0x11390, 0x113b5 },
	{ 0x113b7, 0x113b7 },
	{ 0x113d1, 0x113d1 },
	{ 0x113d3, 0x113d3 },
	{ 0x11400, 0x11434 },
	{ 0x11447, 0x1144a },
	{ 0x1145f, 0x11461 },
	{ 0x11480, 0x114af },
	{ 0x114c4, 0x114c5 },
	{ 0x114c7, 0x114c7 },
	{ 0x11580, 0x115ae },
	{ 0x115d8, 0x115db },
	{ 0x11600, 0x1162f },
	{ 0x11644, 0x11644 },
	{ 0x11680, 0x116aa },
	{ 0x116b8, 0x116b8 },
	{ 0x11700, 0x1171a },
	{ 0x11740, 0x11746 },
	{ 0x11800, 0x1182b },
	{ 0x118a0, 0x118df },
	{ 0x118ff, 0x11906 },
	{ 0x11909, 0x11909 },
	{ 0x1190c, 0x11913 },
	{ 0x11915, 0x11916 },
	{ 0x11918, 0x1192f },
	{ 0x1193f, 0x1193f },
	{ 0x11941, 0x11941 },
	{ 0x119a0, 0x119a7 },
	{ 0x119aa, 0x119d0 },
	{ 0x119e1, 0x119e1 },
	{ 0x119e3, 0x119e3 },
	{ 0x11a00, 0x11a00 },
	{ 0x11a0b, 0x11a32 },
	{ 0x11a3a, 0x11a3a },
	{ 0x11a50, 0x11a50 },
	{ 0x11a5c, 0x11a89 },
	{ 0x11a9d, 0x11a9d },
	{ 0x11ab0, 0x11af8 },
	{ 0x11bc0, 0x11be0 },
	{ 0x11c00, 0x11c08 },
	{ 0x11c0a, 0x11c2e },
	{ 0x11c40, 0x11c40 },
	{ 0x11c72, 0x11c8f },
	{ 0x11d00, 0x11d06 },
	{ 0x11d08, 0x11d09 },
	{ 0x11d0b, 0x11d30 },
	{ 0x11d46, 0x11d46 },
	{ 0x11d60, 0x11d65 },
	{ 0x11d67, 0x11d68 },
	{ 0x11d6a, 0x11d89 },
	{ 0x11d98, 0x11d98 },
	{ 0x11db0, 0x11ddb },
	{ 0x11ee0, 0x11ef2 },
	{ 0x11f02, 0x11f02 },
	{ 0x11f04, 0x11f10 },
	{ 0x11f12, 0x11f33 },
	{ 0x11fb0, 0x11fb0 },
	{ 0x12000, 0x12399 },
	{ 0x12400, 0x1246e },
	{ 0x12480, 0x12543 },
	{ 0x12f90, 0x12ff0 },
	{ 0x13000, 0x1342f },
	{ 0x13441, 0x13446 },
	{ 0x13460, 0x143fa },
	{ 0x14400, 0x14646 },
	{ 0x16100, 0x1611d },
	{ 0x16800, 0x16a38 },
	{ 0x16a40, 0x16a5e },
	{ 0x16a70, 0x16abe },
	{ 0x16ad0, 0x16aed },
	{ 0x16b00, 0x16b2f },
	{ 0x16b40, 0x16b43 },
	{ 0x16b63, 0x16b77 },
	{ 0x16b7d, 0x16b8f },
	{ 0x16d40, 0x16d6c },
	{ 0x16e40, 0x16e7f },
	{ 0x16ea0, 0x16eb8 },
	{ 0x16ebb, 0x16ed3 },
	{ 0x16f00, 0x16f4a },
	{ 0x16f50, 0x16f50 },
	{ 0x16f93, 0x16f9f },
	{ 0x16fe0, 0x16fe1 },
	{ 0x16fe3, 0x16fe3 },
	{ 0x16ff2, 0x16ff6 },
	{ 0x17000, 0x18cd5 },
	{ 0x18cff, 0x18d1e },
	{ 0x18d80, 0x18df2 },
	{ 0x1aff0, 0x1aff3 },
	{ 0x1aff5, 0x1affb },
	{ 0x1affd, 0x1affe },
	{ 0x1b000, 0x1b122 },
	{ 0x1b132, 0x1b132 },
	{ 0x1b150, 0x1b152 },
	{ 0x1b155, 0x1b155 },
	{ 0x1b164, 0x1b167 },
	{ 0x1b170, 0x1b2fb },
	{ 0x1bc00, 0x1bc6a },
	{ 0x1bc70, 0x1bc7c },
	{ 0x1bc80, 0x1bc88 },
	{ 0x1bc90, 0x1bc99 },
	{ 0x1d400, 0x1d454 },
	{ 0x1d456, 0x1d49c },
	{ 0x1d49e, 0x1d49f },
	{ 0x1d4a2, 0x1d4a2 },
	{ 0x1d4a5, 0x1d4a6 },
	{ 0x1d4a9, 0x1d4ac },
	{ 0x1d4ae, 0x1d4b9 },
	{ 0x1d4bb, 0x1d4bb },
	{ 0x1d4bd, 0x1d4c3 },
	{ 0x1d4c5, 0x1d505 },
	{ 0x1d507, 0x1d50a },
	{ 0x1d50d, 0x1d514 },
	{ 0x1d516, 0x1d51c },
	{ 0x1d51e, 0x1d539 },
	{ 0x1d53b, 0x1d53e },
	{ 0x1d540, 0x1d544 },
	{ 0x1d546, 0x1d546 },
	{ 0x1d54a, 0x1d550 },
	{ 0x1d552, 0x1d6a5 },
	{ 0x1d6a8, 0x1d6c0 },
	{ 0x1d6c2, 0x1d6da },
	{ 0x1d6dc, 0x1d6fa },
	{ 0x1d6fc, 0x1d714 },
	{ 0x1d716, 0x1d734 },
	{ 0x1d736, 0x1d74e },
	{ 0x1d750, 0x1d76e },
	{ 0x1d770, 0x1d788 },
	{ 0x1d78a, 0x1d7a8 },
	{ 0x1d7aa, 0x1d7c2 },
	{ 0x1d7c4, 0x1d7cb },
	{ 0x1df00, 0x1df1e },
	{ 0x1df25, 0x1df2a },
	{ 0x1e030, 0x1e06d },
	{ 0x1e100, 0x1e12c },
	{ 0x1e137, 0x1e13d },
	{ 0x1e14e, 0x1e14e },
	{ 0x1e290, 0x1e2ad },
	{ 0x1e2c0, 0x1e2eb },
	{ 0x1e4d0, 0x1e4eb },
	{ 0x1e5d0, 0x1e5ed },
	{ 0x1e5f0, 0x1e5f0 },
	{ 0x1e6c0, 0x1e6de },
	{ 0x1e6e0, 0x1e6e2 },
	{ 0x1e6e4, 0x1e6e5 },
	{ 0x1e6e7, 0x1e6ed },
	{ 0x1e6f0, 0x1e6f4 },
	{ 0x1e6fe, 0x1e6ff },
	{ 0x1e7e0, 0x1e7e6 },
	{ 0x1e7e8, 0x1e7eb },
	{ 0x1e7ed, 0x1e7ee },
	{ 0x1e7f0, 0x1e7fe },
	{ 0x1e800, 0x1e8c4 },
	{ 0x1e900, 0x1e943 },
	{ 0x1e94b, 0x1e94b },
	{ 0x1ee00, 0x1ee03 },
	{ 0x1ee05, 0x1ee1f },
	{ 0x1ee21, 0x1ee22 },
	{ 0x1ee24, 0x1ee24 },
	{ 0x1ee27, 0x1ee27 },
	{ 0x1ee29, 0x1ee32 },
	{ 0x1ee34, 0x1ee37 },
	{ 0x1ee39, 0x1ee39 },
	{ 0x1ee3b, 0x1ee3b },
	{ 0x1ee42, 0x1ee42 },
	{ 0x1ee47, 0x1ee47 },
	{ 0x1ee49, 0x1ee49 },
	{ 0x1ee4b, 0x1ee4b },
	{ 0x1ee4d, 0x1ee4f },
	{ 0x1ee51, 0x1ee52 },
	{ 0x1ee54, 0x1ee54 },
	{ 0x1ee57, 0x1ee57 },
	{ 0x1ee59, 0x1ee59 },
	{ 0x1ee5b, 0x1ee5b },
	{ 0x1ee5d, 0x1ee5d },
	{ 0x1ee5f, 0x1ee5f },
	{ 0x1ee61, 0x1ee62 },
	{ 0x1ee64, 0x1ee64 },
	{ 0x1ee67, 0x1ee6a },
	{ 0x1ee6c, 0x1ee72 },
	{ 0x1ee74, 0x1ee77 },
	{ 0x1ee79, 0x1ee7c },
	{ 0x1ee7e, 0x1ee7e },
	{ 0x1ee80, 0x1ee89 },
	{ 0x1ee8b, 0x1ee9b },
	{ 0x1eea1, 0x1eea3 },
	{ 0x1eea5, 0x1eea9 },
	{ 0x1eeab, 0x1eebb },
	{ 0x20000, 0x2a6df },
	{ 0x2a700, 0x2b81d },
	{ 0x2b820, 0x2cead },
	{ 0x2ceb0, 0x2ebe0 },
	{ 0x2ebf0, 0x2ee5d },
	{ 0x2f800, 0x2fa1d },
	{ 0x30000, 0x3134a },
	{ 0x31350, 0x33479 },
};

const int xid_continue_size = 806;
const CharRange xid_continue[xid_continue_size] = {
	{ 0x30, 0x39 },
	{ 0x41, 0x5a },
	{ 0x5f, 0x5f },
	{ 0x61, 0x7a },
	{ 0xaa, 0xaa },
	{ 0xb5, 0xb5 },
	{ 0xb7, 0xb7 },
	{ 0xba, 0xba },
	{ 0xc0, 0xd6 },
	{ 0xd8, 0xf6 },
	{ 0xf8, 0x2c1 },
	{ 0x2c6, 0x2d1 },
	{ 0x2e0, 0x2e4 },
	{ 0x2ec, 0x2ec },
	{ 0x2ee, 0x2ee },
	{ 0x300, 0x374 },
	{ 0x376, 0x377 },
	{ 0x37b, 0x37d },
	{ 0x37f, 0x37f },
	{ 0x386, 0x38a },
	{ 0x38c, 0x38c },
	{ 0x38e, 0x3a1 },
	{ 0x3a3, 0x3f5 },
	{ 0x3f7, 0x481 },
	{ 0x483, 0x487 },
	{ 0x48a, 0x52f },
	{ 0x531, 0x556 },
	{ 0x559, 0x559 },
	{ 0x560, 0x588 },
	{ 0x591, 0x5bd },
	{ 0x5bf, 0x5bf },
	{ 0x5c1, 0x5c2 },
	{ 0x5c4, 0x5c5 },
	{ 0x5c7, 0x5c7 },
	{ 0x5d0, 0x5ea },
	{ 0x5ef, 0x5f2 },
	{ 0x610, 0x61a },
	{ 0x620, 0x669 },
	{ 0x66e, 0x6d3 },
	{ 0x6d5, 0x6dc },
	{ 0x6df, 0x6e8 },
	{ 0x6ea, 0x6fc },
	{ 0x6ff, 0x6ff },
	{ 0x710, 0x74a },
	{ 0x74d, 0x7b1 },
	{ 0x7c0, 0x7f5 },
	{ 0x7fa, 0x7fa },
	{ 0x7fd, 0x7fd },
	{ 0x800, 0x82d },
	{ 0x840, 0x85b },
	{ 0x860, 0x86a },
	{ 0x870, 0x887 },
	{ 0x889, 0x88f },
	{ 0x897, 0x8e1 },
	{ 0x8e3, 0x963 },
	{ 0x966, 0x96f },
	{ 0x971, 0x983 },
	{ 0x985, 0x98c },
	{ 0x98f, 0x990 },
	{ 0x993, 0x9a8 },
	{ 0x9aa, 0x9b0 },
	{ 0x9b2, 0x9b2 },
	{ 0x9b6, 0x9b9 },
	{ 0x9bc, 0x9c4 },
	{ 0x9c7, 0x9c8 },
	{ 0x9cb, 0x9ce },
	{ 0x9d7, 0x9d7 },
	{ 0x9dc, 0x9dd },
	{ 0x9df, 0x9e3 },
	{ 0x9e6, 0x9f1 },
	{ 0x9fc, 0x9fc },
	{ 0x9fe, 0x9fe },
	{ 0xa01, 0xa03 },
	{ 0xa05, 0xa0a },
	{ 0xa0f, 0xa10 },
	{ 0xa13, 0xa28 },
	{ 0xa2a, 0xa30 },
	{ 0xa32, 0xa33 },
	{ 0xa35, 0xa36 },
	{ 0xa38, 0xa39 },
	{ 0xa3c, 0xa3c },
	{ 0xa3e, 0xa42 },
	{ 0xa47, 0xa48 },
	{ 0xa4b, 0xa4d },
	{ 0xa51, 0xa51 },
	{ 0xa59, 0xa5c },
	{ 0xa5e, 0xa5e },
	{ 0xa66, 0xa75 },
	{ 0xa81, 0xa83 },
	{ 0xa85, 0xa8d },
	{ 0xa8f, 0xa91 },
	{ 0xa93, 0xaa8 },
	{ 0xaaa, 0xab0 },
	{ 0xab2, 0xab3 },
	{ 0xab5, 0xab9 },
	{ 0xabc, 0xac5 },
	{ 0xac7, 0xac9 },
	{ 0xacb, 0xacd },
	{ 0xad0, 0xad0 },
	{ 0xae0, 0xae3 },
	{ 0xae6, 0xaef },
	{ 0xaf9, 0xaff },
	{ 0xb01, 0xb03 },
	{ 0xb05, 0xb0c },
	{ 0xb0f, 0xb10 },
	{ 0xb13, 0xb28 },
	{ 0xb2a, 0xb30 },
	{ 0xb32, 0xb33 },
	{ 0xb35, 0xb39 },
	{ 0xb3c, 0xb44 },
	{ 0xb47, 0xb48 },
	{ 0xb4b, 0xb4d },
	{ 0xb55, 0xb57 },
	{ 0xb5c, 0xb5d },
	{ 0xb5f, 0xb63 },
	{ 0xb66, 0xb6f },
	{ 0xb71, 0xb71 },
	{ 0xb82, 0xb83 },
	{ 0xb85, 0xb8a },
	{ 0xb8e, 0xb90 },
	{ 0xb92, 0xb95 },
	{ 0xb99, 0xb9a },
	{ 0xb9c, 0xb9c },
	{ 0xb9e, 0xb9f },
	{ 0xba3, 0xba4 },
	{ 0xba8, 0xbaa },
	{ 0xbae, 0xbb9 },
	{ 0xbbe, 0xbc2 },
	{ 0xbc6, 0xbc8 },
	{ 0xbca, 0xbcd },
	{ 0xbd0, 0xbd0 },
	{ 0xbd7, 0xbd7 },
	{ 0xbe6, 0xbef },
	{ 0xc00, 0xc0c },
	{ 0xc0e, 0xc10 },
	{ 0xc12, 0xc28 },
	{ 0xc2a, 0xc39 },
	{ 0xc3c, 0xc44 },
	{ 0xc46, 0xc48 },
	{ 0xc4a, 0xc4d },
	{ 0xc55, 0xc56 },
	{ 0xc58, 0xc5a },
	{ 0xc5c, 0xc5d },
	{ 0xc60, 0xc63 },
	{ 0xc66, 0xc6f },
	{ 0xc80, 0xc83 },
	{ 0xc85, 0xc8c },
	{ 0xc8e, 0xc90 },
	{ 0xc92, 0xca8 },
	{ 0xcaa, 0xcb3 },
	{ 0xcb5, 0xcb9 },
	{ 0xcbc, 0xcc4 },
	{ 0xcc6, 0xcc8 },
	{ 0xcca, 0xccd },
	{ 0xcd5, 0xcd6 },
	{ 0xcdc, 0xcde },
	{ 0xce0, 0xce3 },
	{ 0xce6, 0xcef },
	{ 0xcf1, 0xcf3 },
	{ 0xd00, 0xd0c },
	{ 0xd0e, 0xd10 },
	{ 0xd12, 0xd44 },
	{ 0xd46, 0xd48 },
	{ 0xd4a, 0xd4e },
	{ 0xd54, 0xd57 },
	{ 0xd5f, 0xd63 },
	{ 0xd66, 0xd6f },
	{ 0xd7a, 0xd7f },
	{ 0xd81, 0xd83 },
	{ 0xd85, 0xd96 },
	{ 0xd9a, 0xdb1 },
	{ 0xdb3, 0xdbb },
	{ 0xdbd, 0xdbd },
	{ 0xdc0, 0xdc6 },
	{ 0xdca, 0xdca },
	{ 0xdcf, 0xdd4 },
	{ 0xdd6, 0xdd6 },
	{ 0xdd8, 0xddf },
	{ 0xde6, 0xdef },
	{ 0xdf2, 0xdf3 },
	{ 0xe01, 0xe3a },
	{ 0xe40, 0xe4e },
	{ 0xe50, 0xe59 },
	{ 0xe81, 0xe82 },
	{ 0xe84, 0xe84 },
	{ 0xe86, 0xe8a },
	{ 0xe8c, 0xea3 },
	{ 0xea5, 0xea5 },
	{ 0xea7, 0xebd },
	{ 0xec0, 0xec4 },
	{ 0xec6, 0xec6 },
	{ 0xec8, 0xece },
	{ 0xed0, 0xed9 },
	{ 0xedc, 0xedf },
	{ 0xf00, 0xf00 },
	{ 0xf18, 0xf19 },
	{ 0xf20, 0xf29 },
	{ 0xf35, 0xf35 },
	{ 0xf37, 0xf37 },
	{ 0xf39, 0xf39 },
	{ 0xf3e, 0xf47 },
	{ 0xf49, 0xf6c },
	{ 0xf71, 0xf84 },
	{ 0xf86, 0xf97 },
	{ 0xf99, 0xfbc },
	{ 0xfc6, 0xfc6 },
	{ 0x1000, 0x1049 },
	{ 0x1050, 0x109d },
	{ 0x10a0, 0x10c5 },
	{ 0x10c7, 0x10c7 },
	{ 0x10cd, 0x10cd },
	{ 0x10d0, 0x10fa },
	{ 0x10fc, 0x1248 },
	{ 0x124a, 0x124d },
	{ 0x1250, 0x1256 },
	{ 0x1258, 0x1258 },
	{ 0x125a, 0x125d },
	{ 0x1260, 0x1288 },
	{ 0x128a, 0x128d },
	{ 0x1290, 0x12b0 },
	{ 0x12b2, 0x12b5 },
	{ 0x12b8, 0x12be },
	{ 0x12c0, 0x12c0 },
	{ 0x12c2, 0x12c5 },
	{ 0x12c8, 0x12d6 },
	{ 0x12d8, 0x1310 },
	{ 0x1312, 0x1315 },
	{ 0x1318, 0x135a },
	{ 0x135d, 0x135f },
	{ 0x1369, 0x1371 },
	{ 0x1380, 0x138f },
	{ 0x13a0, 0x13f5 },
	{ 0x13f8, 0x13fd },
	{ 0x1401, 0x166c },
	{ 0x166f, 0x167f },
	{ 0x1681, 0x169a },
	{ 0x16a0, 0x16ea },
	{ 0x16ee, 0x16f8 },
	{ 0x1700, 0x1715 },
	{ 0x171f, 0x1734 },
	{ 0x1740, 0x1753 },
	{ 0x1760, 0x176c },
	{ 0x176e, 0x1770 },
	{ 0x1772, 0x1773 },
	{ 0x1780, 0x17d3 },
	{ 0x17d7, 0x17d7 },
	{ 0x17dc, 0x17dd },
	{ 0x17e0, 0x17e9 },
	{ 0x180b, 0x180d },
	{ 0x180f, 0x1819 },
	{ 0x1820, 0x1878 },
	{ 0x1880, 0x18aa },
	{ 0x18b0, 0x18f5 },
	{ 0x1900, 0x191e },
	{ 0x1920, 0x192b },
	{ 0x1930, 0x193b },
	{ 0x1946, 0x196d },
	{ 0x1970, 0x1974 },
	{ 0x1980, 0x19ab },
	{ 0x19b0, 0x19c9 },
	{ 0x19d0, 0x19da },
	{ 0x1a00, 0x1a1b },
	{ 0x1a20, 0x1a5e },
	{ 0x1a60, 0x1a7c },
	{ 0x1a7f, 0x1a89 },
	{ 0x1a90, 0x1a99 },
	{ 0x1aa7, 0x1aa7 },
	{ 0x1ab0, 0x1abd },
	{ 0x1abf, 0x1add },
	{ 0x1ae0, 0x1aeb },
	{ 0x1b00, 0x1b4c },
	{ 0x1b50, 0x1b59 },
	{ 0x1b6b, 0x1b73 },
	{ 0x1b80, 0x1bf3 },
	{ 0x1c00, 0x1c37 },
	{ 0x1c40, 0x1c49 },
	{ 0x1c4d, 0x1c7d },
	{ 0x1c80, 0x1c8a },
	{ 0x1c90, 0x1cba },
	{ 0x1cbd, 0x1cbf },
	{ 0x1cd0, 0x1cd2 },
	{ 0x1cd4, 0x1cfa },
	{ 0x1d00, 0x1f15 },
	{ 0x1f18, 0x1f1d },
	{ 0x1f20, 0x1f45 },
	{ 0x1f48, 0x1f4d },
	{ 0x1f50, 0x1f57 },
	{ 0x1f59, 0x1f59 },
	{ 0x1f5b, 0x1f5b },
	{ 0x1f5d, 0x1f5d },
	{ 0x1f5f, 0x1f7d },
	{ 0x1f80, 0x1fb4 },
	{ 0x1fb6, 0x1fbc },
	{ 0x1fbe, 0x1fbe },
	{ 0x1fc2, 0x1fc4 },
	{ 0x1fc6, 0x1fcc },
	{ 0x1fd0, 0x1fd3 },
	{ 0x1fd6, 0x1fdb },
	{ 0x1fe0, 0x1fec },
	{ 0x1ff2, 0x1ff4 },
	{ 0x1ff6, 0x1ffc },
	{ 0x200c, 0x200d },
	{ 0x203f, 0x2040 },
	{ 0x2054, 0x2054 },
	{ 0x2071, 0x2071 },
	{ 0x207f, 0x207f },
	{ 0x2090, 0x209c },
	{ 0x20d0, 0x20dc },
	{ 0x20e1, 0x20e1 },
	{ 0x20e5, 0x20f0 },
	{ 0x2102, 0x2102 },
	{ 0x2107, 0x2107 },
	{ 0x210a, 0x2113 },
	{ 0x2115, 0x2115 },
	{ 0x2118, 0x211d },
	{ 0x2124, 0x2124 },
	{ 0x2126, 0x2126 },
	{ 0x2128, 0x2128 },
	{ 0x212a, 0x2139 },
	{ 0x213c, 0x213f },
	{ 0x2145, 0x2149 },
	{ 0x214e, 0x214e },
	{ 0x2160, 0x2188 },
	{ 0x2c00, 0x2ce4 },
	{ 0x2ceb, 0x2cf3 },
	{ 0x2d00, 0x2d25 },
	{ 0x2d27, 0x2d27 },
	{ 0x2d2d, 0x2d2d },
	{ 0x2d30, 0x2d67 },
	{ 0x2d6f, 0x2d6f },
	{ 0x2d7f, 0x2d96 },
	{ 0x2da0, 0x2da6 },
	{ 0x2da8, 0x2dae },
	{ 0x2db0, 0x2db6 },
	{ 0x2db8, 0x2dbe },
	{ 0x2dc0, 0x2dc6 },
	{ 0x2dc8, 0x2dce },
	{ 0x2dd0, 0x2dd6 },
	{ 0x2dd8, 0x2dde },
	{ 0x2de0, 0x2dff },
	{ 0x3005, 0x3007 },
	{ 0x3021, 0x302f },
	{ 0x3031, 0x3035 },
	{ 0x3038, 0x303c },
	{ 0x3041, 0x3096 },
	{ 0x3099, 0x309a },
	{ 0x309d, 0x309f },
	{ 0x30a1, 0x30ff },
	{ 0x3105, 0x312f },
	{ 0x3131, 0x318e },
	{ 0x31a0, 0x31bf },
	{ 0x31f0, 0x31ff },
	{ 0x3400, 0x4dbf },
	{ 0x4e00, 0xa48c },
	{ 0xa4d0, 0xa4fd },
	{ 0xa500, 0xa60c },
	{ 0xa610, 0xa62b },
	{ 0xa640, 0xa66f },
	{ 0xa674, 0xa67d },
	{ 0xa67f, 0xa6f1 },
	{ 0xa717, 0xa71f },
	{ 0xa722, 0xa788 },
	{ 0xa78b, 0xa7dc },
	{ 0xa7f1, 0xa827 },
	{ 0xa82c, 0xa82c },
	{ 0xa840, 0xa873 },
	{ 0xa880, 0xa8c5 },
	{ 0xa8d0, 0xa8d9 },
	{ 0xa8e0, 0xa8f7 },
	{ 0xa8fb, 0xa8fb },
	{ 0xa8fd, 0xa92d },
	{ 0xa930, 0xa953 },
	{ 0xa960, 0xa97c },
	{ 0xa980, 0xa9c0 },
	{ 0xa9cf, 0xa9d9 },
	{ 0xa9e0, 0xa9fe },
	{ 0xaa00, 0xaa36 },
	{ 0xaa40, 0xaa4d },
	{ 0xaa50, 0xaa59 },
	{ 0xaa60, 0xaa76 },
	{ 0xaa7a, 0xaac2 },
	{ 0xaadb, 0xaadd },
	{ 0xaae0, 0xaaef },
	{ 0xaaf2, 0xaaf6 },
	{ 0xab01, 0xab06 },
	{ 0xab09, 0xab0e },
	{ 0xab11, 0xab16 },
	{ 0xab20, 0xab26 },
	{ 0xab28, 0xab2e },
	{ 0xab30, 0xab5a },
	{ 0xab5c, 0xab69 },
	{ 0xab70, 0xabea },
	{ 0xabec, 0xabed },
	{ 0xabf0, 0xabf9 },
	{ 0xac00, 0xd7a3 },
	{ 0xd7b0, 0xd7c6 },
	{ 0xd7cb, 0xd7fb },
	{ 0xf900, 0xfa6d },
	{ 0xfa70, 0xfad9 },
	{ 0xfb00, 0xfb06 },
	{ 0xfb13, 0xfb17 },
	{ 0xfb1d, 0xfb28 },
	{ 0xfb2a, 0xfb36 },
	{ 0xfb38, 0xfb3c },
	{ 0xfb3e, 0xfb3e },
	{ 0xfb40, 0xfb41 },
	{ 0xfb43, 0xfb44 },
	{ 0xfb46, 0xfbb1 },
	{ 0xfbd3, 0xfc5d },
	{ 0xfc64, 0xfd3d },
	{ 0xfd50, 0xfd8f },
	{ 0xfd92, 0xfdc7 },
	{ 0xfdf0, 0xfdf9 },
	{ 0xfe00, 0xfe0f },
	{ 0xfe20, 0xfe2f },
	{ 0xfe33, 0xfe34 },
	{ 0xfe4d, 0xfe4f },
	{ 0xfe71, 0xfe71 },
	{ 0xfe73, 0xfe73 },
	{ 0xfe77, 0xfe77 },
	{ 0xfe79, 0xfe79 },
	{ 0xfe7b, 0xfe7b },
	{ 0xfe7d, 0xfe7d },
	{ 0xfe7f, 0xfefc },
	{ 0xff10, 0xff19 },
	{ 0xff21, 0xff3a },
	{ 0xff3f, 0xff3f },
	{ 0xff41, 0xff5a },
	{ 0xff65, 0xffbe },
	{ 0xffc2, 0xffc7 },
	{ 0xffca, 0xffcf },
	{ 0xffd2, 0xffd7 },
	{ 0xffda, 0xffdc },
	{ 0x10000, 0x1000b },
	{ 0x1000d, 0x10026 },
	{ 0x10028, 0x1003a },
	{ 0x1003c, 0x1003d },
	{ 0x1003f, 0x1004d },
	{ 0x10050, 0x1005d },
	{ 0x10080, 0x100fa },
	{ 0x10140, 0x10174 },
	{ 0x101fd, 0x101fd },
	{ 0x10280, 0x1029c },
	{ 0x102a0, 0x102d0 },
	{ 0x102e0, 0x102e0 },
	{ 0x10300, 0x1031f },
	{ 0x1032d, 0x1034a },
	{ 0x10350, 0x1037a },
	{ 0x10380, 0x1039d },
	{ 0x103a0, 0x103c3 },
	{ 0x103c8, 0x103cf },
	{ 0x103d1, 0x103d5 },
	{ 0x10400, 0x1049d },
	{ 0x104a0, 0x104a9 },
	{ 0x104b0, 0x104d3 },
	{ 0x104d8, 0x104fb },
	{ 0x10500, 0x10527 },
	{ 0x10530, 0x10563 },
	{ 0x10570, 0x1057a },
	{ 0x1057c, 0x1058a },
	{ 0x1058c, 0x10592 },
	{ 0x10594, 0x10595 },
	{ 0x10597, 0x105a1 },
	{ 0x105a3, 0x105b1 },
	{ 0x105b3, 0x105b9 },
	{ 0x105bb, 0x105bc },
	{ 0x105c0, 0x105f3 },
	{ 0x10600, 0x10736 },
	{ 0x10740, 0x10755 },
	{ 0x10760, 0x10767 },
	{ 0x10780, 0x10785 },
	{ 0x10787, 0x107b0 },
	{ 0x107b2, 0x107ba },
	{ 0x10800, 0x10805 },
	{ 0x10808, 0x10808 },
	{ 0x1080a, 0x10835 },
	{ 0x10837, 0x10838 },
	{ 0x1083c, 0x1083c },
	{ 0x1083f, 0x10855 },
	{ 0x10860, 0x10876 },
	{ 0x10880, 0x1089e },
	{ 0x108e0, 0x108f2 },
	{ 0x108f4, 0x108f5 },
	{ 0x10900, 0x10915 },
	{ 0x10920, 0x10939 },
	{ 0x10940, 0x10959 },
	{ 0x10980, 0x109b7 },
	{ 0x109be, 0x109bf },
	{ 0x10a00, 0x10a03 },
	{ 0x10a05, 0x10a06 },
	{ 0x10a0c, 0x10a13 },
	{ 0x10a15, 0x10a17 },
	{ 0x10a19, 0x10a35 },
	{ 0x10a38, 0x10a3a },
	{ 0x10a3f, 0x10a3f },
	{ 0x10a60, 0x10a7c },
	{ 0x10a80, 0x10a9c },
	{ 0x10ac0, 0x10ac7 },
	{ 0x10ac9, 0x10ae6 },
	{ 0x10b00, 0x10b35 },
	{ 0x10b40, 0x10b55 },
	{ 0x10b60, 0x10b72 },
	{ 0x10b80, 0x10b91 },
	{ 0x10c00, 0x10c48 },
	{ 0x10c80, 0x10cb2 },
	{ 0x10cc0, 0x10cf2 },
	{ 0x10d00, 0x10d27 },
	{ 0x10d30, 0x10d39 },
	{ 0x10d40, 0x10d65 },
	{ 0x10d69, 0x10d6d },
	{ 0x10d6f, 0x10d85 },
	{ 0x10e80, 0x10ea9 },
	{ 0x10eab, 0x10eac },
	{ 0x10eb0, 0x10eb1 },
	{ 0x10ec2, 0x10ec7 },
	{ 0x10efa, 0x10f1c },
	{ 0x10f27, 0x10f27 },
	{ 0x10f30, 0x10f50 },
	{ 0x10f70, 0x10f85 },
	{ 0x10fb0, 0x10fc4 },
	{ 0x10fe0, 0x10ff6 },
	{ 0x11000, 0x11046 },
	{ 0x11066, 0x11075 },
	{ 0x1107f, 0x110ba },
	{ 0x110c2, 0x110c2 },
	{ 0x110d0, 0x110e8 },
	{ 0x110f0, 0x110f9 },
	{ 0x11100, 0x11134 },
	{ 0x11136, 0x1113f },
	{ 0x11144, 0x11147 },
	{ 0x11150, 0x11173 },
	{ 0x11176, 0x11176 },
	{ 0x11180, 0x111c4 },
	{ 0x111c9, 0x111cc },
	{ 0x111ce, 0x111da },
	{ 0x111dc, 0x111dc },
	{ 0x11200, 0x11211 },
	{ 0x11213, 0x11237 },
	{ 0x1123e, 0x11241 },
	{ 0x11280, 0x11286 },
	{ 0x11288, 0x11288 },
	{ 0x1128a, 0x1128d },
	{ 0x1128f, 0x1129d },
	{ 0x1129f, 0x112a8 },
	{ 0x112b0, 0x112ea },
	{ 0x112f0, 0x112f9 },
	{ 0x11300, 0x11303 },
	{ 0x11305, 0x1130c },
	{ 0x1130f, 0x11310 },
	{ 0x11313, 0x11328 },
	{ 0x1132a, 0x11330 },
	{ 0x11332, 0x11333 },
	{ 0x11335, 0x11339 },
	{ 0x1133b, 0x11344 },
	{ 0x11347, 0x11348 },
	{ 0x1134b, 0x1134d },
	{ 0x11350, 0x11350 },
	{ 0x11357, 0x11357 },
	{ 0x1135d, 0x11363 },
	{ 0x11366, 0x1136c },
	{ 0x11370, 0x11374 },
	{ 0x11380, 0x11389 },
	{ 0x1138b, 0x1138b },
	{ 0x1138e, 0x1138e },
	{ 0x11390, 0x113b5 },
	{ 0x113b7, 0x113c0 },
	{ 0x113c2, 0x113c2 },
	{ 0x113c5, 0x113c5 },
	{ 0x113c7, 0x113ca },
	{ 0x113cc, 0x113d3 },
	{ 0x113e1, 0x113e2 },
	{ 0x11400, 0x1144a },
	{ 0x11450, 0x11459 },
	{ 0x1145e, 0x11461 },
	{ 0x11480, 0x114c5 },
	{ 0x114c7, 0x114c7 },
	{ 0x114d0, 0x114d9 },
	{ 0x11580, 0x115b5 },
	{ 0x115b8, 0x115c0 },
	{ 0x115d8, 0x115dd },
	{ 0x11600, 0x11640 },
	{ 0x11644, 0x11644 },
	{ 0x11650, 0x11659 },
	{ 0x11680, 0x116b8 },
	{ 0x116c0, 0x116c9 },
	{ 0x116d0, 0x116e3 },
	{ 0x11700, 0x1171a },
	{ 0x1171d, 0x1172b },
	{ 0x11730, 0x11739 },
	{ 0x11740, 0x11746 },
	{ 0x11800, 0x1183a },
	{ 0x118a0, 0x118e9 },
	{ 0x118ff, 0x11906 },
	{ 0x11909, 0x11909 },
	{ 0x1190c, 0x11913 },
	{ 0x11915, 0x11916 },
	{ 0x11918, 0x11935 },
	{ 0x11937, 0x11938 },
	{ 0x1193b, 0x11943 },
	{ 0x11950, 0x11959 },
	{ 0x119a0, 0x119a7 },
	{ 0x119aa, 0x119d7 },
	{ 0x119da, 0x119e1 },
	{ 0x119e3, 0x119e4 },
	{ 0x11a00, 0x11a3e },
	{ 0x11a47, 0x11a47 },
	{ 0x11a50, 0x11a99 },
	{ 0x11a9d, 0x11a9d },
	{ 0x11ab0, 0x11af8 },
	{ 0x11b60, 0x11b67 },
	{ 0x11bc0, 0x11be0 },
	{ 0x11bf0, 0x11bf9 },
	{ 0x11c00, 0x11c08 },
	{ 0x11c0a, 0x11c36 },
	{ 0x11c38, 0x11c40 },
	{ 0x11c50, 0x11c59 },
	{ 0x11c72, 0x11c8f },
	{ 0x11c92, 0x11ca7 },
	{ 0x11ca9, 0x11cb6 },
	{ 0x11d00, 0x11d06 },
	{ 0x11d08, 0x11d09 },
	{ 0x11d0b, 0x11d36 },
	{ 0x11d3a, 0x11d3a },
	{ 0x11d3c, 0x11d3d },
	{ 0x11d3f, 0x11d47 },
	{ 0x11d50, 0x11d59 },
	{ 0x11d60, 0x11d65 },
	{ 0x11d67, 0x11d68 },
	{ 0x11d6a, 0x11d8e },
	{ 0x11d90, 0x11d91 },
	{ 0x11d93, 0x11d98 },
	{ 0x11da0, 0x11da9 },
	{ 0x11db0, 0x11ddb },
	{ 0x11de0, 0x11de9 },
	{ 0x11ee0, 0x11ef6 },
	{ 0x11f00, 0x11f10 },
	{ 0x11f12, 0x11f3a },
	{ 0x11f3e, 0x11f42 },
	{ 0x11f50, 0x11f5a },
	{ 0x11fb0, 0x11fb0 },
	{ 0x12000, 0x12399 },
	{ 0x12400, 0x1246e },
	{ 0x12480, 0x12543 },
	{ 0x12f90, 0x12ff0 },
	{ 0x13000, 0x1342f },
	{ 0x13440, 0x13455 },
	{ 0x13460, 0x143fa },
	{ 0x14400, 0x14646 },
	{ 0x16100, 0x16139 },
	{ 0x16800, 0x16a38 },
	{ 0x16a40, 0x16a5e },
	{ 0x16a60, 0x16a69 },
	{ 0x16a70, 0x16abe },
	{ 0x16ac0, 0x16ac9 },
	{ 0x16ad0, 0x16aed },
	{ 0x16af0, 0x16af4 },
	{ 0x16b00, 0x16b36 },
	{ 0x16b40, 0x16b43 },
	{ 0x16b50, 0x16b59 },
	{ 0x16b63, 0x16b77 },
	{ 0x16b7d, 0x16b8f },
	{ 0x16d40, 0x16d6c },
	{ 0x16d70, 0x16d79 },
	{ 0x16e40, 0x16e7f },
	{ 0x16ea0, 0x16eb8 },
	{ 0x16ebb, 0x16ed3 },
	{ 0x16f00, 0x16f4a },
	{ 0x16f4f, 0x16f87 },
	{ 0x16f8f, 0x16f9f },
	{ 0x16fe0, 0x16fe1 },
	{ 0x16fe3, 0x16fe4 },
	{ 0x16ff0, 0x16ff6 },
	{ 0x17000, 0x18cd5 },
	{ 0x18cff, 0x18d1e },
	{ 0x18d80, 0x18df2 },
	{ 0x1aff0, 0x1aff3 },
	{ 0x1aff5, 0x1affb },
	{ 0x1affd, 0x1affe },
	{ 0x1b000, 0x1b122 },
	{ 0x1b132, 0x1b132 },
	{ 0x1b150, 0x1b152 },
	{ 0x1b155, 0x1b155 },
	{ 0x1b164, 0x1b167 },
	{ 0x1b170, 0x1b2fb },
	{ 0x1bc00, 0x1bc6a },
	{ 0x1bc70, 0x1bc7c },
	{ 0x1bc80, 0x1bc88 },
	{ 0x1bc90, 0x1bc99 },
	{ 0x1bc9d, 0x1bc9e },
	{ 0x1ccf0, 0x1ccf9 },
	{ 0x1cf00, 0x1cf2d },
	{ 0x1cf30, 0x1cf46 },
	{ 0x1d165, 0x1d169 },
	{ 0x1d16d, 0x1d172 },
	{ 0x1d17b, 0x1d182 },
	{ 0x1d185, 0x1d18b },
	{ 0x1d1aa, 0x1d1ad },
	{ 0x1d242, 0x1d244 },
	{ 0x1d400, 0x1d454 },
	{ 0x1d456, 0x1d49c },
	{ 0x1d49e, 0x1d49f },
	{ 0x1d4a2, 0x1d4a2 },
	{ 0x1d4a5, 0x1d4a6 },
	{ 0x1d4a9, 0x1d4ac },
	{ 0x1d4ae, 0x1d4b9 },
	{ 0x1d4bb, 0x1d4bb },
	{ 0x1d4bd, 0x1d4c3 },
	{ 0x1d4c5, 0x1d505 },
	{ 0x1d507, 0x1d50a },
	{ 0x1d50d, 0x1d514 },
	{ 0x1d516, 0x1d51c },
	{ 0x1d51e, 0x1d539 },
	{ 0x1d53b, 0x1d53e },
	{ 0x1d540, 0x1d544 },
	{ 0x1d546, 0x1d546 },
	{ 0x1d54a, 0x1d550 },
	{ 0x1d552, 0x1d6a5 },
	{ 0x1d6a8, 0x1d6c0 },
	{ 0x1d6c2, 0x1d6da },
	{ 0x1d6dc, 0x1d6fa },
	{ 0x1d6fc, 0x1d714 },
	{ 0x1d716, 0x1d734 },
	{ 0x1d736, 0x1d74e },
	{ 0x1d750, 0x1d76e },
	{ 0x1d770, 0x1d788 },
	{ 0x1d78a, 0x1d7a8 },
	{ 0x1d7aa, 0x1d7c2 },
	{ 0x1d7c4, 0x1d7cb },
	{ 0x1d7ce, 0x1d7ff },
	{ 0x1da00, 0x1da36 },
	{ 0x1da3b, 0x1da6c },
	{ 0x1da75, 0x1da75 },
	{ 0x1da84, 0x1da84 },
	{ 0x1da9b, 0x1da9f },
	{ 0x1daa1, 0x1daaf },
	{ 0x1df00, 0x1df1e },
	{ 0x1df25, 0x1df2a },
	{ 0x1e000, 0x1e006 },
	{ 0x1e008, 0x1e018 },
	{ 0x1e01b, 0x1e021 },
	{ 0x1e023, 0x1e024 },
	{ 0x1e026, 0x1e02a },
	{ 0x1e030, 0x1e06d },
	{ 0x1e08f, 0x1e08f },
	{ 0x1e100, 0x1e12c },
	{ 0x1e130, 0x1e13d },
	{ 0x1e140, 0x1e149 },
	{ 0x1e14e, 0x1e14e },
	{ 0x1e290, 0x1e2ae },
	{ 0x1e2c0, 0x1e2f9 },
	{ 0x1e4d0, 0x1e4f9 },
	{ 0x1e5d0, 0x1e5fa },
	{ 0x1e6c0, 0x1e6de },
	{ 0x1e6e0, 0x1e6f5 },
	{ 0x1e6fe, 0x1e6ff },
	{ 0x1e7e0, 0x1e7e6 },
	{ 0x1e7e8, 0x1e7eb },
	{ 0x1e7ed, 0x1e7ee },
	{ 0x1e7f0, 0x1e7fe },
	{ 0x1e800, 0x1e8c4 },
	{ 0x1e8d0, 0x1e8d6 },
	{ 0x1e900, 0x1e94b },
	{ 0x1e950, 0x1e959 },
	{ 0x1ee00, 0x1ee03 },
	{ 0x1ee05, 0x1ee1f },
	{ 0x1ee21, 0x1ee22 },
	{ 0x1ee24, 0x1ee24 },
	{ 0x1ee27, 0x1ee27 },
	{ 0x1ee29, 0x1ee32 },
	{ 0x1ee34, 0x1ee37 },
	{ 0x1ee39, 0x1ee39 },
	{ 0x1ee3b, 0x1ee3b },
	{ 0x1ee42, 0x1ee42 },
	{ 0x1ee47, 0x1ee47 },
	{ 0x1ee49, 0x1ee49 },
	{ 0x1ee4b, 0x1ee4b },
	{ 0x1ee4d, 0x1ee4f },
	{ 0x1ee51, 0x1ee52 },
	{ 0x1ee54, 0x1ee54 },
	{ 0x1ee57, 0x1ee57 },
	{ 0x1ee59, 0x1ee59 },
	{ 0x1ee5b, 0x1ee5b },
	{ 0x1ee5d, 0x1ee5d },
	{ 0x1ee5f, 0x1ee5f },
	{ 0x1ee61, 0x1ee62 },
	{ 0x1ee64, 0x1ee64 },
	{ 0x1ee67, 0x1ee6a },
	{ 0x1ee6c, 0x1ee72 },
	{ 0x1ee74, 0x1ee77 },
	{ 0x1ee79, 0x1ee7c },
	{ 0x1ee7e, 0x1ee7e },
	{ 0x1ee80, 0x1ee89 },
	{ 0x1ee8b, 0x1ee9b },
	{ 0x1eea1, 0x1eea3 },
	{ 0x1eea5, 0x1eea9 },
	{ 0x1eeab, 0x1eebb },
	{ 0x1fbf0, 0x1fbf9 },
	{ 0x20000, 0x2a6df },
	{ 0x2a700, 0x2b81d },
	{ 0x2b820, 0x2cead },
	{ 0x2ceb0, 0x2ebe0 },
	{ 0x2ebf0, 0x2ee5d },
	{ 0x2f800, 0x2fa1d },
	{ 0x30000, 0x3134a },
	{ 0x31350, 0x33479 },
	{ 0xe0100, 0xe01ef },
};

const int uppercase_letter_size = 660;
const CharRange uppercase_letter[uppercase_letter_size] = {
	{ 0x41, 0x5a },
	{ 0xc0, 0xd6 },
	{ 0xd8, 0xde },
	{ 0x100, 0x100 },
	{ 0x102, 0x102 },
	{ 0x104, 0x104 },
	{ 0x106, 0x106 },
	{ 0x108, 0x108 },
	{ 0x10a, 0x10a },
	{ 0x10c, 0x10c },
	{ 0x10e, 0x10e },
	{ 0x110, 0x110 },
	{ 0x112, 0x112 },
	{ 0x114, 0x114 },
	{ 0x116, 0x116 },
	{ 0x118, 0x118 },
	{ 0x11a, 0x11a },
	{ 0x11c, 0x11c },
	{ 0x11e, 0x11e },
	{ 0x120, 0x120 },
	{ 0x122, 0x122 },
	{ 0x124, 0x124 },
	{ 0x126, 0x126 },
	{ 0x128, 0x128 },
	{ 0x12a, 0x12a },
	{ 0x12c, 0x12c },
	{ 0x12e, 0x12e },
	{ 0x130, 0x130 },
	{ 0x132, 0x132 },
	{ 0x134, 0x134 },
	{ 0x136, 0x136 },
	{ 0x139, 0x139 },
	{ 0x13b, 0x13b },
	{ 0x13d, 0x13d },
	{ 0x13f, 0x13f },
	{ 0x141, 0x141 },
	{ 0x143, 0x143 },
	{ 0x145, 0x145 },
	{ 0x147, 0x147 },
	{ 0x14a, 0x14a },
	{ 0x14c, 0x14c },
	{ 0x14e, 0x14e },
	{ 0x150, 0x150 },
	{ 0x152, 0x152 },
	{ 0x154, 0x154 },
	{ 0x156, 0x156 },
	{ 0x158, 0x158 },
	{ 0x15a, 0x15a },
	{ 0x15c, 0x15c },
	{ 0x15e, 0x15e },
	{ 0x160, 0x160 },
	{ 0x162, 0x162 },
	{ 0x164, 0x164 },
	{ 0x166, 0x166 },
	{ 0x168, 0x168 },
	{ 0x16a, 0x16a },
	{ 0x16c, 0x16c },
	{ 0x16e, 0x16e },
	{ 0x170, 0x170 },
	{ 0x172, 0x172 },
	{ 0x174, 0x174 },
	{ 0x176, 0x176 },
	{ 0x178, 0x179 },
	{ 0x17b, 0x17b },
	{ 0x17d, 0x17d },
	{ 0x181, 0x182 },
	{ 0x184, 0x184 },
	{ 0x186, 0x187 },
	{ 0x189, 0x18b },
	{ 0x18e, 0x191 },
	{ 0x193, 0x194 },
	{ 0x196, 0x198 },
	{ 0x19c, 0x19d },
	{ 0x19f, 0x1a0 },
	{ 0x1a2, 0x1a2 },
	{ 0x1a4, 0x1a4 },
	{ 0x1a6, 0x1a7 },
	{ 0x1a9, 0x1a9 },
	{ 0x1ac, 0x1ac },
	{ 0x1ae, 0x1af },
	{ 0x1b1, 0x1b3 },
	{ 0x1b5, 0x1b5 },
	{ 0x1b7, 0x1b8 },
	{ 0x1bc, 0x1bc },
	{ 0x1c4, 0x1c4 },
	{ 0x1c7, 0x1c7 },
	{ 0x1ca, 0x1ca },
	{ 0x1cd, 0x1cd },
	{ 0x1cf, 0x1cf },
	{ 0x1d1, 0x1d1 },
	{ 0x1d3, 0x1d3 },
	{ 0x1d5, 0x1d5 },
	{ 0x1d7, 0x1d7 },
	{ 0x1d9, 0x1d9 },
	{ 0x1db, 0x1db },
	{ 0x1de, 0x1de },
	{ 0x1e0, 0x1e0 },
	{ 0x1e2, 0x1e2 },
	{ 0x1e4, 0x1e4 },
	{ 0x1e6, 0x1e6 },
	{ 0x1e8, 0x1e8 },
	{ 0x1ea, 0x1ea },
	{ 0x1ec, 0x1ec },
	{ 0x1ee, 0x1ee },
	{ 0x1f1, 0x1f1 },
	{ 0x1f4, 0x1f4 },
	{ 0x1f6, 0x1f8 },
	{ 0x1fa, 0x1fa },
	{ 0x1fc, 0x1fc },
	{ 0x1fe, 0x1fe },
	{ 0x200, 0x200 },
	{ 0x202, 0x202 },
	{ 0x204, 0x204 },
	{ 0x206, 0x206 },
	{ 0x208, 0x208 },
	{ 0x20a, 0x20a },
	{ 0x20c, 0x20c },
	{ 0x20e, 0x20e },
	{ 0x210, 0x210 },
	{ 0x212, 0x212 },
	{ 0x214, 0x214 },
	{ 0x216, 0x216 },
	{ 0x218, 0x218 },
	{ 0x21a, 0x21a },
	{ 0x21c, 0x21c },
	{ 0x21e, 0x21e },
	{ 0x220, 0x220 },
	{ 0x222, 0x222 },
	{ 0x224, 0x224 },
	{ 0x226, 0x226 },
	{ 0x228, 0x228 },
	{ 0x22a, 0x22a },
	{ 0x22c, 0x22c },
	{ 0x22e, 0x22e },
	{ 0x230, 0x230 },
	{ 0x232, 0x232 },
	{ 0x23a, 0x23b },
	{ 0x23d, 0x23e },
	{ 0x241, 0x241 },
	{ 0x243, 0x246 },
	{ 0x248, 0x248 },
	{ 0x24a, 0x24a },
	{ 0x24c, 0x24c },
	{ 0x24e, 0x24e },
	{ 0x370, 0x370 },
	{ 0x372, 0x372 },
	{ 0x376, 0x376 },
	{ 0x37f, 0x37f },
	{ 0x386, 0x386 },
	{ 0x388, 0x38a },
	{ 0x38c, 0x38c },
	{ 0x38e, 0x38f },
	{ 0x391, 0x3a1 },
	{ 0x3a3, 0x3ab },
	{ 0x3cf, 0x3cf },
	{ 0x3d2, 0x3d4 },
	{ 0x3d8, 0x3d8 },
	{ 0x3da, 0x3da },
	{ 0x3dc, 0x3dc },
	{ 0x3de, 0x3de },
	{ 0x3e0, 0x3e0 },
	{ 0x3e2, 0x3e2 },
	{ 0x3e4, 0x3e4 },
	{ 0x3e6, 0x3e6 },
	{ 0x3e8, 0x3e8 },
	{ 0x3ea, 0x3ea },
	{ 0x3ec, 0x3ec },
	{ 0x3ee, 0x3ee },
	{ 0x3f4, 0x3f4 },
	{ 0x3f7, 0x3f7 },
	{ 0x3f9, 0x3fa },
	{ 0x3fd, 0x42f },
	{ 0x460, 0x460 },
	{ 0x462, 0x462 },
	{ 0x464, 0x464 },
	{ 0x466, 0x466 },
	{ 0x468, 0x468 },
	{ 0x46a, 0x46a },
	{ 0x46c, 0x46c },
	{ 0x46e, 0x46e },
	{ 0x470, 0x470 },
	{ 0x472, 0x472 },
	{ 0x474, 0x474 },
	{ 0x476, 0x476 },
	{ 0x478, 0x478 },
	{ 0x47a, 0x47a },
	{ 0x47c, 0x47c },
	{ 0x47e, 0x47e },
	{ 0x480, 0x480 },
	{ 0x48a, 0x48a },
	{ 0x48c, 0x48c },
	{ 0x48e, 0x48e },
	{ 0x490, 0x490 },
	{ 0x492, 0x492 },
	{ 0x494, 0x494 },
	{ 0x496, 0x496 },
	{ 0x498, 0x498 },
	{ 0x49a, 0x49a },
	{ 0x49c, 0x49c },
	{ 0x49e, 0x49e },
	{ 0x4a0, 0x4a0 },
	{ 0x4a2, 0x4a2 },
	{ 0x4a4, 0x4a4 },
	{ 0x4a6, 0x4a6 },
	{ 0x4a8, 0x4a8 },
	{ 0x4aa, 0x4aa },
	{ 0x4ac, 0x4ac },
	{ 0x4ae, 0x4ae },
	{ 0x4b0, 0x4b0 },
	{ 0x4b2, 0x4b2 },
	{ 0x4b4, 0x4b4 },
	{ 0x4b6, 0x4b6 },
	{ 0x4b8, 0x4b8 },
	{ 0x4ba, 0x4ba },
	{ 0x4bc, 0x4bc },
	{ 0x4be, 0x4be },
	{ 0x4c0, 0x4c1 },
	{ 0x4c3, 0x4c3 },
	{ 0x4c5, 0x4c5 },
	{ 0x4c7, 0x4c7 },
	{ 0x4c9, 0x4c9 },
	{ 0x4cb, 0x4cb },
	{ 0x4cd, 0x4cd },
	{ 0x4d0, 0x4d0 },
	{ 0x4d2, 0x4d2 },
	{ 0x4d4, 0x4d4 },
	{ 0x4d6, 0x4d6 },
	{ 0x4d8, 0x4d8 },
	{ 0x4da, 0x4da },
	{ 0x4dc, 0x4dc },
	{ 0x4de, 0x4de },
	{ 0x4e0, 0x4e0 },
	{ 0x4e2, 0x4e2 },
	{ 0x4e4, 0x4e4 },
	{ 0x4e6, 0x4e6 },
	{ 0x4e8, 0x4e8 },
	{ 0x4ea, 0x4ea },
	{ 0x4ec, 0x4ec },
	{ 0x4ee, 0x4ee },
	{ 0x4f0, 0x4f0 },
	{ 0x4f2, 0x4f2 },
	{ 0x4f4, 0x4f4 },
	{ 0x4f6, 0x4f6 },
	{ 0x4f8, 0x4f8 },
	{ 0x4fa, 0x4fa },
	{ 0x4fc, 0x4fc },
	{ 0x4fe, 0x4fe },
	{ 0x500, 0x500 },
	{ 0x502, 0x502 },
	{ 0x504, 0x504 },
	{ 0x506, 0x506 },
	{ 0x508, 0x508 },
	{ 0x50a, 0x50a },
	{ 0x50c, 0x50c },
	{ 0x50e, 0x50e },
	{ 0x510, 0x510 },
	{ 0x512, 0x512 },
	{ 0x514, 0x514 },
	{ 0x516, 0x516 },
	{ 0x518, 0x518 },
	{ 0x51a, 0x51a },
	{ 0x51c, 0x51c },
	{ 0x51e, 0x51e },
	{ 0x520, 0x520 },
	{ 0x522, 0x522 },
	{ 0x524, 0x524 },
	{ 0x526, 0x526 },
	{ 0x528, 0x528 },
	{ 0x52a, 0x52a },
	{ 0x52c, 0x52c },
	{ 0x52e, 0x52e },
	{ 0x531, 0x556 },
	{ 0x10a0, 0x10c5 },
	{ 0x10c7, 0x10c7 },
	{ 0x10cd, 0x10cd },
	{ 0x13a0, 0x13f5 },
	{ 0x1c89, 0x1c89 },
	{ 0x1c90, 0x1cba },
	{ 0x1cbd, 0x1cbf },
	{ 0x1e00, 0x1e00 },
	{ 0x1e02, 0x1e02 },
	{ 0x1e04, 0x1e04 },
	{ 0x1e06, 0x1e06 },
	{ 0x1e08, 0x1e08 },
	{ 0x1e0a, 0x1e0a },
	{ 0x1e0c, 0x1e0c },
	{ 0x1e0e, 0x1e0e },
	{ 0x1e10, 0x1e10 },
	{ 0x1e12, 0x1e12 },
	{ 0x1e14, 0x1e14 },
	{ 0x1e16, 0x1e16 },
	{ 0x1e18, 0x1e18 },
	{ 0x1e1a, 0x1e1a },
	{ 0x1e1c, 0x1e1c },
	{ 0x1e1e, 0x1e1e },
	{ 0x1e20, 0x1e20 },
	{ 0x1e22, 0x1e22 },
	{ 0x1e24, 0x1e24 },
	{ 0x1e26, 0x1e26 },
	{ 0x1e28, 0x1e28 },
	{ 0x1e2a, 0x1e2a },
	{ 0x1e2c, 0x1e2c },
	{ 0x1e2e, 0x1e2e },
	{ 0x1e30, 0x1e30 },
	{ 0x1e32, 0x1e32 },
	{ 0x1e34, 0x1e34 },
	{ 0x1e36, 0x1e36 },
	{ 0x1e38, 0x1e38 },
	{ 0x1e3a, 0x1e3a },
	{ 0x1e3c, 0x1e3c },
	{ 0x1e3e, 0x1e3e },
	{ 0x1e40, 0x1e40 },
	{ 0x1e42, 0x1e42 },
	{ 0x1e44, 0x1e44 },
	{ 0x1e46, 0x1e46 },
	{ 0x1e48, 0x1e48 },
	{ 0x1e4a, 0x1e4a },
	{ 0x1e4c, 0x1e4c },
	{ 0x1e4e, 0x1e4e },
	{ 0x1e50, 0x1e50 },
	{ 0x1e52, 0x1e52 },
	{ 0x1e54, 0x1e54 },
	{ 0x1e56, 0x1e56 },
	{ 0x1e58, 0x1e58 },
	{ 0x1e5a, 0x1e5a },
	{ 0x1e5c, 0x1e5c },
	{ 0x1e5e, 0x1e5e },
	{ 0x1e60, 0x1e60 },
	{ 0x1e62, 0x1e62 },
	{ 0x1e64, 0x1e64 },
	{ 0x1e66, 0x1e66 },
	{ 0x1e68, 0x1e68 },
	{ 0x1e6a, 0x1e6a },
	{ 0x1e6c, 0x1e6c },
	{ 0x1e6e, 0x1e6e },
	{ 0x1e70, 0x1e70 },
	{ 0x1e72, 0x1e72 },
	{ 0x1e74, 0x1e74 },
	{ 0x1e76, 0x1e76 },
	{ 0x1e78, 0x1e78 },
	{ 0x1e7a, 0x1e7a },
	{ 0x1e7c, 0x1e7c },
	{ 0x1e7e, 0x1e7e },
	{ 0x1e80, 0x1e80 },
	{ 0x1e82, 0x1e82 },
	{ 0x1e84, 0x1e84 },
	{ 0x1e86, 0x1e86 },
	{ 0x1e88, 0x1e88 },
	{ 0x1e8a, 0x1e8a },
	{ 0x1e8c, 0x1e8c },
	{ 0x1e8e, 0x1e8e },
	{ 0x1e90, 0x1e90 },
	{ 0x1e92, 0x1e92 },
	{ 0x1e94, 0x1e94 },
	{ 0x1e9e, 0x1e9e },
	{ 0x1ea0, 0x1ea0 },
	{ 0x1ea2, 0x1ea2 },
	{ 0x1ea4, 0x1ea4 },
	{ 0x1ea6, 0x1ea6 },
	{ 0x1ea8, 0x1ea8 },
	{ 0x1eaa, 0x1eaa },
	{ 0x1eac, 0x1eac },
	{ 0x1eae, 0x1eae },
	{ 0x1eb0, 0x1eb0 },
	{ 0x1eb2, 0x1eb2 },
	{ 0x1eb4, 0x1eb4 },
	{ 0x1eb6, 0x1eb6 },
	{ 0x1eb8, 0x1eb8 },
	{ 0x1eba, 0x1eba },
	{ 0x1ebc, 0x1ebc },
	{ 0x1ebe, 0x1ebe },
	{ 0x1ec0, 0x1ec0 },
	{ 0x1ec2, 0x1ec2 },
	{ 0x1ec4, 0x1ec4 },
	{ 0x1ec6, 0x1ec6 },
	{ 0x1ec8, 0x1ec8 },
	{ 0x1eca, 0x1eca },
	{ 0x1ecc, 0x1ecc },
	{ 0x1ece, 0x1ece },
	{ 0x1ed0, 0x1ed0 },
	{ 0x1ed2, 0x1ed2 },
	{ 0x1ed4, 0x1ed4 },
	{ 0x1ed6, 0x1ed6 },
	{ 0x1ed8, 0x1ed8 },
	{ 0x1eda, 0x1eda },
	{ 0x1edc, 0x1edc },
	{ 0x1ede, 0x1ede },
	{ 0x1ee0, 0x1ee0 },
	{ 0x1ee2, 0x1ee2 },
	{ 0x1ee4, 0x1ee4 },
	{ 0x1ee6, 0x1ee6 },
	{ 0x1ee8, 0x1ee8 },
	{ 0x1eea, 0x1eea },
	{ 0x1eec, 0x1eec },
	{ 0x1eee, 0x1eee },
	{ 0x1ef0, 0x1ef0 },
	{ 0x1ef2, 0x1ef2 },
	{ 0x1ef4, 0x1ef4 },
	{ 0x1ef6, 0x1ef6 },
	{ 0x1ef8, 0x1ef8 },
	{ 0x1efa, 0x1efa },
	{ 0x1efc, 0x1efc },
	{ 0x1efe, 0x1efe },
	{ 0x1f08, 0x1f0f },
	{ 0x1f18, 0x1f1d },
	{ 0x1f28, 0x1f2f },
	{ 0x1f38, 0x1f3f },
	{ 0x1f48, 0x1f4d },
	{ 0x1f59, 0x1f59 },
	{ 0x1f5b, 0x1f5b },
	{ 0x1f5d, 0x1f5d },
	{ 0x1f5f, 0x1f5f },
	{ 0x1f68, 0x1f6f },
	{ 0x1fb8, 0x1fbb },
	{ 0x1fc8, 0x1fcb },
	{ 0x1fd8, 0x1fdb },
	{ 0x1fe8, 0x1fec },
	{ 0x1ff8, 0x1ffb },
	{ 0x2102, 0x2102 },
	{ 0x2107, 0x2107 },
	{ 0x210b, 0x210d },
	{ 0x2110, 0x2112 },
	{ 0x2115, 0x2115 },
	{ 0x2119, 0x211d },
	{ 0x2124, 0x2124 },
	{ 0x2126, 0x2126 },
	{ 0x2128, 0x2128 },
	{ 0x212a, 0x212d },
	{ 0x2130, 0x2133 },
	{ 0x213e, 0x213f },
	{ 0x2145, 0x2145 },
	{ 0x2160, 0x216f },
	{ 0x2183, 0x2183 },
	{ 0x24b6, 0x24cf },
	{ 0x2c00, 0x2c2f },
	{ 0x2c60, 0x2c60 },
	{ 0x2c62, 0x2c64 },
	{ 0x2c67, 0x2c67 },
	{ 0x2c69, 0x2c69 },
	{ 0x2c6b, 0x2c6b },
	{ 0x2c6d, 0x2c70 },
	{ 0x2c72, 0x2c72 },
	{ 0x2c75, 0x2c75 },
	{ 0x2c7e, 0x2c80 },
	{ 0x2c82, 0x2c82 },
	{ 0x2c84, 0x2c84 },
	{ 0x2c86, 0x2c86 },
	{ 0x2c88, 0x2c88 },
	{ 0x2c8a, 0x2c8a },
	{ 0x2c8c, 0x2c8c },
	{ 0x2c8e, 0x2c8e },
	{ 0x2c90, 0x2c90 },
	{ 0x2c92, 0x2c92 },
	{ 0x2c94, 0x2c94 },
	{ 0x2c96, 0x2c96 },
	{ 0x2c98, 0x2c98 },
	{ 0x2c9a, 0x2c9a },
	{ 0x2c9c, 0x2c9c },
	{ 0x2c9e, 0x2c9e },
	{ 0x2ca0, 0x2ca0 },
	{ 0x2ca2, 0x2ca2 },
	{ 0x2ca4, 0x2ca4 },
	{ 0x2ca6, 0x2ca6 },
	{ 0x2ca8, 0x2ca8 },
	{ 0x2caa, 0x2caa },
	{ 0x2cac, 0x2cac },
	{ 0x2cae, 0x2cae },
	{ 0x2cb0, 0x2cb0 },
	{ 0x2cb2, 0x2cb2 },
	{ 0x2cb4, 0x2cb4 },
	{ 0x2cb6, 0x2cb6 },
	{ 0x2cb8, 0x2cb8 },
	{ 0x2cba, 0x2cba },
	{ 0x2cbc, 0x2cbc },
	{ 0x2cbe, 0x2cbe },
	{ 0x2cc0, 0x2cc0 },
	{ 0x2cc2, 0x2cc2 },
	{ 0x2cc4, 0x2cc4 },
	{ 0x2cc6, 0x2cc6 },
	{ 0x2cc8, 0x2cc8 },
	{ 0x2cca, 0x2cca },
	{ 0x2ccc, 0x2ccc },
	{ 0x2cce, 0x2cce },
	{ 0x2cd0, 0x2cd0 },
	{ 0x2cd2, 0x2cd2 },
	{ 0x2cd4, 0x2cd4 },
	{ 0x2cd6, 0x2cd6 },
	{ 0x2cd8, 0x2cd8 },
	{ 0x2cda, 0x2cda },
	{ 0x2cdc, 0x2cdc },
	{ 0x2cde, 0x2cde },
	{ 0x2ce0, 0x2ce0 },
	{ 0x2ce2, 0x2ce2 },
	{ 0x2ceb, 0x2ceb },
	{ 0x2ced, 0x2ced },
	{ 0x2cf2, 0x2cf2 },
	{ 0xa640, 0xa640 },
	{ 0xa642, 0xa642 },
	{ 0xa644, 0xa644 },
	{ 0xa646, 0xa646 },
	{ 0xa648, 0xa648 },
	{ 0xa64a, 0xa64a },
	{ 0xa64c, 0xa64c },
	{ 0xa64e, 0xa64e },
	{ 0xa650, 0xa650 },
	{ 0xa652, 0xa652 },
	{ 0xa654, 0xa654 },
	{ 0xa656, 0xa656 },
	{ 0xa658, 0xa658 },
	{ 0xa65a, 0xa65a },
	{ 0xa65c, 0xa65c },
	{ 0xa65e, 0xa65e },
	{ 0xa660, 0xa660 },
	{ 0xa662, 0xa662 },
	{ 0xa664, 0xa664 },
	{ 0xa666, 0xa666 },
	{ 0xa668, 0xa668 },
	{ 0xa66a, 0xa66a },
	{ 0xa66c, 0xa66c },
	{ 0xa680, 0xa680 },
	{ 0xa682, 0xa682 },
	{ 0xa684, 0xa684 },
	{ 0xa686, 0xa686 },
	{ 0xa688, 0xa688 },
	{ 0xa68a, 0xa68a },
	{ 0xa68c, 0xa68c },
	{ 0xa68e, 0xa68e },
	{ 0xa690, 0xa690 },
	{ 0xa692, 0xa692 },
	{ 0xa694, 0xa694 },
	{ 0xa696, 0xa696 },
	{ 0xa698, 0xa698 },
	{ 0xa69a, 0xa69a },
	{ 0xa722, 0xa722 },
	{ 0xa724, 0xa724 },
	{ 0xa726, 0xa726 },
	{ 0xa728, 0xa728 },
	{ 0xa72a, 0xa72a },
	{ 0xa72c, 0xa72c },
	{ 0xa72e, 0xa72e },
	{ 0xa732, 0xa732 },
	{ 0xa734, 0xa734 },
	{ 0xa736, 0xa736 },
	{ 0xa738, 0xa738 },
	{ 0xa73a, 0xa73a },
	{ 0xa73c, 0xa73c },
	{ 0xa73e, 0xa73e },
	{ 0xa740, 0xa740 },
	{ 0xa742, 0xa742 },
	{ 0xa744, 0xa744 },
	{ 0xa746, 0xa746 },
	{ 0xa748, 0xa748 },
	{ 0xa74a, 0xa74a },
	{ 0xa74c, 0xa74c },
	{ 0xa74e, 0xa74e },
	{ 0xa750, 0xa750 },
	{ 0xa752, 0xa752 },
	{ 0xa754, 0xa754 },
	{ 0xa756, 0xa756 },
	{ 0xa758, 0xa758 },
	{ 0xa75a, 0xa75a },
	{ 0xa75c, 0xa75c },
	{ 0xa75e, 0xa75e },
	{ 0xa760, 0xa760 },
	{ 0xa762, 0xa762 },
	{ 0xa764, 0xa764 },
	{ 0xa766, 0xa766 },
	{ 0xa768, 0xa768 },
	{ 0xa76a, 0xa76a },
	{ 0xa76c, 0xa76c },
	{ 0xa76e, 0xa76e },
	{ 0xa779, 0xa779 },
	{ 0xa77b, 0xa77b },
	{ 0xa77d, 0xa77e },
	{ 0xa780, 0xa780 },
	{ 0xa782, 0xa782 },
	{ 0xa784, 0xa784 },
	{ 0xa786, 0xa786 },
	{ 0xa78b, 0xa78b },
	{ 0xa78d, 0xa78d },
	{ 0xa790, 0xa790 },
	{ 0xa792, 0xa792 },
	{ 0xa796, 0xa796 },
	{ 0xa798, 0xa798 },
	{ 0xa79a, 0xa79a },
	{ 0xa79c, 0xa79c },
	{ 0xa79e, 0xa79e },
	{ 0xa7a0, 0xa7a0 },
	{ 0xa7a2, 0xa7a2 },
	{ 0xa7a4, 0xa7a4 },
	{ 0xa7a6, 0xa7a6 },
	{ 0xa7a8, 0xa7a8 },
	{ 0xa7aa, 0xa7ae },
	{ 0xa7b0, 0xa7b4 },
	{ 0xa7b6, 0xa7b6 },
	{ 0xa7b8, 0xa7b8 },
	{ 0xa7ba, 0xa7ba },
	{ 0xa7bc, 0xa7bc },
	{ 0xa7be, 0xa7be },
	{ 0xa7c0, 0xa7c0 },
	{ 0xa7c2, 0xa7c2 },
	{ 0xa7c4, 0xa7c7 },
	{ 0xa7c9, 0xa7c9 },
	{ 0xa7cb, 0xa7cc },
	{ 0xa7ce, 0xa7ce },
	{ 0xa7d0, 0xa7d0 },
	{ 0xa7d2, 0xa7d2 },
	{ 0xa7d4, 0xa7d4 },
	{ 0xa7d6, 0xa7d6 },
	{ 0xa7d8, 0xa7d8 },
	{ 0xa7da, 0xa7da },
	{ 0xa7dc, 0xa7dc },
	{ 0xa7f5, 0xa7f5 },
	{ 0xff21, 0xff3a },
	{ 0x10400, 0x10427 },
	{ 0x104b0, 0x104d3 },
	{ 0x10570, 0x1057a },
	{ 0x1057c, 0x1058a },
	{ 0x1058c, 0x10592 },
	{ 0x10594, 0x10595 },
	{ 0x10c80, 0x10cb2 },
	{ 0x10d50, 0x10d65 },
	{ 0x118a0, 0x118bf },
	{ 0x16e40, 0x16e5f },
	{ 0x16ea0, 0x16eb8 },
	{ 0x1d400, 0x1d419 },
	{ 0x1d434, 0x1d44d },
	{ 0x1d468, 0x1d481 },
	{ 0x1d49c, 0x1d49c },
	{ 0x1d49e, 0x1d49f },
	{ 0x1d4a2, 0x1d4a2 },
	{ 0x1d4a5, 0x1d4a6 },
	{ 0x1d4a9, 0x1d4ac },
	{ 0x1d4ae, 0x1d4b5 },
	{ 0x1d4d0, 0x1d4e9 },
	{ 0x1d504, 0x1d505 },
	{ 0x1d507, 0x1d50a },
	{ 0x1d50d, 0x1d514 },
	{ 0x1d516, 0x1d51c },
	{ 0x1d538, 0x1d539 },
	{ 0x1d53b, 0x1d53e },
	{ 0x1d540, 0x1d544 },
	{ 0x1d546, 0x1d546 },
	{ 0x1d54a, 0x1d550 },
	{ 0x1d56c, 0x1d585 },
	{ 0x1d5a0, 0x1d5b9 },
	{ 0x1d5d4, 0x1d5ed },
	{ 0x1d608, 0x1d621 },
	{ 0x1d63c, 0x1d655 },
	{ 0x1d670, 0x1d689 },
	{ 0x1d6a8, 0x1d6c0 },
	{ 0x1d6e2, 0x1d6fa },
	{ 0x1d71c, 0x1d734 },
	{ 0x1d756, 0x1d76e },
	{ 0x1d790, 0x1d7a8 },
	{ 0x1d7ca, 0x1d7ca },
	{ 0x1e900, 0x1e921 },
	{ 0x1f130, 0x1f149 },
	{ 0x1f150, 0x1f169 },
	{ 0x1f170, 0x1f189 },
};

const int lowercase_letter_size = 677;
const CharRange lowercase_letter[lowercase_letter_size] = {
	{ 0x61, 0x7a },
	{ 0xaa, 0xaa },
	{ 0xb5, 0xb5 },
	{ 0xba, 0xba },
	{ 0xdf, 0xf6 },
	{ 0xf8, 0xff },
	{ 0x101, 0x101 },
	{ 0x103, 0x103 },
	{ 0x105, 0x105 },
	{ 0x107, 0x107 },
	{ 0x109, 0x109 },
	{ 0x10b, 0x10b },
	{ 0x10d, 0x10d },
	{ 0x10f, 0x10f },
	{ 0x111, 0x111 },
	{ 0x113, 0x113 },
	{ 0x115, 0x115 },
	{ 0x117, 0x117 },
	{ 0x119, 0x119 },
	{ 0x11b, 0x11b },
	{ 0x11d, 0x11d },
	{ 0x11f, 0x11f },
	{ 0x121, 0x121 },
	{ 0x123, 0x123 },
	{ 0x125, 0x125 },
	{ 0x127, 0x127 },
	{ 0x129, 0x129 },
	{ 0x12b, 0x12b },
	{ 0x12d, 0x12d },
	{ 0x12f, 0x12f },
	{ 0x131, 0x131 },
	{ 0x133, 0x133 },
	{ 0x135, 0x135 },
	{ 0x137, 0x138 },
	{ 0x13a, 0x13a },
	{ 0x13c, 0x13c },
	{ 0x13e, 0x13e },
	{ 0x140, 0x140 },
	{ 0x142, 0x142 },
	{ 0x144, 0x144 },
	{ 0x146, 0x146 },
	{ 0x148, 0x149 },
	{ 0x14b, 0x14b },
	{ 0x14d, 0x14d },
	{ 0x14f, 0x14f },
	{ 0x151, 0x151 },
	{ 0x153, 0x153 },
	{ 0x155, 0x155 },
	{ 0x157, 0x157 },
	{ 0x159, 0x159 },
	{ 0x15b, 0x15b },
	{ 0x15d, 0x15d },
	{ 0x15f, 0x15f },
	{ 0x161, 0x161 },
	{ 0x163, 0x163 },
	{ 0x165, 0x165 },
	{ 0x167, 0x167 },
	{ 0x169, 0x169 },
	{ 0x16b, 0x16b },
	{ 0x16d, 0x16d },
	{ 0x16f, 0x16f },
	{ 0x171, 0x171 },
	{ 0x173, 0x173 },
	{ 0x175, 0x175 },
	{ 0x177, 0x177 },
	{ 0x17a, 0x17a },
	{ 0x17c, 0x17c },
	{ 0x17e, 0x180 },
	{ 0x183, 0x183 },
	{ 0x185, 0x185 },
	{ 0x188, 0x188 },
	{ 0x18c, 0x18d },
	{ 0x192, 0x192 },
	{ 0x195, 0x195 },
	{ 0x199, 0x19b },
	{ 0x19e, 0x19e },
	{ 0x1a1, 0x1a1 },
	{ 0x1a3, 0x1a3 },
	{ 0x1a5, 0x1a5 },
	{ 0x1a8, 0x1a8 },
	{ 0x1aa, 0x1ab },
	{ 0x1ad, 0x1ad },
	{ 0x1b0, 0x1b0 },
	{ 0x1b4, 0x1b4 },
	{ 0x1b6, 0x1b6 },
	{ 0x1b9, 0x1ba },
	{ 0x1bd, 0x1bf },
	{ 0x1c6, 0x1c6 },
	{ 0x1c9, 0x1c9 },
	{ 0x1cc, 0x1cc },
	{ 0x1ce, 0x1ce },
	{ 0x1d0, 0x1d0 },
	{ 0x1d2, 0x1d2 },
	{ 0x1d4, 0x1d4 },
	{ 0x1d6, 0x1d6 },
	{ 0x1d8, 0x1d8 },
	{ 0x1da, 0x1da },
	{ 0x1dc, 0x1dd },
	{ 0x1df, 0x1df },
	{ 0x1e1, 0x1e1 },
	{ 0x1e3, 0x1e3 },
	{ 0x1e5, 0x1e5 },
	{ 0x1e7, 0x1e7 },
	{ 0x1e9, 0x1e9 },
	{ 0x1eb, 0x1eb },
	{ 0x1ed, 0x1ed },
	{ 0x1ef, 0x1f0 },
	{ 0x1f3, 0x1f3 },
	{ 0x1f5, 0x1f5 },
	{ 0x1f9, 0x1f9 },
	{ 0x1fb, 0x1fb },
	{ 0x1fd, 0x1fd },
	{ 0x1ff, 0x1ff },
	{ 0x201, 0x201 },
	{ 0x203, 0x203 },
	{ 0x205, 0x205 },
	{ 0x207, 0x207 },
	{ 0x209, 0x209 },
	{ 0x20b, 0x20b },
	{ 0x20d, 0x20d },
	{ 0x20f, 0x20f },
	{ 0x211, 0x211 },
	{ 0x213, 0x213 },
	{ 0x215, 0x215 },
	{ 0x217, 0x217 },
	{ 0x219, 0x219 },
	{ 0x21b, 0x21b },
	{ 0x21d, 0x21d },
	{ 0x21f, 0x21f },
	{ 0x221, 0x221 },
	{ 0x223, 0x223 },
	{ 0x225, 0x225 },
	{ 0x227, 0x227 },
	{ 0x229, 0x229 },
	{ 0x22b, 0x22b },
	{ 0x22d, 0x22d },
	{ 0x22f, 0x22f },
	{ 0x231, 0x231 },
	{ 0x233, 0x239 },
	{ 0x23c, 0x23c },
	{ 0x23f, 0x240 },
	{ 0x242, 0x242 },
	{ 0x247, 0x247 },
	{ 0x249, 0x249 },
	{ 0x24b, 0x24b },
	{ 0x24d, 0x24d },
	{ 0x24f, 0x293 },
	{ 0x296, 0x2b8 },
	{ 0x2c0, 0x2c1 },
	{ 0x2e0, 0x2e4 },
	{ 0x345, 0x345 },
	{ 0x371, 0x371 },
	{ 0x373, 0x373 },
	{ 0x377, 0x377 },
	{ 0x37a, 0x37d },
	{ 0x390, 0x390 },
	{ 0x3ac, 0x3ce },
	{ 0x3d0, 0x3d1 },
	{ 0x3d5, 0x3d7 },
	{ 0x3d9, 0x3d9 },
	{ 0x3db, 0x3db },
	{ 0x3dd, 0x3dd },
	{ 0x3df, 0x3df },
	{ 0x3e1, 0x3e1 },
	{ 0x3e3, 0x3e3 },
	{ 0x3e5, 0x3e5 },
	{ 0x3e7, 0x3e7 },
	{ 0x3e9, 0x3e9 },
	{ 0x3eb, 0x3eb },
	{ 0x3ed, 0x3ed },
	{ 0x3ef, 0x3f3 },
	{ 0x3f5, 0x3f5 },
	{ 0x3f8, 0x3f8 },
	{ 0x3fb, 0x3fc },
	{ 0x430, 0x45f },
	{ 0x461, 0x461 },
	{ 0x463, 0x463 },
	{ 0x465, 0x465 },
	{ 0x467, 0x467 },
	{ 0x469, 0x469 },
	{ 0x46b, 0x46b },
	{ 0x46d, 0x46d },
	{ 0x46f, 0x46f },
	{ 0x471, 0x471 },
	{ 0x473, 0x473 },
	{ 0x475, 0x475 },
	{ 0x477, 0x477 },
	{ 0x479, 0x479 },
	{ 0x47b, 0x47b },
	{ 0x47d, 0x47d },
	{ 0x47f, 0x47f },
	{ 0x481, 0x481 },
	{ 0x48b, 0x48b },
	{ 0x48d, 0x48d },
	{ 0x48f, 0x48f },
	{ 0x491, 0x491 },
	{ 0x493, 0x493 },
	{ 0x495, 0x495 },
	{ 0x497, 0x497 },
	{ 0x499, 0x499 },
	{ 0x49b, 0x49b },
	{ 0x49d, 0x49d },
	{ 0x49f, 0x49f },
	{ 0x4a1, 0x4a1 },
	{ 0x4a3, 0x4a3 },
	{ 0x4a5, 0x4a5 },
	{ 0x4a7, 0x4a7 },
	{ 0x4a9, 0x4a9 },
	{ 0x4ab, 0x4ab },
	{ 0x4ad, 0x4ad },
	{ 0x4af, 0x4af },
	{ 0x4b1, 0x4b1 },
	{ 0x4b3, 0x4b3 },
	{ 0x4b5, 0x4b5 },
	{ 0x4b7, 0x4b7 },
	{ 0x4b9, 0x4b9 },
	{ 0x4bb, 0x4bb },
	{ 0x4bd, 0x4bd },
	{ 0x4bf, 0x4bf },
	{ 0x4c2, 0x4c2 },
	{ 0x4c4, 0x4c4 },
	{ 0x4c6, 0x4c6 },
	{ 0x4c8, 0x4c8 },
	{ 0x4ca, 0x4ca },
	{ 0x4cc, 0x4cc },
	{ 0x4ce, 0x4cf },
	{ 0x4d1, 0x4d1 },
	{ 0x4d3, 0x4d3 },
	{ 0x4d5, 0x4d5 },
	{ 0x4d7, 0x4d7 },
	{ 0x4d9, 0x4d9 },
	{ 0x4db, 0x4db },
	{ 0x4dd, 0x4dd },
	{ 0x4df, 0x4df },
	{ 0x4e1, 0x4e1 },
	{ 0x4e3, 0x4e3 },
	{ 0x4e5, 0x4e5 },
	{ 0x4e7, 0x4e7 },
	{ 0x4e9, 0x4e9 },
	{ 0x4eb, 0x4eb },
	{ 0x4ed, 0x4ed },
	{ 0x4ef, 0x4ef },
	{ 0x4f1, 0x4f1 },
	{ 0x4f3, 0x4f3 },
	{ 0x4f5, 0x4f5 },
	{ 0x4f7, 0x4f7 },
	{ 0x4f9, 0x4f9 },
	{ 0x4fb, 0x4fb },
	{ 0x4fd, 0x4fd },
	{ 0x4ff, 0x4ff },
	{ 0x501, 0x501 },
	{ 0x503, 0x503 },
	{ 0x505, 0x505 },
	{ 0x507, 0x507 },
	{ 0x509, 0x509 },
	{ 0x50b, 0x50b },
	{ 0x50d, 0x50d },
	{ 0x50f, 0x50f },
	{ 0x511, 0x511 },
	{ 0x513, 0x513 },
	{ 0x515, 0x515 },
	{ 0x517, 0x517 },
	{ 0x519, 0x519 },
	{ 0x51b, 0x51b },
	{ 0x51d, 0x51d },
	{ 0x51f, 0x51f },
	{ 0x521, 0x521 },
	{ 0x523, 0x523 },
	{ 0x525, 0x525 },
	{ 0x527, 0x527 },
	{ 0x529, 0x529 },
	{ 0x52b, 0x52b },
	{ 0x52d, 0x52d },
	{ 0x52f, 0x52f },
	{ 0x560, 0x588 },
	{ 0x10d0, 0x10fa },
	{ 0x10fc, 0x10ff },
	{ 0x13f8, 0x13fd },
	{ 0x1c80, 0x1c88 },
	{ 0x1c8a, 0x1c8a },
	{ 0x1d00, 0x1dbf },
	{ 0x1e01, 0x1e01 },
	{ 0x1e03, 0x1e03 },
	{ 0x1e05, 0x1e05 },
	{ 0x1e07, 0x1e07 },
	{ 0x1e09, 0x1e09 },
	{ 0x1e0b, 0x1e0b },
	{ 0x1e0d, 0x1e0d },
	{ 0x1e0f, 0x1e0f },
	{ 0x1e11, 0x1e11 },
	{ 0x1e13, 0x1e13 },
	{ 0x1e15, 0x1e15 },
	{ 0x1e17, 0x1e17 },
	{ 0x1e19, 0x1e19 },
	{ 0x1e1b, 0x1e1b },
	{ 0x1e1d, 0x1e1d },
	{ 0x1e1f, 0x1e1f },
	{ 0x1e21, 0x1e21 },
	{ 0x1e23, 0x1e23 },
	{ 0x1e25, 0x1e25 },
	{ 0x1e27, 0x1e27 },
	{ 0x1e29, 0x1e29 },
	{ 0x1e2b, 0x1e2b },
	{ 0x1e2d, 0x1e2d },
	{ 0x1e2f, 0x1e2f },
	{ 0x1e31, 0x1e31 },
	{ 0x1e33, 0x1e33 },
	{ 0x1e35, 0x1e35 },
	{ 0x1e37, 0x1e37 },
	{ 0x1e39, 0x1e39 },
	{ 0x1e3b, 0x1e3b },
	{ 0x1e3d, 0x1e3d },
	{ 0x1e3f, 0x1e3f },
	{ 0x1e41, 0x1e41 },
	{ 0x1e43, 0x1e43 },
	{ 0x1e45, 0x1e45 },
	{ 0x1e47, 0x1e47 },
	{ 0x1e49, 0x1e49 },
	{ 0x1e4b, 0x1e4b },
	{ 0x1e4d, 0x1e4d },
	{ 0x1e4f, 0x1e4f },
	{ 0x1e51, 0x1e51 },
	{ 0x1e53, 0x1e53 },
	{ 0x1e55, 0x1e55 },
	{ 0x1e57, 0x1e57 },
	{ 0x1e59, 0x1e59 },
	{ 0x1e5b, 0x1e5b },
	{ 0x1e5d, 0x1e5d },
	{ 0x1e5f, 0x1e5f },
	{ 0x1e61, 0x1e61 },
	{ 0x1e63, 0x1e63 },
	{ 0x1e65, 0x1e65 },
	{ 0x1e67, 0x1e67 },
	{ 0x1e69, 0x1e69 },
	{ 0x1e6b, 0x1e6b },
	{ 0x1e6d, 0x1e6d },
	{ 0x1e6f, 0x1e6f },
	{ 0x1e71, 0x1e71 },
	{ 0x1e73, 0x1e73 },
	{ 0x1e75, 0x1e75 },
	{ 0x1e77, 0x1e77 },
	{ 0x1e79, 0x1e79 },
	{ 0x1e7b, 0x1e7b },
	{ 0x1e7d, 0x1e7d },
	{ 0x1e7f, 0x1e7f },
	{ 0x1e81, 0x1e81 },
	{ 0x1e83, 0x1e83 },
	{ 0x1e85, 0x1e85 },
	{ 0x1e87, 0x1e87 },
	{ 0x1e89, 0x1e89 },
	{ 0x1e8b, 0x1e8b },
	{ 0x1e8d, 0x1e8d },
	{ 0x1e8f, 0x1e8f },
	{ 0x1e91, 0x1e91 },
	{ 0x1e93, 0x1e93 },
	{ 0x1e95, 0x1e9d },
	{ 0x1e9f, 0x1e9f },
	{ 0x1ea1, 0x1ea1 },
	{ 0x1ea3, 0x1ea3 },
	{ 0x1ea5, 0x1ea5 },
	{ 0x1ea7, 0x1ea7 },
	{ 0x1ea9, 0x1ea9 },
	{ 0x1eab, 0x1eab },
	{ 0x1ead, 0x1ead },
	{ 0x1eaf, 0x1eaf },
	{ 0x1eb1, 0x1eb1 },
	{ 0x1eb3, 0x1eb3 },
	{ 0x1eb5, 0x1eb5 },
	{ 0x1eb7, 0x1eb7 },
	{ 0x1eb9, 0x1eb9 },
	{ 0x1ebb, 0x1ebb },
	{ 0x1ebd, 0x1ebd },
	{ 0x1ebf, 0x1ebf },
	{ 0x1ec1, 0x1ec1 },
	{ 0x1ec3, 0x1ec3 },
	{ 0x1ec5, 0x1ec5 },
	{ 0x1ec7, 0x1ec7 },
	{ 0x1ec9, 0x1ec9 },
	{ 0x1ecb, 0x1ecb },
	{ 0x1ecd, 0x1ecd },
	{ 0x1ecf, 0x1ecf },
	{ 0x1ed1, 0x1ed1 },
	{ 0x1ed3, 0x1ed3 },
	{ 0x1ed5, 0x1ed5 },
	{ 0x1ed7, 0x1ed7 },
	{ 0x1ed9, 0x1ed9 },
	{ 0x1edb, 0x1edb },
	{ 0x1edd, 0x1edd },
	{ 0x1edf, 0x1edf },
	{ 0x1ee1, 0x1ee1 },
	{ 0x1ee3, 0x1ee3 },
	{ 0x1ee5, 0x1ee5 },
	{ 0x1ee7, 0x1ee7 },
	{ 0x1ee9, 0x1ee9 },
	{ 0x1eeb, 0x1eeb },
	{ 0x1eed, 0x1eed },
	{ 0x1eef, 0x1eef },
	{ 0x1ef1, 0x1ef1 },
	{ 0x1ef3, 0x1ef3 },
	{ 0x1ef5, 0x1ef5 },
	{ 0x1ef7, 0x1ef7 },
	{ 0x1ef9, 0x1ef9 },
	{ 0x1efb, 0x1efb },
	{ 0x1efd, 0x1efd },
	{ 0x1eff, 0x1f07 },
	{ 0x1f10, 0x1f15 },
	{ 0x1f20, 0x1f27 },
	{ 0x1f30, 0x1f37 },
	{ 0x1f40, 0x1f45 },
	{ 0x1f50, 0x1f57 },
	{ 0x1f60, 0x1f67 },
	{ 0x1f70, 0x1f7d },
	{ 0x1f80, 0x1f87 },
	{ 0x1f90, 0x1f97 },
	{ 0x1fa0, 0x1fa7 },
	{ 0x1fb0, 0x1fb4 },
	{ 0x1fb6, 0x1fb7 },
	{ 0x1fbe, 0x1fbe },
	{ 0x1fc2, 0x1fc4 },
	{ 0x1fc6, 0x1fc7 },
	{ 0x1fd0, 0x1fd3 },
	{ 0x1fd6, 0x1fd7 },
	{ 0x1fe0, 0x1fe7 },
	{ 0x1ff2, 0x1ff4 },
	{ 0x1ff6, 0x1ff7 },
	{ 0x2071, 0x2071 },
	{ 0x207f, 0x207f },
	{ 0x2090, 0x209c },
	{ 0x210a, 0x210a },
	{ 0x210e, 0x210f },
	{ 0x2113, 0x2113 },
	{ 0x212f, 0x212f },
	{ 0x2134, 0x2134 },
	{ 0x2139, 0x2139 },
	{ 0x213c, 0x213d },
	{ 0x2146, 0x2149 },
	{ 0x214e, 0x214e },
	{ 0x2170, 0x217f },
	{ 0x2184, 0x2184 },
	{ 0x24d0, 0x24e9 },
	{ 0x2c30, 0x2c5f },
	{ 0x2c61, 0x2c61 },
	{ 0x2c65, 0x2c66 },
	{ 0x2c68, 0x2c68 },
	{ 0x2c6a, 0x2c6a },
	{ 0x2c6c, 0x2c6c },
	{ 0x2c71, 0x2c71 },
	{ 0x2c73, 0x2c74 },
	{ 0x2c76, 0x2c7d },
	{ 0x2c81, 0x2c81 },
	{ 0x2c83, 0x2c83 },
	{ 0x2c85, 0x2c85 },
	{ 0x2c87, 0x2c87 },
	{ 0x2c89, 0x2c89 },
	{ 0x2c8b, 0x2c8b },
	{ 0x2c8d, 0x2c8d },
	{ 0x2c8f, 0x2c8f },
	{ 0x2c91, 0x2c91 },
	{ 0x2c93, 0x2c93 },
	{ 0x2c95, 0x2c95 },
	{ 0x2c97, 0x2c97 },
	{ 0x2c99, 0x2c99 },
	{ 0x2c9b, 0x2c9b },
	{ 0x2c9d, 0x2c9d },
	{ 0x2c9f, 0x2c9f },
	{ 0x2ca1, 0x2ca1 },
	{ 0x2ca3, 0x2ca3 },
	{ 0x2ca5, 0x2ca5 },
	{ 0x2ca7, 0x2ca7 },
	{ 0x2ca9, 0x2ca9 },
	{ 0x2cab, 0x2cab },
	{ 0x2cad, 0x2cad },
	{ 0x2caf, 0x2caf },
	{ 0x2cb1, 0x2cb1 },
	{ 0x2cb3, 0x2cb3 },
	{ 0x2cb5, 0x2cb5 },
	{ 0x2cb7, 0x2cb7 },
	{ 0x2cb9, 0x2cb9 },
	{ 0x2cbb, 0x2cbb },
	{ 0x2cbd, 0x2cbd },
	{ 0x2cbf, 0x2cbf },
	{ 0x2cc1, 0x2cc1 },
	{ 0x2cc3, 0x2cc3 },
	{ 0x2cc5, 0x2cc5 },
	{ 0x2cc7, 0x2cc7 },
	{ 0x2cc9, 0x2cc9 },
	{ 0x2ccb, 0x2ccb },
	{ 0x2ccd, 0x2ccd },
	{ 0x2ccf, 0x2ccf },
	{ 0x2cd1, 0x2cd1 },
	{ 0x2cd3, 0x2cd3 },
	{ 0x2cd5, 0x2cd5 },
	{ 0x2cd7, 0x2cd7 },
	{ 0x2cd9, 0x2cd9 },
	{ 0x2cdb, 0x2cdb },
	{ 0x2cdd, 0x2cdd },
	{ 0x2cdf, 0x2cdf },
	{ 0x2ce1, 0x2ce1 },
	{ 0x2ce3, 0x2ce4 },
	{ 0x2cec, 0x2cec },
	{ 0x2cee, 0x2cee },
	{ 0x2cf3, 0x2cf3 },
	{ 0x2d00, 0x2d25 },
	{ 0x2d27, 0x2d27 },
	{ 0x2d2d, 0x2d2d },
	{ 0xa641, 0xa641 },
	{ 0xa643, 0xa643 },
	{ 0xa645, 0xa645 },
	{ 0xa647, 0xa647 },
	{ 0xa649, 0xa649 },
	{ 0xa64b, 0xa64b },
	{ 0xa64d, 0xa64d },
	{ 0xa64f, 0xa64f },
	{ 0xa651, 0xa651 },
	{ 0xa653, 0xa653 },
	{ 0xa655, 0xa655 },
	{ 0xa657, 0xa657 },
	{ 0xa659, 0xa659 },
	{ 0xa65b, 0xa65b },
	{ 0xa65d, 0xa65d },
	{ 0xa65f, 0xa65f },
	{ 0xa661, 0xa661 },
	{ 0xa663, 0xa663 },
	{ 0xa665, 0xa665 },
	{ 0xa667, 0xa667 },
	{ 0xa669, 0xa669 },
	{ 0xa66b, 0xa66b },
	{ 0xa66d, 0xa66d },
	{ 0xa681, 0xa681 },
	{ 0xa683, 0xa683 },
	{ 0xa685, 0xa685 },
	{ 0xa687, 0xa687 },
	{ 0xa689, 0xa689 },
	{ 0xa68b, 0xa68b },
	{ 0xa68d, 0xa68d },
	{ 0xa68f, 0xa68f },
	{ 0xa691, 0xa691 },
	{ 0xa693, 0xa693 },
	{ 0xa695, 0xa695 },
	{ 0xa697, 0xa697 },
	{ 0xa699, 0xa699 },
	{ 0xa69b, 0xa69d },
	{ 0xa723, 0xa723 },
	{ 0xa725, 0xa725 },
	{ 0xa727, 0xa727 },
	{ 0xa729, 0xa729 },
	{ 0xa72b, 0xa72b },
	{ 0xa72d, 0xa72d },
	{ 0xa72f, 0xa731 },
	{ 0xa733, 0xa733 },
	{ 0xa735, 0xa735 },
	{ 0xa737, 0xa737 },
	{ 0xa739, 0xa739 },
	{ 0xa73b, 0xa73b },
	{ 0xa73d, 0xa73d },
	{ 0xa73f, 0xa73f },
	{ 0xa741, 0xa741 },
	{ 0xa743, 0xa743 },
	{ 0xa745, 0xa745 },
	{ 0xa747, 0xa747 },
	{ 0xa749, 0xa749 },
	{ 0xa74b, 0xa74b },
	{ 0xa74d, 0xa74d },
	{ 0xa74f, 0xa74f },
	{ 0xa751, 0xa751 },
	{ 0xa753, 0xa753 },
	{ 0xa755, 0xa755 },
	{ 0xa757, 0xa757 },
	{ 0xa759, 0xa759 },
	{ 0xa75b, 0xa75b },
	{ 0xa75d, 0xa75d },
	{ 0xa75f, 0xa75f },
	{ 0xa761, 0xa761 },
	{ 0xa763, 0xa763 },
	{ 0xa765, 0xa765 },
	{ 0xa767, 0xa767 },
	{ 0xa769, 0xa769 },
	{ 0xa76b, 0xa76b },
	{ 0xa76d, 0xa76d },
	{ 0xa76f, 0xa778 },
	{ 0xa77a, 0xa77a },
	{ 0xa77c, 0xa77c },
	{ 0xa77f, 0xa77f },
	{ 0xa781, 0xa781 },
	{ 0xa783, 0xa783 },
	{ 0xa785, 0xa785 },
	{ 0xa787, 0xa787 },
	{ 0xa78c, 0xa78c },
	{ 0xa78e, 0xa78e },
	{ 0xa791, 0xa791 },
	{ 0xa793, 0xa795 },
	{ 0xa797, 0xa797 },
	{ 0xa799, 0xa799 },
	{ 0xa79b, 0xa79b },
	{ 0xa79d, 0xa79d },
	{ 0xa79f, 0xa79f },
	{ 0xa7a1, 0xa7a1 },
	{ 0xa7a3, 0xa7a3 },
	{ 0xa7a5, 0xa7a5 },
	{ 0xa7a7, 0xa7a7 },
	{ 0xa7a9, 0xa7a9 },
	{ 0xa7af, 0xa7af },
	{ 0xa7b5, 0xa7b5 },
	{ 0xa7b7, 0xa7b7 },
	{ 0xa7b9, 0xa7b9 },
	{ 0xa7bb, 0xa7bb },
	{ 0xa7bd, 0xa7bd },
	{ 0xa7bf, 0xa7bf },
	{ 0xa7c1, 0xa7c1 },
	{ 0xa7c3, 0xa7c3 },
	{ 0xa7c8, 0xa7c8 },
	{ 0xa7ca, 0xa7ca },
	{ 0xa7cd, 0xa7cd },
	{ 0xa7cf, 0xa7cf },
	{ 0xa7d1, 0xa7d1 },
	{ 0xa7d3, 0xa7d3 },
	{ 0xa7d5, 0xa7d5 },
	{ 0xa7d7, 0xa7d7 },
	{ 0xa7d9, 0xa7d9 },
	{ 0xa7db, 0xa7db },
	{ 0xa7f1, 0xa7f4 },
	{ 0xa7f6, 0xa7f6 },
	{ 0xa7f8, 0xa7fa },
	{ 0xab30, 0xab5a },
	{ 0xab5c, 0xab69 },
	{ 0xab70, 0xabbf },
	{ 0xfb00, 0xfb06 },
	{ 0xfb13, 0xfb17 },
	{ 0xff41, 0xff5a },
	{ 0x10428, 0x1044f },
	{ 0x104d8, 0x104fb },
	{ 0x10597, 0x105a1 },
	{ 0x105a3, 0x105b1 },
	{ 0x105b3, 0x105b9 },
	{ 0x105bb, 0x105bc },
	{ 0x10780, 0x10780 },
	{ 0x10783, 0x10785 },
	{ 0x10787, 0x107b0 },
	{ 0x107b2, 0x107ba },
	{ 0x10cc0, 0x10cf2 },
	{ 0x10d70, 0x10d85 },
	{ 0x118c0, 0x118df },
	{ 0x16e60, 0x16e7f },
	{ 0x16ebb, 0x16ed3 },
	{ 0x1d41a, 0x1d433 },
	{ 0x1d44e, 0x1d454 },
	{ 0x1d456, 0x1d467 },
	{ 0x1d482, 0x1d49b },
	{ 0x1d4b6, 0x1d4b9 },
	{ 0x1d4bb, 0x1d4bb },
	{ 0x1d4bd, 0x1d4c3 },
	{ 0x1d4c5, 0x1d4cf },
	{ 0x1d4ea, 0x1d503 },
	{ 0x1d51e, 0x1d537 },
	{ 0x1d552, 0x1d56b },
	{ 0x1d586, 0x1d59f },
	{ 0x1d5ba, 0x1d5d3 },
	{ 0x1d5ee, 0x1d607 },
	{ 0x1d622, 0x1d63b },
	{ 0x1d656, 0x1d66f },
	{ 0x1d68a, 0x1d6a5 },
	{ 0x1d6c2, 0x1d6da },
	{ 0x1d6dc, 0x1d6e1 },
	{ 0x1d6fc, 0x1d714 },
	{ 0x1d716, 0x1d71b },
	{ 0x1d736, 0x1d74e },
	{ 0x1d750, 0x1d755 },
	{ 0x1d770, 0x1d788 },
	{ 0x1d78a, 0x1d78f },
	{ 0x1d7aa, 0x1d7c2 },
	{ 0x1d7c4, 0x1d7c9 },
	{ 0x1d7cb, 0x1d7cb },
	{ 0x1df00, 0x1df09 },
	{ 0x1df0b, 0x1df1e },
	{ 0x1df25, 0x1df2a },
	{ 0x1e030, 0x1e06d },
	{ 0x1e922, 0x1e943 },
};

const int unicode_letter_size = 761;
const CharRange unicode_letter[unicode_letter_size] = {
	{ 0x41, 0x5a },
	{ 0x61, 0x7a },
	{ 0xaa, 0xaa },
	{ 0xb5, 0xb5 },
	{ 0xba, 0xba },
	{ 0xc0, 0xd6 },
	{ 0xd8, 0xf6 },
	{ 0xf8, 0x2c1 },
	{ 0x2c6, 0x2d1 },
	{ 0x2e0, 0x2e4 },
	{ 0x2ec, 0x2ec },
	{ 0x2ee, 0x2ee },
	{ 0x345, 0x345 },
	{ 0x363, 0x374 },
	{ 0x376, 0x377 },
	{ 0x37a, 0x37d },
	{ 0x37f, 0x37f },
	{ 0x386, 0x386 },
	{ 0x388, 0x38a },
	{ 0x38c, 0x38c },
	{ 0x38e, 0x3a1 },
	{ 0x3a3, 0x3f5 },
	{ 0x3f7, 0x481 },
	{ 0x48a, 0x52f },
	{ 0x531, 0x556 },
	{ 0x559, 0x559 },
	{ 0x560, 0x588 },
	{ 0x5b0, 0x5bd },
	{ 0x5bf, 0x5bf },
	{ 0x5c1, 0x5c2 },
	{ 0x5c4, 0x5c5 },
	{ 0x5c7, 0x5c7 },
	{ 0x5d0, 0x5ea },
	{ 0x5ef, 0x5f2 },
	{ 0x610, 0x61a },
	{ 0x620, 0x657 },
	{ 0x659, 0x65f },
	{ 0x66e, 0x6d3 },
	{ 0x6d5, 0x6dc },
	{ 0x6e1, 0x6e8 },
	{ 0x6ed, 0x6ef },
	{ 0x6fa, 0x6fc },
	{ 0x6ff, 0x6ff },
	{ 0x710, 0x73f },
	{ 0x74d, 0x7b1 },
	{ 0x7ca, 0x7ea },
	{ 0x7f4, 0x7f5 },
	{ 0x7fa, 0x7fa },
	{ 0x800, 0x817 },
	{ 0x81a, 0x82c },
	{ 0x840, 0x858 },
	{ 0x860, 0x86a },
	{ 0x870, 0x887 },
	{ 0x889, 0x88f },
	{ 0x897, 0x897 },
	{ 0x8a0, 0x8c9 },
	{ 0x8d4, 0x8df },
	{ 0x8e3, 0x8e9 },
	{ 0x8f0, 0x93b },
	{ 0x93d, 0x94c },
	{ 0x94e, 0x950 },
	{ 0x955, 0x963 },
	{ 0x971, 0x983 },
	{ 0x985, 0x98c },
	{ 0x98f, 0x990 },
	{ 0x993, 0x9a8 },
	{ 0x9aa, 0x9b0 },
	{ 0x9b2, 0x9b2 },
	{ 0x9b6, 0x9b9 },
	{ 0x9bd, 0x9c4 },
	{ 0x9c7, 0x9c8 },
	{ 0x9cb, 0x9cc },
	{ 0x9ce, 0x9ce },
	{ 0x9d7, 0x9d7 },
	{ 0x9dc, 0x9dd },
	{ 0x9df, 0x9e3 },
	{ 0x9f0, 0x9f1 },
	{ 0x9fc, 0x9fc },
	{ 0xa01, 0xa03 },
	{ 0xa05, 0xa0a },
	{ 0xa0f, 0xa10 },
	{ 0xa13, 0xa28 },
	{ 0xa2a, 0xa30 },
	{ 0xa32, 0xa33 },
	{ 0xa35, 0xa36 },
	{ 0xa38, 0xa39 },
	{ 0xa3e, 0xa42 },
	{ 0xa47, 0xa48 },
	{ 0xa4b, 0xa4c },
	{ 0xa51, 0xa51 },
	{ 0xa59, 0xa5c },
	{ 0xa5e, 0xa5e },
	{ 0xa70, 0xa75 },
	{ 0xa81, 0xa83 },
	{ 0xa85, 0xa8d },
	{ 0xa8f, 0xa91 },
	{ 0xa93, 0xaa8 },
	{ 0xaaa, 0xab0 },
	{ 0xab2, 0xab3 },
	{ 0xab5, 0xab9 },
	{ 0xabd, 0xac5 },
	{ 0xac7, 0xac9 },
	{ 0xacb, 0xacc },
	{ 0xad0, 0xad0 },
	{ 0xae0, 0xae3 },
	{ 0xaf9, 0xafc },
	{ 0xb01, 0xb03 },
	{ 0xb05, 0xb0c },
	{ 0xb0f, 0xb10 },
	{ 0xb13, 0xb28 },
	{ 0xb2a, 0xb30 },
	{ 0xb32, 0xb33 },
	{ 0xb35, 0xb39 },
	{ 0xb3d, 0xb44 },
	{ 0xb47, 0xb48 },
	{ 0xb4b, 0xb4c },
	{ 0xb56, 0xb57 },
	{ 0xb5c, 0xb5d },
	{ 0xb5f, 0xb63 },
	{ 0xb71, 0xb71 },
	{ 0xb82, 0xb83 },
	{ 0xb85, 0xb8a },
	{ 0xb8e, 0xb90 },
	{ 0xb92, 0xb95 },
	{ 0xb99, 0xb9a },
	{ 0xb9c, 0xb9c },
	{ 0xb9e, 0xb9f },
	{ 0xba3, 0xba4 },
	{ 0xba8, 0xbaa },
	{ 0xbae, 0xbb9 },
	{ 0xbbe, 0xbc2 },
	{ 0xbc6, 0xbc8 },
	{ 0xbca, 0xbcc },
	{ 0xbd0, 0xbd0 },
	{ 0xbd7, 0xbd7 },
	{ 0xc00, 0xc0c },
	{ 0xc0e, 0xc10 },
	{ 0xc12, 0xc28 },
	{ 0xc2a, 0xc39 },
	{ 0xc3d, 0xc44 },
	{ 0xc46, 0xc48 },
	{ 0xc4a, 0xc4c },
	{ 0xc55, 0xc56 },
	{ 0xc58, 0xc5a },
	{ 0xc5c, 0xc5d },
	{ 0xc60, 0xc63 },
	{ 0xc80, 0xc83 },
	{ 0xc85, 0xc8c },
	{ 0xc8e, 0xc90 },
	{ 0xc92, 0xca8 },
	{ 0xcaa, 0xcb3 },
	{ 0xcb5, 0xcb9 },
	{ 0xcbd, 0xcc4 },
	{ 0xcc6, 0xcc8 },
	{ 0xcca, 0xccc },
	{ 0xcd5, 0xcd6 },
	{ 0xcdc, 0xcde },
	{ 0xce0, 0xce3 },
	{ 0xcf1, 0xcf3 },
	{ 0xd00, 0xd0c },
	{ 0xd0e, 0xd10 },
	{ 0xd12, 0xd3a },
	{ 0xd3d, 0xd44 },
	{ 0xd46, 0xd48 },
	{ 0xd4a, 0xd4c },
	{ 0xd4e, 0xd4e },
	{ 0xd54, 0xd57 },
	{ 0xd5f, 0xd63 },
	{ 0xd7a, 0xd7f },
	{ 0xd81, 0xd83 },
	{ 0xd85, 0xd96 },
	{ 0xd9a, 0xdb1 },
	{ 0xdb3, 0xdbb },
	{ 0xdbd, 0xdbd },
	{ 0xdc0, 0xdc6 },
	{ 0xdcf, 0xdd4 },
	{ 0xdd6, 0xdd6 },
	{ 0xdd8, 0xddf },
	{ 0xdf2, 0xdf3 },
	{ 0xe01, 0xe3a },
	{ 0xe40, 0xe46 },
	{ 0xe4d, 0xe4d },
	{ 0xe81, 0xe82 },
	{ 0xe84, 0xe84 },
	{ 0xe86, 0xe8a },
	{ 0xe8c, 0xea3 },
	{ 0xea5, 0xea5 },
	{ 0xea7, 0xeb9 },
	{ 0xebb, 0xebd },
	{ 0xec0, 0xec4 },
	{ 0xec6, 0xec6 },
	{ 0xecd, 0xecd },
	{ 0xedc, 0xedf },
	{ 0xf00, 0xf00 },
	{ 0xf40, 0xf47 },
	{ 0xf49, 0xf6c },
	{ 0xf71, 0xf83 },
	{ 0xf88, 0xf97 },
	{ 0xf99, 0xfbc },
	{ 0x1000, 0x1036 },
	{ 0x1038, 0x1038 },
	{ 0x103b, 0x103f },
	{ 0x1050, 0x108f },
	{ 0x109a, 0x109d },
	{ 0x10a0, 0x10c5 },
	{ 0x10c7, 0x10c7 },
	{ 0x10cd, 0x10cd },
	{ 0x10d0, 0x10fa },
	{ 0x10fc, 0x1248 },
	{ 0x124a, 0x124d },
	{ 0x1250, 0x1256 },
	{ 0x1258, 0x1258 },
	{ 0x125a, 0x125d },
	{ 0x1260, 0x1288 },
	{ 0x128a, 0x128d },
	{ 0x1290, 0x12b0 },
	{ 0x12b2, 0x12b5 },
	{ 0x12b8, 0x12be },
	{ 0x12c0, 0x12c0 },
	{ 0x12c2, 0x12c5 },
	{ 0x12c8, 0x12d6 },
	{ 0x12d8, 0x1310 },
	{ 0x1312, 0x1315 },
	{ 0x1318, 0x135a },
	{ 0x1380, 0x138f },
	{ 0x13a0, 0x13f5 },
	{ 0x13f8, 0x13fd },
	{ 0x1401, 0x166c },
	{ 0x166f, 0x167f },
	{ 0x1681, 0x169a },
	{ 0x16a0, 0x16ea },
	{ 0x16ee, 0x16f8 },
	{ 0x1700, 0x1713 },
	{ 0x171f, 0x1733 },
	{ 0x1740, 0x1753 },
	{ 0x1760, 0x176c },
	{ 0x176e, 0x1770 },
	{ 0x1772, 0x1773 },
	{ 0x1780, 0x17b3 },
	{ 0x17b6, 0x17c8 },
	{ 0x17d7, 0x17d7 },
	{ 0x17dc, 0x17dc },
	{ 0x1820, 0x1878 },
	{ 0x1880, 0x18aa },
	{ 0x18b0, 0x18f5 },
	{ 0x1900, 0x191e },
	{ 0x1920, 0x192b },
	{ 0x1930, 0x1938 },
	{ 0x1950, 0x196d },
	{ 0x1970, 0x1974 },
	{ 0x1980, 0x19ab },
	{ 0x19b0, 0x19c9 },
	{ 0x1a00, 0x1a1b },
	{ 0x1a20, 0x1a5e },
	{ 0x1a61, 0x1a74 },
	{ 0x1aa7, 0x1aa7 },
	{ 0x1abf, 0x1ac0 },
	{ 0x1acc, 0x1ace },
	{ 0x1b00, 0x1b33 },
	{ 0x1b35, 0x1b43 },
	{ 0x1b45, 0x1b4c },
	{ 0x1b80, 0x1ba9 },
	{ 0x1bac, 0x1baf },
	{ 0x1bba, 0x1be5 },
	{ 0x1be7, 0x1bf1 },
	{ 0x1c00, 0x1c36 },
	{ 0x1c4d, 0x1c4f },
	{ 0x1c5a, 0x1c7d },
	{ 0x1c80, 0x1c8a },
	{ 0x1c90, 0x1cba },
	{ 0x1cbd, 0x1cbf },
	{ 0x1ce9, 0x1cec },
	{ 0x1cee, 0x1cf3 },
	{ 0x1cf5, 0x1cf6 },
	{ 0x1cfa, 0x1cfa },
	{ 0x1d00, 0x1dbf },
	{ 0x1dd3, 0x1df4 },
	{ 0x1e00, 0x1f15 },
	{ 0x1f18, 0x1f1d },
	{ 0x1f20, 0x1f45 },
	{ 0x1f48, 0x1f4d },
	{ 0x1f50, 0x1f57 },
	{ 0x1f59, 0x1f59 },
	{ 0x1f5b, 0x1f5b },
	{ 0x1f5d, 0x1f5d },
	{ 0x1f5f, 0x1f7d },
	{ 0x1f80, 0x1fb4 },
	{ 0x1fb6, 0x1fbc },
	{ 0x1fbe, 0x1fbe },
	{ 0x1fc2, 0x1fc4 },
	{ 0x1fc6, 0x1fcc },
	{ 0x1fd0, 0x1fd3 },
	{ 0x1fd6, 0x1fdb },
	{ 0x1fe0, 0x1fec },
	{ 0x1ff2, 0x1ff4 },
	{ 0x1ff6, 0x1ffc },
	{ 0x2071, 0x2071 },
	{ 0x207f, 0x207f },
	{ 0x2090, 0x209c },
	{ 0x2102, 0x2102 },
	{ 0x2107, 0x2107 },
	{ 0x210a, 0x2113 },
	{ 0x2115, 0x2115 },
	{ 0x2119, 0x211d },
	{ 0x2124, 0x2124 },
	{ 0x2126, 0x2126 },
	{ 0x2128, 0x2128 },
	{ 0x212a, 0x212d },
	{ 0x212f, 0x2139 },
	{ 0x213c, 0x213f },
	{ 0x2145, 0x2149 },
	{ 0x214e, 0x214e },
	{ 0x2160, 0x2188 },
	{ 0x24b6, 0x24e9 },
	{ 0x2c00, 0x2ce4 },
	{ 0x2ceb, 0x2cee },
	{ 0x2cf2, 0x2cf3 },
	{ 0x2d00, 0x2d25 },
	{ 0x2d27, 0x2d27 },
	{ 0x2d2d, 0x2d2d },
	{ 0x2d30, 0x2d67 },
	{ 0x2d6f, 0x2d6f },
	{ 0x2d80, 0x2d96 },
	{ 0x2da0, 0x2da6 },
	{ 0x2da8, 0x2dae },
	{ 0x2db0, 0x2db6 },
	{ 0x2db8, 0x2dbe },
	{ 0x2dc0, 0x2dc6 },
	{ 0x2dc8, 0x2dce },
	{ 0x2dd0, 0x2dd6 },
	{ 0x2dd8, 0x2dde },
	{ 0x2de0, 0x2dff },
	{ 0x2e2f, 0x2e2f },
	{ 0x3005, 0x3007 },
	{ 0x3021, 0x3029 },
	{ 0x3031, 0x3035 },
	{ 0x3038, 0x303c },
	{ 0x3041, 0x3096 },
	{ 0x309d, 0x309f },
	{ 0x30a1, 0x30fa },
	{ 0x30fc, 0x30ff },
	{ 0x3105, 0x312f },
	{ 0x3131, 0x318e },
	{ 0x31a0, 0x31bf },
	{ 0x31f0, 0x31ff },
	{ 0x3400, 0x4dbf },
	{ 0x4e00, 0xa48c },
	{ 0xa4d0, 0xa4fd },
	{ 0xa500, 0xa60c },
	{ 0xa610, 0xa61f },
	{ 0xa62a, 0xa62b },
	{ 0xa640, 0xa66e },
	{ 0xa674, 0xa67b },
	{ 0xa67f, 0xa6ef },
	{ 0xa717, 0xa71f },
	{ 0xa722, 0xa788 },
	{ 0xa78b, 0xa7dc },
	{ 0xa7f1, 0xa805 },
	{ 0xa807, 0xa827 },
	{ 0xa840, 0xa873 },
	{ 0xa880, 0xa8c3 },
	{ 0xa8c5, 0xa8c5 },
	{ 0xa8f2, 0xa8f7 },
	{ 0xa8fb, 0xa8fb },
	{ 0xa8fd, 0xa8ff },
	{ 0xa90a, 0xa92a },
	{ 0xa930, 0xa952 },
	{ 0xa960, 0xa97c },
	{ 0xa980, 0xa9b2 },
	{ 0xa9b4, 0xa9bf },
	{ 0xa9cf, 0xa9cf },
	{ 0xa9e0, 0xa9ef },
	{ 0xa9fa, 0xa9fe },
	{ 0xaa00, 0xaa36 },
	{ 0xaa40, 0xaa4d },
	{ 0xaa60, 0xaa76 },
	{ 0xaa7a, 0xaabe },
	{ 0xaac0, 0xaac0 },
	{ 0xaac2, 0xaac2 },
	{ 0xaadb, 0xaadd },
	{ 0xaae0, 0xaaef },
	{ 0xaaf2, 0xaaf5 },
	{ 0xab01, 0xab06 },
	{ 0xab09, 0xab0e },
	{ 0xab11, 0xab16 },
	{ 0xab20, 0xab26 },
	{ 0xab28, 0xab2e },
	{ 0xab30, 0xab5a },
	{ 0xab5c, 0xab69 },
	{ 0xab70, 0xabea },
	{ 0xac00, 0xd7a3 },
	{ 0xd7b0, 0xd7c6 },
	{ 0xd7cb, 0xd7fb },
	{ 0xf900, 0xfa6d },
	{ 0xfa70, 0xfad9 },
	{ 0xfb00, 0xfb06 },
	{ 0xfb13, 0xfb17 },
	{ 0xfb1d, 0xfb28 },
	{ 0xfb2a, 0xfb36 },
	{ 0xfb38, 0xfb3c },
	{ 0xfb3e, 0xfb3e },
	{ 0xfb40, 0xfb41 },
	{ 0xfb43, 0xfb44 },
	{ 0xfb46, 0xfbb1 },
	{ 0xfbd3, 0xfd3d },
	{ 0xfd50, 0xfd8f },
	{ 0xfd92, 0xfdc7 },
	{ 0xfdf0, 0xfdfb },
	{ 0xfe70, 0xfe74 },
	{ 0xfe76, 0xfefc },
	{ 0xff21, 0xff3a },
	{ 0xff41, 0xff5a },
	{ 0xff66, 0xffbe },
	{ 0xffc2, 0xffc7 },
	{ 0xffca, 0xffcf },
	{ 0xffd2, 0xffd7 },
	{ 0xffda, 0xffdc },
	{ 0x10000, 0x1000b },
	{ 0x1000d, 0x10026 },
	{ 0x10028, 0x1003a },
	{ 0x1003c, 0x1003d },
	{ 0x1003f, 0x1004d },
	{ 0x10050, 0x1005d },
	{ 0x10080, 0x100fa },
	{ 0x10140, 0x10174 },
	{ 0x10280, 0x1029c },
	{ 0x102a0, 0x102d0 },
	{ 0x10300, 0x1031f },
	{ 0x1032d, 0x1034a },
	{ 0x10350, 0x1037a },
	{ 0x10380, 0x1039d },
	{ 0x103a0, 0x103c3 },
	{ 0x103c8, 0x103cf },
	{ 0x103d1, 0x103d5 },
	{ 0x10400, 0x1049d },
	{ 0x104b0, 0x104d3 },
	{ 0x104d8, 0x104fb },
	{ 0x10500, 0x10527 },
	{ 0x10530, 0x10563 },
	{ 0x10570, 0x1057a },
	{ 0x1057c, 0x1058a },
	{ 0x1058c, 0x10592 },
	{ 0x10594, 0x10595 },
	{ 0x10597, 0x105a1 },
	{ 0x105a3, 0x105b1 },
	{ 0x105b3, 0x105b9 },
	{ 0x105bb, 0x105bc },
	{ 0x105c0, 0x105f3 },
	{ 0x10600, 0x10736 },
	{ 0x10740, 0x10755 },
	{ 0x10760, 0x10767 },
	{ 0x10780, 0x10785 },
	{ 0x10787, 0x107b0 },
	{ 0x107b2, 0x107ba },
	{ 0x10800, 0x10805 },
	{ 0x10808, 0x10808 },
	{ 0x1080a, 0x10835 },
	{ 0x10837, 0x10838 },
	{ 0x1083c, 0x1083c },
	{ 0x1083f, 0x10855 },
	{ 0x10860, 0x10876 },
	{ 0x10880, 0x1089e },
	{ 0x108e0, 0x108f2 },
	{ 0x108f4, 0x108f5 },
	{ 0x10900, 0x10915 },
	{ 0x10920, 0x10939 },
	{ 0x10940, 0x10959 },
	{ 0x10980, 0x109b7 },
	{ 0x109be, 0x109bf },
	{ 0x10a00, 0x10a03 },
	{ 0x10a05, 0x10a06 },
	{ 0x10a0c, 0x10a13 },
	{ 0x10a15, 0x10a17 },
	{ 0x10a19, 0x10a35 },
	{ 0x10a60, 0x10a7c },
	{ 0x10a80, 0x10a9c },
	{ 0x10ac0, 0x10ac7 },
	{ 0x10ac9, 0x10ae4 },
	{ 0x10b00, 0x10b35 },
	{ 0x10b40, 0x10b55 },
	{ 0x10b60, 0x10b72 },
	{ 0x10b80, 0x10b91 },
	{ 0x10c00, 0x10c48 },
	{ 0x10c80, 0x10cb2 },
	{ 0x10cc0, 0x10cf2 },
	{ 0x10d00, 0x10d27 },
	{ 0x10d4a, 0x10d65 },
	{ 0x10d69, 0x10d69 },
	{ 0x10d6f, 0x10d85 },
	{ 0x10e80, 0x10ea9 },
	{ 0x10eab, 0x10eac },
	{ 0x10eb0, 0x10eb1 },
	{ 0x10ec2, 0x10ec7 },
	{ 0x10efa, 0x10efc },
	{ 0x10f00, 0x10f1c },
	{ 0x10f27, 0x10f27 },
	{ 0x10f30, 0x10f45 },
	{ 0x10f70, 0x10f81 },
	{ 0x10fb0, 0x10fc4 },
	{ 0x10fe0, 0x10ff6 },
	{ 0x11000, 0x11045 },
	{ 0x11071, 0x11075 },
	{ 0x11080, 0x110b8 },
	{ 0x110c2, 0x110c2 },
	{ 0x110d0, 0x110e8 },
	{ 0x11100, 0x11132 },
	{ 0x11144, 0x11147 },
	{ 0x11150, 0x11172 },
	{ 0x11176, 0x11176 },
	{ 0x11180, 0x111bf },
	{ 0x111c1, 0x111c4 },
	{ 0x111ce, 0x111cf },
	{ 0x111da, 0x111da },
	{ 0x111dc, 0x111dc },
	{ 0x11200, 0x11211 },
	{ 0x11213, 0x11234 },
	{ 0x11237, 0x11237 },
	{ 0x1123e, 0x11241 },
	{ 0x11280, 0x11286 },
	{ 0x11288, 0x11288 },
	{ 0x1128a, 0x1128d },
	{ 0x1128f, 0x1129d },
	{ 0x1129f, 0x112a8 },
	{ 0x112b0, 0x112e8 },
	{ 0x11300, 0x11303 },
	{ 0x11305, 0x1130c },
	{ 0x1130f, 0x11310 },
	{ 0x11313, 0x11328 },
	{ 0x1132a, 0x11330 },
	{ 0x11332, 0x11333 },
	{ 0x11335, 0x11339 },
	{ 0x1133d, 0x11344 },
	{ 0x11347, 0x11348 },
	{ 0x1134b, 0x1134c },
	{ 0x11350, 0x11350 },
	{ 0x11357, 0x11357 },
	{ 0x1135d, 0x11363 },
	{ 0x11380, 0x11389 },
	{ 0x1138b, 0x1138b },
	{ 0x1138e, 0x1138e },
	{ 0x11390, 0x113b5 },
	{ 0x113b7, 0x113c0 },
	{ 0x113c2, 0x113c2 },
	{ 0x113c5, 0x113c5 },
	{ 0x113c7, 0x113ca },
	{ 0x113cc, 0x113cd },
	{ 0x113d1, 0x113d1 },
	{ 0x113d3, 0x113d3 },
	{ 0x11400, 0x11441 },
	{ 0x11443, 0x11445 },
	{ 0x11447, 0x1144a },
	{ 0x1145f, 0x11461 },
	{ 0x11480, 0x114c1 },
	{ 0x114c4, 0x114c5 },
	{ 0x114c7, 0x114c7 },
	{ 0x11580, 0x115b5 },
	{ 0x115b8, 0x115be },
	{ 0x115d8, 0x115dd },
	{ 0x11600, 0x1163e },
	{ 0x11640, 0x11640 },
	{ 0x11644, 0x11644 },
	{ 0x11680, 0x116b5 },
	{ 0x116b8, 0x116b8 },
	{ 0x11700, 0x1171a },
	{ 0x1171d, 0x1172a },
	{ 0x11740, 0x11746 },
	{ 0x11800, 0x11838 },
	{ 0x118a0, 0x118df },
	{ 0x118ff, 0x11906 },
	{ 0x11909, 0x11909 },
	{ 0x1190c, 0x11913 },
	{ 0x11915, 0x11916 },
	{ 0x11918, 0x11935 },
	{ 0x11937, 0x11938 },
	{ 0x1193b, 0x1193c },
	{ 0x1193f, 0x11942 },
	{ 0x119a0, 0x119a7 },
	{ 0x119aa, 0x119d7 },
	{ 0x119da, 0x119df },
	{ 0x119e1, 0x119e1 },
	{ 0x119e3, 0x119e4 },
	{ 0x11a00, 0x11a32 },
	{ 0x11a35, 0x11a3e },
	{ 0x11a50, 0x11a97 },
	{ 0x11a9d, 0x11a9d },
	{ 0x11ab0, 0x11af8 },
	{ 0x11b60, 0x11b67 },
	{ 0x11bc0, 0x11be0 },
	{ 0x11c00, 0x11c08 },
	{ 0x11c0a, 0x11c36 },
	{ 0x11c38, 0x11c3e },
	{ 0x11c40, 0x11c40 },
	{ 0x11c72, 0x11c8f },
	{ 0x11c92, 0x11ca7 },
	{ 0x11ca9, 0x11cb6 },
	{ 0x11d00, 0x11d06 },
	{ 0x11d08, 0x11d09 },
	{ 0x11d0b, 0x11d36 },
	{ 0x11d3a, 0x11d3a },
	{ 0x11d3c, 0x11d3d },
	{ 0x11d3f, 0x11d41 },
	{ 0x11d43, 0x11d43 },
	{ 0x11d46, 0x11d47 },
	{ 0x11d60, 0x11d65 },
	{ 0x11d67, 0x11d68 },
	{ 0x11d6a, 0x11d8e },
	{ 0x11d90, 0x11d91 },
	{ 0x11d93, 0x11d96 },
	{ 0x11d98, 0x11d98 },
	{ 0x11db0, 0x11ddb },
	{ 0x11ee0, 0x11ef6 },
	{ 0x11f00, 0x11f10 },
	{ 0x11f12, 0x11f3a },
	{ 0x11f3e, 0x11f40 },
	{ 0x11fb0, 0x11fb0 },
	{ 0x12000, 0x12399 },
	{ 0x12400, 0x1246e },
	{ 0x12480, 0x12543 },
	{ 0x12f90, 0x12ff0 },
	{ 0x13000, 0x1342f },
	{ 0x13441, 0x13446 },
	{ 0x13460, 0x143fa },
	{ 0x14400, 0x14646 },
	{ 0x16100, 0x1612e },
	{ 0x16800, 0x16a38 },
	{ 0x16a40, 0x16a5e },
	{ 0x16a70, 0x16abe },
	{ 0x16ad0, 0x16aed },
	{ 0x16b00, 0x16b2f },
	{ 0x16b40, 0x16b43 },
	{ 0x16b63, 0x16b77 },
	{ 0x16b7d, 0x16b8f },
	{ 0x16d40, 0x16d6c },
	{ 0x16e40, 0x16e7f },
	{ 0x16ea0, 0x16eb8 },
	{ 0x16ebb, 0x16ed3 },
	{ 0x16f00, 0x16f4a },
	{ 0x16f4f, 0x16f87 },
	{ 0x16f8f, 0x16f9f },
	{ 0x16fe0, 0x16fe1 },
	{ 0x16fe3, 0x16fe3 },
	{ 0x16ff0, 0x16ff6 },
	{ 0x17000, 0x18cd5 },
	{ 0x18cff, 0x18d1e },
	{ 0x18d80, 0x18df2 },
	{ 0x1aff0, 0x1aff3 },
	{ 0x1aff5, 0x1affb },
	{ 0x1affd, 0x1affe },
	{ 0x1b000, 0x1b122 },
	{ 0x1b132, 0x1b132 },
	{ 0x1b150, 0x1b152 },
	{ 0x1b155, 0x1b155 },
	{ 0x1b164, 0x1b167 },
	{ 0x1b170, 0x1b2fb },
	{ 0x1bc00, 0x1bc6a },
	{ 0x1bc70, 0x1bc7c },
	{ 0x1bc80, 0x1bc88 },
	{ 0x1bc90, 0x1bc99 },
	{ 0x1bc9e, 0x1bc9e },
	{ 0x1d400, 0x1d454 },
	{ 0x1d456, 0x1d49c },
	{ 0x1d49e, 0x1d49f },
	{ 0x1d4a2, 0x1d4a2 },
	{ 0x1d4a5, 0x1d4a6 },
	{ 0x1d4a9, 0x1d4ac },
	{ 0x1d4ae, 0x1d4b9 },
	{ 0x1d4bb, 0x1d4bb },
	{ 0x1d4bd, 0x1d4c3 },
	{ 0x1d4c5, 0x1d505 },
	{ 0x1d507, 0x1d50a },
	{ 0x1d50d, 0x1d514 },
	{ 0x1d516, 0x1d51c },
	{ 0x1d51e, 0x1d539 },
	{ 0x1d53b, 0x1d53e },
	{ 0x1d540, 0x1d544 },
	{ 0x1d546, 0x1d546 },
	{ 0x1d54a, 0x1d550 },
	{ 0x1d552, 0x1d6a5 },
	{ 0x1d6a8, 0x1d6c0 },
	{ 0x1d6c2, 0x1d6da },
	{ 0x1d6dc, 0x1d6fa },
	{ 0x1d6fc, 0x1d714 },
	{ 0x1d716, 0x1d734 },
	{ 0x1d736, 0x1d74e },
	{ 0x1d750, 0x1d76e },
	{ 0x1d770, 0x1d788 },
	{ 0x1d78a, 0x1d7a8 },
	{ 0x1d7aa, 0x1d7c2 },
	{ 0x1d7c4, 0x1d7cb },
	{ 0x1df00, 0x1df1e },
	{ 0x1df25, 0x1df2a },
	{ 0x1e000, 0x1e006 },
	{ 0x1e008, 0x1e018 },
	{ 0x1e01b, 0x1e021 },
	{ 0x1e023, 0x1e024 },
	{ 0x1e026, 0x1e02a },
	{ 0x1e030, 0x1e06d },
	{ 0x1e08f, 0x1e08f },
	{ 0x1e100, 0x1e12c },
	{ 0x1e137, 0x1e13d },
	{ 0x1e14e, 0x1e14e },
	{ 0x1e290, 0x1e2ad },
	{ 0x1e2c0, 0x1e2eb },
	{ 0x1e4d0, 0x1e4eb },
	{ 0x1e5d0, 0x1e5ed },
	{ 0x1e5f0, 0x1e5f0 },
	{ 0x1e6c0, 0x1e6de },
	{ 0x1e6e0, 0x1e6f5 },
	{ 0x1e6fe, 0x1e6ff },
	{ 0x1e7e0, 0x1e7e6 },
	{ 0x1e7e8, 0x1e7eb },
	{ 0x1e7ed, 0x1e7ee },
	{ 0x1e7f0, 0x1e7fe },
	{ 0x1e800, 0x1e8c4 },
	{ 0x1e900, 0x1e943 },
	{ 0x1e947, 0x1e947 },
	{ 0x1e94b, 0x1e94b },
	{ 0x1ee00, 0x1ee03 },
	{ 0x1ee05, 0x1ee1f },
	{ 0x1ee21, 0x1ee22 },
	{ 0x1ee24, 0x1ee24 },
	{ 0x1ee27, 0x1ee27 },
	{ 0x1ee29, 0x1ee32 },
	{ 0x1ee34, 0x1ee37 },
	{ 0x1ee39, 0x1ee39 },
	{ 0x1ee3b, 0x1ee3b },
	{ 0x1ee42, 0x1ee42 },
	{ 0x1ee47, 0x1ee47 },
	{ 0x1ee49, 0x1ee49 },
	{ 0x1ee4b, 0x1ee4b },
	{ 0x1ee4d, 0x1ee4f },
	{ 0x1ee51, 0x1ee52 },
	{ 0x1ee54, 0x1ee54 },
	{ 0x1ee57, 0x1ee57 },
	{ 0x1ee59, 0x1ee59 },
	{ 0x1ee5b, 0x1ee5b },
	{ 0x1ee5d, 0x1ee5d },
	{ 0x1ee5f, 0x1ee5f },
	{ 0x1ee61, 0x1ee62 },
	{ 0x1ee64, 0x1ee64 },
	{ 0x1ee67, 0x1ee6a },
	{ 0x1ee6c, 0x1ee72 },
	{ 0x1ee74, 0x1ee77 },
	{ 0x1ee79, 0x1ee7c },
	{ 0x1ee7e, 0x1ee7e },
	{ 0x1ee80, 0x1ee89 },
	{ 0x1ee8b, 0x1ee9b },
	{ 0x1eea1, 0x1eea3 },
	{ 0x1eea5, 0x1eea9 },
	{ 0x1eeab, 0x1eebb },
	{ 0x1f130, 0x1f149 },
	{ 0x1f150, 0x1f169 },
	{ 0x1f170, 0x1f189 },
	{ 0x20000, 0x2a6df },
	{ 0x2a700, 0x2b81d },
	{ 0x2b820, 0x2cead },
	{ 0x2ceb0, 0x2ebe0 },
	{ 0x2ebf0, 0x2ee5d },
	{ 0x2f800, 0x2fa1d },
	{ 0x30000, 0x3134a },
	{ 0x31350, 0x33479 },
};

extern "C"
{
#include <thirdparty/misc/smaz.h>
}

using CompressedString = Pair<Pair<int, int>, CharString>;

void _check_for_incompatibility(const String& p_msgctxt, const String& p_msgid)
{
	// Gettext PO and MO files use an empty untranslated string without context
	// to store metadata.
	if (p_msgctxt.is_empty() && p_msgid.is_empty()) {
		WARN_PRINT("Both context and the untranslated string are empty. This may cause issues with "
				   "the translation system and external tools.");
	}

	// The EOT character (0x04) is used as a separator between context and
	// untranslated string in the MO file format. This convention is also used
	// by `get_message_list()`.
	//
	// It's unusual to have this character in the context or untranslated
	// string. But it doesn't do any harm as long as you are aware of this when
	// using the relevant APIs and tools.
	if (p_msgctxt.contains_char(0x04)) {
		WARN_PRINT(vformat("Found EOT character (0x04) within context '%s'. This may cause issues "
						   "with the translation system and external tools.",
			p_msgctxt));
	}
	if (p_msgid.contains_char(0x04)) {
		WARN_PRINT(vformat("Found EOT character (0x04) within untranslated string '%s'. This may "
						   "cause issues with the translation system and external tools.",
			p_msgid));
	}
}

bool Translation::generate(const Ref<Translation>& p_from)
{
	// This method compresses a Translation instance.
	// Right now, it doesn't handle context or plurals.
#ifdef TOOLS_ENABLED
	ERR_FAIL_COND_V(p_from.is_null(), false);

	List<String> keys;
	{
		List<String> raw_keys;
		p_from->get_message_list(&raw_keys);

		for (const String& key : raw_keys) {
			const String key_str = key;
			int p = key_str.find_char(0x04);
			if (p == -1) {
				keys.push_back(key);
			}
			else {
				const String& msgctxt = key_str.substr(0, p);
				const String& msgid = key_str.substr(p + 1);
				WARN_PRINT(vformat("Optimized translation does not support context, ignoring "
								   "message '%s' with context '%s'.",
					msgid, msgctxt));
			}
		}
	}

	int size = Math::larger_prime(keys.size());

	Vector<Vector<Pair<int, CharString>>> buckets;
	Vector<HashMap<uint32_t, int>> table;
	Vector<uint32_t> hfunc_table;
	Vector<CompressedString> compressed;

	table.resize(size);
	hfunc_table.resize(size);
	buckets.resize(size);
	compressed.resize(keys.size());

	int idx = 0;
	int total_compression_size = 0;

	for (const String& E : keys) {
		// hash string
		CharString cs = E.utf8();
		uint32_t h = hash(0, cs.get_data());
		Pair<int, CharString> p;
		p.first = idx;
		p.second = cs;
		buckets.write[h % size].push_back(p);

		// compress string
		CharString src_s = p_from->get_message(E).utf8();
		CompressedString ps;
		ps.first.first = src_s.size();
		ps.first.second = total_compression_size;

		if (ps.first.first != 0) {
			CharString dst_s;
			dst_s.resize_uninitialized(src_s.size());
			int ret = smaz_compress(src_s.get_data(), src_s.size(), dst_s.ptrw(), src_s.size());
			if (ret >= src_s.size()) {
				// if compressed is larger than original, just use original
				ps.first.first = src_s.size();
				ps.second = src_s;
			}
			else {
				dst_s.resize_uninitialized(ret);
				ps.second = dst_s;
			}
		}
		else {
			ps.first.first = 1;
			ps.second.resize_uninitialized(1);
			ps.second[0] = 0;
		}

		compressed.write[idx] = ps;
		total_compression_size += ps.second.size();
		idx++;
	}

	int bucket_table_size = 0;

	for (int i = 0; i < size; i++) {
		const Vector<Pair<int, CharString>>& b = buckets[i];
		HashMap<uint32_t, int>& t = table.write[i];

		if (b.is_empty()) {
			continue;
		}

		int d = 1;
		int item = 0;

		while (item < b.size()) {
			uint32_t slot = hash(d, b[item].second.get_data());
			if (t.has(slot)) {
				item = 0;
				d++;
				t.clear();
			}
			else {
				t[slot] = b[item].first;
				item++;
			}
		}

		hfunc_table.write[i] = d;
		bucket_table_size += 2 + b.size() * 4;
	}

	ERR_FAIL_COND_V(bucket_table_size == 0, false);

	String from_locale = p_from->get_locale();

	hash_table.resize(size);
	bucket_table.resize(bucket_table_size);

	int* htwb = hash_table.ptrw();
	int* btwb = bucket_table.ptrw();

	uint32_t* htw = (uint32_t*)&htwb[0];
	uint32_t* btw = (uint32_t*)&btwb[0];

	int btindex = 0;

	for (int i = 0; i < size; i++) {
		const HashMap<uint32_t, int>& t = table[i];
		if (t.is_empty()) {
			htw[i] = 0xFFFFFFFF; // nothing
			continue;
		}

		htw[i] = btindex;
		btw[btindex++] = t.size();
		btw[btindex++] = hfunc_table[i];

		for (const KeyValue<uint32_t, int>& E : t) {
			btw[btindex++] = E.key;
			btw[btindex++] = compressed[E.value].first.second;
			btw[btindex++] = compressed[E.value].second.size();
			btw[btindex++] = compressed[E.value].first.first;
		}
	}

	strings.resize(total_compression_size);
	uint8_t* cw = strings.ptrw();

	for (int i = 0; i < compressed.size(); i++) {
		memcpy(&cw[compressed[i].first.second], compressed[i].second.get_data(),
			compressed[i].second.size());
	}

	ERR_FAIL_COND_V(btindex != bucket_table_size, false);
	translation_map.clear();
	set_locale(from_locale);

	return true;
#else
	return false;
#endif
}

Vector<String> Translation::_get_message_list() const
{
	if (bucket_table.size() > 0) {
		WARN_PRINT_ONCE("Optimized translation does not store the message texts to be translated.");
		return {};
	}

	List<String> msgstrs;
	get_message_list(&msgstrs);

	Vector<String> keys;
	keys.resize(msgstrs.size());
	int idx = 0;
	for (const String& msgstr : msgstrs) {
		keys.write[idx++] = msgstr;
	}
	return keys;
}

Vector<String> Translation::get_translated_message_list() const
{
	if (bucket_table.size() > 0) {
		Vector<String> msgs;

		const int* htr = hash_table.ptr();
		const uint32_t* htptr = (const uint32_t*)&htr[0];
		const int* btr = bucket_table.ptr();
		const uint32_t* btptr = (const uint32_t*)&btr[0];
		const uint8_t* sr = strings.ptr();
		const char* sptr = (const char*)&sr[0];

		for (int i = 0; i < hash_table.size(); i++) {
			uint32_t p = htptr[i];
			if (p != 0xFFFFFFFF) {
				const Bucket& bucket = *(const Bucket*)&btptr[p];
				for (int j = 0; j < bucket.size; j++) {
					if (bucket.elem[j][2] == bucket.elem[j][3]) {
						String rstr = String::utf8(
							&sptr[bucket.elem[j][1]], bucket.elem[j][3]);
						msgs.push_back(rstr);
					}
					else {
						CharString uncomp;
						uncomp.resize_uninitialized(bucket.elem[j][3] + 1);
						smaz_decompress(&sptr[bucket.elem[j][1]], bucket.elem[j][2],
							uncomp.ptrw(), bucket.elem[j][3]);
						String rstr = String::utf8(uncomp.get_data());
						msgs.push_back(rstr);
					}
				}
			}
		}
		return msgs;
	}

	Vector<String> msgstrs;
	for (const KeyValue<MessageKey, Vector<String>>& E : translation_map) {
		for (const String& msgstr : E.value) {
			msgstrs.push_back(msgstr);
		}
	}
	return msgstrs;
}

void Translation::set_locale(const String& p_locale)
{
	locale = TranslationServer::standardize_locale(p_locale);

	if (plural_rules_cache && plural_rules_override.is_empty()) {
		memdelete(plural_rules_cache);
		plural_rules_cache = nullptr;
	}
}

void Translation::add_message(
	const String& p_src_text, const String& p_xlated_text, const String& p_context)
{
	_check_for_incompatibility(p_context, p_src_text);
	translation_map[{p_context, p_src_text}] = {p_xlated_text};
}

void Translation::add_plural_message(const String& p_src_text,
	const Vector<String>& p_plural_xlated_texts, const String& p_context)
{
	ERR_FAIL_COND_MSG(p_plural_xlated_texts.is_empty(),
		"Parameter vector p_plural_xlated_texts passed in is empty.");

	Vector<String> msgstrs;
	msgstrs.resize(p_plural_xlated_texts.size());
	for (int i = 0; i < p_plural_xlated_texts.size(); i++) {
		msgstrs.write[i] = p_plural_xlated_texts[i];
	}

	_check_for_incompatibility(p_context, p_src_text);
	translation_map[{p_context, p_src_text}] = msgstrs;
}

String Translation::get_message(const String& p_src_text, const String& p_context) const
{
	if (bucket_table.size() > 0) {
		// p_context passed in is ignored in compressed mode.
		int htsize = hash_table.size();

		if (htsize == 0) {
			return String();
		}

		CharString str = p_src_text.utf8();
		uint32_t h = hash(0, str.get_data());

		const int* htr = hash_table.ptr();
		const uint32_t* htptr = (const uint32_t*)&htr[0];
		const int* btr = bucket_table.ptr();
		const uint32_t* btptr = (const uint32_t*)&btr[0];
		const uint8_t* sr = strings.ptr();
		const char* sptr = (const char*)&sr[0];

		uint32_t p = htptr[h % htsize];

		if (p == 0xFFFFFFFF) {
			return String(); // nothing
		}

		const Bucket& bucket = *(const Bucket*)&btptr[p];

		h = hash(bucket.func, str.get_data());

		int idx = -1;

		for (int i = 0; i < bucket.size; i++) {
			if (bucket.elem[i][0] == h) {
				idx = i;
				break;
			}
		}

		if (idx == -1) {
			return String();
		}

		if (bucket.elem[idx][2] == bucket.elem[idx][3]) {
			return String::utf8(&sptr[bucket.elem[idx][1]], bucket.elem[idx][3]);
		}
		else {
			CharString uncomp;
			uncomp.resize_uninitialized(bucket.elem[idx][3] + 1);
			smaz_decompress(&sptr[bucket.elem[idx][1]], bucket.elem[idx][2],
				uncomp.ptrw(), bucket.elem[idx][3]);
			return String::utf8(uncomp.get_data());
		}
	}

	const Vector<String>* msgstrs = translation_map.getptr({p_context, p_src_text});
	if (msgstrs == nullptr) {
		return String();
	}

	DEV_ASSERT(!msgstrs->is_empty()); // Should be prevented when adding messages.
	return msgstrs->get(0);
}

String Translation::get_plural_message(const String& p_src_text,
	const String& p_plural_text, int p_n, const String& p_context) const
{
	if (bucket_table.size() > 0) {
		// The use of plurals translation is not yet supported in compressed mode.
		return get_message(p_src_text, p_context);
	}

	ERR_FAIL_COND_V_MSG(p_n < 0, String(),
		"N passed into translation to get a plural message should not be negative. For negative "
		"numbers, use singular translation please. Search \"gettext PO Plural Forms\" online for "
		"details on translating negative numbers.");

	const Vector<String>* msgstrs = translation_map.getptr({p_context, p_src_text});
	if (msgstrs == nullptr) {
		return String();
	}

	const int index = _get_plural_rules()->evaluate(p_n);
	ERR_FAIL_INDEX_V_MSG(index, msgstrs->size(), String(),
		"Plural index returned or number of plural translations is not valid.");
	return msgstrs->get(index);
}

void Translation::erase_message(const String& p_src_text, const String& p_context)
{
	translation_map.erase({p_context, p_src_text});
}

void Translation::get_message_list(List<String>* r_messages) const
{
	if (bucket_table.size() > 0) {
		WARN_PRINT_ONCE("Optimized translation does not store the message texts to be translated.");
		return;
	}

	for (const KeyValue<MessageKey, Vector<String>>& E : translation_map) {
		if (E.key.first.is_empty()) {
			r_messages->push_back(E.key.second);
		}
		else {
			// Separated by the EOT character. Compatible with the MO file format.
			r_messages->push_back(vformat("%s\x04%s", E.key.first, E.key.second));
		}
	}
}

int Translation::get_message_count() const
{
	if (bucket_table.size() > 0) {
		WARN_PRINT_ONCE("Optimized translation does not store the message texts to be translated.");
		return 0;
	}

	return translation_map.size();
}

PluralRules* Translation::_get_plural_rules() const
{
	if (plural_rules_cache) {
		return plural_rules_cache;
	}

	if (!plural_rules_override.is_empty()) {
		plural_rules_cache = PluralRules::parse(plural_rules_override);
	}

	if (!plural_rules_cache) {
		// Locale's default plural rules.
		const String& default_rule = TranslationServer::get_plural_rules(locale);
		if (!default_rule.is_empty()) {
			plural_rules_cache = PluralRules::parse(default_rule);
		}

		// Use English plural rules as a fallback.
		if (!plural_rules_cache) {
			plural_rules_cache = PluralRules::parse("nplurals=2; plural=(n != 1);");
		}
	}

	DEV_ASSERT(plural_rules_cache != nullptr);
	return plural_rules_cache;
}

void Translation::set_plural_rules_override(const String& p_rules)
{
	plural_rules_override = p_rules;
	if (plural_rules_cache) {
		memdelete(plural_rules_cache);
		plural_rules_cache = nullptr;
	}
}

String Translation::get_plural_rules_override() const { return plural_rules_override; }

int Translation::get_nplurals() const { return _get_plural_rules()->get_nplurals(); }

Translation::~Translation()
{
	if (plural_rules_cache) {
		memdelete(plural_rules_cache);
		plural_rules_cache = nullptr;
	}
}

// plural_rules.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

PluralRules::PluralRules(int p_nplurals, const String& p_plural)
	: nplurals(p_nplurals), plural(p_plural)
{
}

int PluralRules::evaluate(int p_n) const { return 0; }

PluralRules* PluralRules::parse(const String& p_rules)
{
	// `p_rules` should be in the format "nplurals=<N>; plural=<Expression>;".

	const int nplurals_eq = p_rules.find_char('=');
	ERR_FAIL_COND_V_MSG(nplurals_eq == -1, nullptr,
		"Invalid plural rules format. Missing equal sign for `nplurals`.");

	const int nplurals_semi_col = p_rules.find_char(';', nplurals_eq);
	ERR_FAIL_COND_V_MSG(nplurals_semi_col == -1, nullptr,
		"Invalid plural rules format. Missing semicolon for `nplurals`.");

	const String nplurals_str =
		p_rules.substr(nplurals_eq + 1, nplurals_semi_col - (nplurals_eq + 1)).strip_edges();
	ERR_FAIL_COND_V_MSG(!nplurals_str.is_valid_int(), nullptr,
		"Invalid plural rules format. `nplurals` should be an integer.");

	const int nplurals = nplurals_str.to_int();
	ERR_FAIL_COND_V_MSG(
		nplurals < 1, nullptr, "Invalid plural rules format. `nplurals` should be at least 1.");

	const int expression_eq = p_rules.find_char('=', nplurals_semi_col + 1);
	ERR_FAIL_COND_V_MSG(expression_eq == -1, nullptr,
		"Invalid plural rules format. Missing equal sign for `plural`.");

	int expression_end = p_rules.rfind_char(';');
	if (expression_end == -1) {
		WARN_PRINT("Invalid plural rules format. Missing semicolon at the end of `plural` "
				   "expression. Assuming ends at the end of the string.");
		expression_end = p_rules.length();
	}

	const int expression_start = expression_eq + 1;
	ERR_FAIL_COND_V_MSG(expression_end <= expression_start, nullptr,
		"Invalid plural rules format. `plural` expression is empty.");

	const String& plural =
		p_rules.substr(expression_start, expression_end - expression_start).strip_edges();
	return memnew(PluralRules(nplurals, plural));
}

// translation_domain.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

using _character_accent_pair = Pair<char32_t, const char32_t*>;

static _character_accent_pair _character_to_accented[] = {
	{'A', U"Å"},
	{'B', U"ß"},
	{'C', U"Ç"},
	{'D', U"Ð"},
	{'E', U"É"},
	{'F', U"F́"},
	{'G', U"Ĝ"},
	{'H', U"Ĥ"},
	{'I', U"Ĩ"},
	{'J', U"Ĵ"},
	{'K', U"ĸ"},
	{'L', U"Ł"},
	{'M', U"Ḿ"},
	{'N', U"й"},
	{'O', U"Ö"},
	{'P', U"Ṕ"},
	{'Q', U"Q́"},
	{'R', U"Ř"},
	{'S', U"Ŝ"},
	{'T', U"Ŧ"},
	{'U', U"Ũ"},
	{'V', U"Ṽ"},
	{'W', U"Ŵ"},
	{'X', U"X́"},
	{'Y', U"Ÿ"},
	{'Z', U"Ž"},
	{'a', U"á"},
	{'b', U"ḅ"},
	{'c', U"ć"},
	{'d', U"d́"},
	{'e', U"é"},
	{'f', U"f́"},
	{'g', U"ǵ"},
	{'h', U"h̀"},
	{'i', U"í"},
	{'j', U"ǰ"},
	{'k', U"ḱ"},
	{'l', U"ł"},
	{'m', U"m̀"},
	{'n', U"ή"},
	{'o', U"ô"},
	{'p', U"ṕ"},
	{'q', U"q́"},
	{'r', U"ŕ"},
	{'s', U"š"},
	{'t', U"ŧ"},
	{'u', U"ü"},
	{'v', U"ṽ"},
	{'w', U"ŵ"},
	{'x', U"x́"},
	{'y', U"ý"},
	{'z', U"ź"},
};

String TranslationDomain::_get_override_string(const String& p_message) const
{
	String res;
	for (int i = 0; i < p_message.length(); i++) {
		if (pseudoloc_skip_placeholders_enabled && _is_placeholder(p_message, i)) {
			res += p_message[i];
			res += p_message[i + 1];
			i++;
			continue;
		}
		res += '*';
	}
	return res;
}

String TranslationDomain::_double_vowels(const String& p_message) const
{
	String res;
	for (int i = 0; i < p_message.length(); i++) {
		if (pseudoloc_skip_placeholders_enabled && _is_placeholder(p_message, i)) {
			res += p_message[i];
			res += p_message[i + 1];
			i++;
			continue;
		}
		res += p_message[i];
		if (p_message[i] == 'a' || p_message[i] == 'e' || p_message[i] == 'i' ||
			p_message[i] == 'o' || p_message[i] == 'u' || p_message[i] == 'A' ||
			p_message[i] == 'E' || p_message[i] == 'I' || p_message[i] == 'O' ||
			p_message[i] == 'U') {
			res += p_message[i];
		}
	}
	return res;
}

String TranslationDomain::_replace_with_accented_string(const String& p_message) const
{
	String res;
	for (int i = 0; i < p_message.length(); i++) {
		if (pseudoloc_skip_placeholders_enabled && _is_placeholder(p_message, i)) {
			res += p_message[i];
			res += p_message[i + 1];
			i++;
			continue;
		}
		const char32_t* accented = _get_accented_version(p_message[i]);
		if (accented) {
			res += accented;
		}
		else {
			res += p_message[i];
		}
	}
	return res;
}

String TranslationDomain::_wrap_with_fakebidi_characters(const String& p_message) const
{
	String res;
	char32_t fakebidiprefix = U'\u202e';
	char32_t fakebidisuffix = U'\u202c';
	res += fakebidiprefix;
	// The fake bidi unicode gets popped at every newline so pushing it back at every newline.
	for (int i = 0; i < p_message.length(); i++) {
		if (p_message[i] == '\n') {
			res += fakebidisuffix;
			res += p_message[i];
			res += fakebidiprefix;
		}
		else if (pseudoloc_skip_placeholders_enabled && _is_placeholder(p_message, i)) {
			res += fakebidisuffix;
			res += p_message[i];
			res += p_message[i + 1];
			res += fakebidiprefix;
			i++;
		}
		else {
			res += p_message[i];
		}
	}
	res += fakebidisuffix;
	return res;
}

String TranslationDomain::_add_padding(const String& p_message, int p_length) const
{
	String underscores = String("_").repeat(p_length * pseudoloc_expansion_ratio / 2);
	String prefix = pseudoloc_prefix + underscores;
	String suffix = underscores + pseudoloc_suffix;

	return prefix + p_message + suffix;
}

const char32_t* TranslationDomain::_get_accented_version(char32_t p_character) const
{
	if (!is_ascii_alphabet_char(p_character)) {
		return nullptr;
	}

	for (unsigned int i = 0; i < std_size(_character_to_accented); i++) {
		if (_character_to_accented[i].first == p_character) {
			return _character_to_accented[i].second;
		}
	}

	return nullptr;
}

bool TranslationDomain::_is_placeholder(const String& p_message, int p_index) const
{
	return p_index < p_message.length() - 1 && p_message[p_index] == '%' &&
		   (p_message[p_index + 1] == 's' || p_message[p_index + 1] == 'c' ||
			   p_message[p_index + 1] == 'd' || p_message[p_index + 1] == 'o' ||
			   p_message[p_index + 1] == 'x' || p_message[p_index + 1] == 'X' ||
			   p_message[p_index + 1] == 'f');
}

String TranslationDomain::get_message_from_translations(
	const String& p_locale, const String& p_message, const String& p_context) const
{
	String res;
	int best_score = 0;

	for (const Ref<Translation>& E : translations) {
		int score = TranslationServer::compare_locales(p_locale, E->get_locale());
		if (score > 0 && score >= best_score) {
			const String r = E->get_message(p_message, p_context);
			if (r.is_empty()) {
				continue;
			}
			res = r;
			best_score = score;
			if (score == 10) {
				break; // Exact match, skip the rest.
			}
		}
	}

	return res;
}

String TranslationDomain::get_message_from_translations(const String& p_locale,
	const String& p_message, const String& p_message_plural, int p_n,
	const String& p_context) const
{
	String res;
	int best_score = 0;

	for (const Ref<Translation>& E : translations) {
		int score = TranslationServer::compare_locales(p_locale, E->get_locale());
		if (score > 0 && score >= best_score) {
			const String r = E->get_plural_message(p_message, p_message_plural, p_n, p_context);
			if (r.is_empty()) {
				continue;
			}
			res = r;
			best_score = score;
			if (score == 10) {
				break; // Exact match, skip the rest.
			}
		}
	}

	return res;
}

PackedStringArray TranslationDomain::get_loaded_locales() const
{
	PackedStringArray locales;
	for (const Ref<Translation>& E : translations) {
		const String& locale = E->get_locale();
		if (!locales.has(locale)) {
			locales.push_back(locale);
		}
	}
	return locales;
}

#ifndef DISABLE_DEPRECATED
Ref<Translation> TranslationDomain::get_translation_object(const String& p_locale) const
{
	Ref<Translation> res;
	int best_score = 0;

	for (const Ref<Translation>& E : translations) {
		int score = TranslationServer::compare_locales(p_locale, E->get_locale());
		if (score > 0 && score >= best_score) {
			res = E;
			best_score = score;
			if (score == 10) {
				break; // Exact match, skip the rest.
			}
		}
	}
	return res;
}
#endif

void TranslationDomain::add_translation(const Ref<Translation>& p_translation)
{
	ERR_FAIL_COND_MSG(p_translation.is_null(), "Invalid translation provided.");
	translations.insert(p_translation);
}

void TranslationDomain::remove_translation(const Ref<Translation>& p_translation)
{
	translations.erase(p_translation);
}

void TranslationDomain::clear() { translations.clear(); }

const HashSet<Ref<Translation>> TranslationDomain::get_translations() const
{
	return HashSet<Ref<Translation>>(translations);
}

HashSet<Ref<Translation>> TranslationDomain::find_translations(
	const String& p_locale, bool p_exact) const
{
	HashSet<Ref<Translation>> res;
	if (p_exact) {
		for (const Ref<Translation>& E : translations) {
			if (E->get_locale() == p_locale) {
				res.insert(E);
			}
		}
	}
	else {
		for (const Ref<Translation>& E : translations) {
			if (TranslationServer::compare_locales(p_locale, E->get_locale()) >
				0) {
				res.insert(E);
			}
		}
	}
	return res;
}

bool TranslationDomain::has_translation(const Ref<Translation>& p_translation) const
{
	return translations.has(p_translation);
}

bool TranslationDomain::has_translation_for_locale(const String& p_locale, bool p_exact) const
{
	if (p_exact) {
		for (const Ref<Translation>& E : translations) {
			if (E->get_locale() == p_locale) {
				return true;
			}
		}
	}
	else {
		for (const Ref<Translation>& E : translations) {
			if (TranslationServer::compare_locales(p_locale, E->get_locale()) >
				0) {
				return true;
			}
		}
	}
	return false;
}

String TranslationDomain::translate(
	const String& p_message, const String& p_context) const
{
	if (!enabled) {
		return p_message;
	}

	const String& locale = locale_override.is_empty()
							   ? TranslationServer::get_locale()
							   : locale_override;
	String res = get_message_from_translations(locale, p_message, p_context);

	const bool& allow_fallback = TranslationServer::is_fallback_allowed();
	const String& fallback = TranslationServer::get_fallback_locale();
	if (res.is_empty() && allow_fallback && fallback.length() >= 2) {
		res = get_message_from_translations(fallback, p_message, p_context);
	}

	if (res.is_empty()) {
		return pseudoloc_enabled ? pseudolocalize(p_message) : p_message;
	}
	return pseudoloc_enabled ? pseudolocalize(res) : res;
}

String TranslationDomain::translate_plural(const String& p_message,
	const String& p_message_plural, int p_n, const String& p_context) const
{
	if (!enabled) {
		return p_n == 1 ? p_message : p_message_plural;
	}

	const String& locale = locale_override.is_empty()
							   ? TranslationServer::get_locale()
							   : locale_override;
	String res =
		get_message_from_translations(locale, p_message, p_message_plural, p_n, p_context);

	const bool& allow_fallback = TranslationServer::is_fallback_allowed();
	const String& fallback = TranslationServer::get_fallback_locale();
	if (res.is_empty() && allow_fallback && fallback.length() >= 2) {
		res = get_message_from_translations(fallback, p_message, p_message_plural, p_n, p_context);
	}

	if (res.is_empty()) {
		if (p_n == 1) {
			return p_message;
		}
		return p_message_plural;
	}
	return res;
}

String TranslationDomain::get_locale_override() const { return locale_override; }

void TranslationDomain::set_locale_override(const String& p_locale)
{
	locale_override = p_locale.is_empty()
						  ? p_locale
						  : TranslationServer::standardize_locale(p_locale);
}

bool TranslationDomain::is_enabled() const { return enabled; }

void TranslationDomain::set_enabled(bool p_enabled) { enabled = p_enabled; }

bool TranslationDomain::is_pseudolocalization_enabled() const { return pseudoloc_enabled; }

void TranslationDomain::set_pseudolocalization_enabled(bool p_enabled)
{
	pseudoloc_enabled = p_enabled;
}

bool TranslationDomain::is_pseudolocalization_accents_enabled() const
{
	return pseudoloc_accents_enabled;
}

void TranslationDomain::set_pseudolocalization_accents_enabled(bool p_enabled)
{
	pseudoloc_accents_enabled = p_enabled;
}

bool TranslationDomain::is_pseudolocalization_double_vowels_enabled() const
{
	return pseudoloc_double_vowels_enabled;
}

void TranslationDomain::set_pseudolocalization_double_vowels_enabled(bool p_enabled)
{
	pseudoloc_double_vowels_enabled = p_enabled;
}

bool TranslationDomain::is_pseudolocalization_fake_bidi_enabled() const
{
	return pseudoloc_fake_bidi_enabled;
}

void TranslationDomain::set_pseudolocalization_fake_bidi_enabled(bool p_enabled)
{
	pseudoloc_fake_bidi_enabled = p_enabled;
}

bool TranslationDomain::is_pseudolocalization_override_enabled() const
{
	return pseudoloc_override_enabled;
}

void TranslationDomain::set_pseudolocalization_override_enabled(bool p_enabled)
{
	pseudoloc_override_enabled = p_enabled;
}

bool TranslationDomain::is_pseudolocalization_skip_placeholders_enabled() const
{
	return pseudoloc_skip_placeholders_enabled;
}

void TranslationDomain::set_pseudolocalization_skip_placeholders_enabled(bool p_enabled)
{
	pseudoloc_skip_placeholders_enabled = p_enabled;
}

float TranslationDomain::get_pseudolocalization_expansion_ratio() const
{
	return pseudoloc_expansion_ratio;
}

void TranslationDomain::set_pseudolocalization_expansion_ratio(float p_ratio)
{
	pseudoloc_expansion_ratio = p_ratio;
}

String TranslationDomain::get_pseudolocalization_prefix() const
{
	return pseudoloc_prefix;
}

void TranslationDomain::set_pseudolocalization_prefix(const String& p_prefix)
{
	pseudoloc_prefix = p_prefix;
}

String TranslationDomain::get_pseudolocalization_suffix() const
{
	return pseudoloc_suffix;
}

void TranslationDomain::set_pseudolocalization_suffix(const String& p_suffix)
{
	pseudoloc_suffix = p_suffix;
}

String TranslationDomain::pseudolocalize(const String& p_message) const
{
	if (p_message.is_empty()) {
		return p_message;
	}

	String message = p_message;
	int length = message.length();
	if (pseudoloc_override_enabled) {
		message = _get_override_string(message);
	}

	if (pseudoloc_double_vowels_enabled) {
		message = _double_vowels(message);
	}

	if (pseudoloc_accents_enabled) {
		message = _replace_with_accented_string(message);
	}

	if (pseudoloc_fake_bidi_enabled) {
		message = _wrap_with_fakebidi_characters(message);
	}

	return _add_padding(message, length);
}

// translation_server.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

// Windows has some weird locale identifiers which do not honor the ISO 639-1
// standardized nomenclature. Whenever those don't conflict with existing ISO
// identifiers, we override them.
//
// Reference:
// - https://msdn.microsoft.com/en-us/library/windows/desktop/ms693062(v=vs.85).aspx

static const char *locale_renames[][2] = {
	{ "in", "id" }, //  Indonesian
	{ "iw", "he" }, //  Hebrew
	{ "no", "nb" }, //  Norwegian Bokmål
	{ "C", "en" }, // Locale is not set, fallback to English.
	{ nullptr, nullptr }
};

// Additional script information to preferred scripts.
// Language code, script code, default country, supported countries.
// Reference:
// - https://lh.2xlibre.net/locales/
// - https://www.localeplanet.com/icu/index.html
// - https://docs.microsoft.com/en-us/openspecs/windows_protocols/ms-lcid/70feba9f-294e-491e-b6eb-56532684c37f

static const char *locale_scripts[][4] = {
	{ "az", "Latn", "", "AZ" },
	{ "az", "Arab", "", "IR" },
	{ "bs", "Latn", "", "BA" },
	{ "ff", "Latn", "", "BF,CM,GH,GM,GN,GW,LR,MR,NE,NG,SL,SN" },
	{ "pa", "Arab", "PK", "PK" },
	{ "pa", "Guru", "IN", "IN" },
	{ "sd", "Arab", "PK", "PK" },
	{ "sd", "Deva", "IN", "IN" },
	{ "shi", "Tfng", "", "MA" },
	{ "sr", "Cyrl", "", "BA,RS,XK" },
	{ "sr", "Latn", "", "ME" },
	{ "uz", "Latn", "", "UZ" },
	{ "uz", "Arab", "AF", "AF" },
	{ "vai", "Vaii", "", "LR" },
	{ "yue", "Hans", "CN", "CN" },
	{ "yue", "Hant", "HK", "HK" },
	{ "zh", "Hans", "CN", "CN,SG" },
	{ "zh", "Hant", "TW", "HK,MO,TW" },
	{ nullptr, nullptr, nullptr, nullptr }
};

// Additional mapping for outdated, temporary or exceptionally reserved country codes.
// Reference:
// - https://en.wikipedia.org/wiki/ISO_3166-1_alpha-2
// - https://www.iso.org/obp/ui/#search/code/

static const char *country_renames[][2] = {
	{ "BU", "MM" }, // Burma, name changed to Myanmar.
	{ "KV", "XK" }, // Kosovo (temporary FIPS code to European Commission code), no official ISO code assigned.
	{ "TP", "TL" }, // East Timor, name changed to Timor-Leste.
	{ "UK", "GB" }, // United Kingdom, exceptionally reserved code.
	{ nullptr, nullptr }
};

// Country code, country name.
// Reference:
// - https://en.wikipedia.org/wiki/ISO_3166-1_alpha-2
// - https://www.iso.org/obp/ui/#search/code/

static const char *country_names[][2] = {
	{ "AC", "Ascension Island" }, // Exceptionally reserved.
	{ "AD", "Andorra" },
	{ "AE", "United Arab Emirates" },
	{ "AF", "Afghanistan" },
	{ "AG", "Antigua and Barbuda" },
	{ "AI", "Anguilla" },
	{ "AL", "Albania" },
	{ "AM", "Armenia" },
	{ "AN", "Netherlands Antilles" }, // Transitionally reserved, divided into BQ, CW and SX.
	{ "AO", "Angola" },
	{ "AQ", "Antarctica" },
	{ "AR", "Argentina" },
	{ "AS", "American Samoa" },
	{ "AT", "Austria" },
	{ "AU", "Australia" },
	{ "AW", "Aruba" },
	{ "AX", "Åland Islands" },
	{ "AZ", "Azerbaijan" },
	{ "BA", "Bosnia and Herzegovina" },
	{ "BB", "Barbados" },
	{ "BD", "Bangladesh" },
	{ "BE", "Belgium" },
	{ "BF", "Burkina Faso" },
	{ "BG", "Bulgaria" },
	{ "BH", "Bahrain" },
	{ "BI", "Burundi" },
	{ "BJ", "Benin" },
	{ "BL", "St. Barthélemy" },
	{ "BM", "Bermuda" },
	{ "BN", "Brunei" },
	{ "BO", "Bolivia" },
	{ "BQ", "Caribbean Netherlands" },
	{ "BR", "Brazil" },
	{ "BS", "Bahamas" },
	{ "BT", "Bhutan" },
	{ "BV", "Bouvet Island" },
	{ "BW", "Botswana" },
	{ "BY", "Belarus" },
	{ "BZ", "Belize" },
	{ "CA", "Canada" },
	{ "CC", "Cocos (Keeling) Islands" },
	{ "CD", "Congo - Kinshasa" },
	{ "CF", "Central African Republic" },
	{ "CG", "Congo - Brazzaville" },
	{ "CH", "Switzerland" },
	{ "CI", "Côte d'Ivoire" },
	{ "CK", "Cook Islands" },
	{ "CL", "Chile" },
	{ "CM", "Cameroon" },
	{ "CN", "China" },
	{ "CO", "Colombia" },
	{ "CP", "Clipperton Island" }, // Exceptionally reserved.
	{ "CR", "Costa Rica" },
	{ "CQ", "Island of Sark" }, // Exceptionally reserved.
	{ "CU", "Cuba" },
	{ "CV", "Cabo Verde" },
	{ "CW", "Curaçao" },
	{ "CX", "Christmas Island" },
	{ "CY", "Cyprus" },
	{ "CZ", "Czechia" },
	{ "DE", "Germany" },
	{ "DG", "Diego Garcia" }, // Exceptionally reserved.
	{ "DJ", "Djibouti" },
	{ "DK", "Denmark" },
	{ "DM", "Dominica" },
	{ "DO", "Dominican Republic" },
	{ "DZ", "Algeria" },
	{ "EA", "Ceuta and Melilla" }, // Exceptionally reserved.
	{ "EC", "Ecuador" },
	{ "EE", "Estonia" },
	{ "EG", "Egypt" },
	{ "EH", "Western Sahara" },
	{ "ER", "Eritrea" },
	{ "ES", "Spain" },
	{ "ET", "Ethiopia" },
	{ "EU", "European Union" }, // Exceptionally reserved.
	{ "EZ", "Eurozone" }, // Exceptionally reserved.
	{ "FI", "Finland" },
	{ "FJ", "Fiji" },
	{ "FK", "Falkland Islands" },
	{ "FM", "Micronesia" },
	{ "FO", "Faroe Islands" },
	{ "FR", "France" },
	{ "FX", "France, Metropolitan" }, // Exceptionally reserved.
	{ "GA", "Gabon" },
	{ "GB", "United Kingdom" },
	{ "GD", "Grenada" },
	{ "GE", "Georgia" },
	{ "GF", "French Guiana" },
	{ "GG", "Guernsey" },
	{ "GH", "Ghana" },
	{ "GI", "Gibraltar" },
	{ "GL", "Greenland" },
	{ "GM", "Gambia" },
	{ "GN", "Guinea" },
	{ "GP", "Guadeloupe" },
	{ "GQ", "Equatorial Guinea" },
	{ "GR", "Greece" },
	{ "GS", "South Georgia and South Sandwich Islands" },
	{ "GT", "Guatemala" },
	{ "GU", "Guam" },
	{ "GW", "Guinea-Bissau" },
	{ "GY", "Guyana" },
	{ "HK", "Hong Kong" },
	{ "HM", "Heard Island and McDonald Islands" },
	{ "HN", "Honduras" },
	{ "HR", "Croatia" },
	{ "HT", "Haiti" },
	{ "HU", "Hungary" },
	{ "IC", "Canary Islands" }, // Exceptionally reserved.
	{ "ID", "Indonesia" },
	{ "IE", "Ireland" },
	{ "IL", "Israel" },
	{ "IM", "Isle of Man" },
	{ "IN", "India" },
	{ "IO", "British Indian Ocean Territory" },
	{ "IQ", "Iraq" },
	{ "IR", "Iran" },
	{ "IS", "Iceland" },
	{ "IT", "Italy" },
	{ "JE", "Jersey" },
	{ "JM", "Jamaica" },
	{ "JO", "Jordan" },
	{ "JP", "Japan" },
	{ "KE", "Kenya" },
	{ "KG", "Kyrgyzstan" },
	{ "KH", "Cambodia" },
	{ "KI", "Kiribati" },
	{ "KM", "Comoros" },
	{ "KN", "St. Kitts and Nevis" },
	{ "KP", "North Korea" },
	{ "KR", "South Korea" },
	{ "KW", "Kuwait" },
	{ "KY", "Cayman Islands" },
	{ "KZ", "Kazakhstan" },
	{ "LA", "Laos" },
	{ "LB", "Lebanon" },
	{ "LC", "St. Lucia" },
	{ "LI", "Liechtenstein" },
	{ "LK", "Sri Lanka" },
	{ "LR", "Liberia" },
	{ "LS", "Lesotho" },
	{ "LT", "Lithuania" },
	{ "LU", "Luxembourg" },
	{ "LV", "Latvia" },
	{ "LY", "Libya" },
	{ "MA", "Morocco" },
	{ "MC", "Monaco" },
	{ "MD", "Moldova" },
	{ "ME", "Montenegro" },
	{ "MF", "St. Martin" },
	{ "MG", "Madagascar" },
	{ "MH", "Marshall Islands" },
	{ "MK", "North Macedonia" },
	{ "ML", "Mali" },
	{ "MM", "Myanmar" },
	{ "MN", "Mongolia" },
	{ "MO", "Macao" },
	{ "MP", "Northern Mariana Islands" },
	{ "MQ", "Martinique" },
	{ "MR", "Mauritania" },
	{ "MS", "Montserrat" },
	{ "MT", "Malta" },
	{ "MU", "Mauritius" },
	{ "MV", "Maldives" },
	{ "MW", "Malawi" },
	{ "MX", "Mexico" },
	{ "MY", "Malaysia" },
	{ "MZ", "Mozambique" },
	{ "NA", "Namibia" },
	{ "NC", "New Caledonia" },
	{ "NE", "Niger" },
	{ "NF", "Norfolk Island" },
	{ "NG", "Nigeria" },
	{ "NI", "Nicaragua" },
	{ "NL", "Netherlands" },
	{ "NO", "Norway" },
	{ "NP", "Nepal" },
	{ "NR", "Nauru" },
	{ "NU", "Niue" },
	{ "NZ", "New Zealand" },
	{ "OM", "Oman" },
	{ "PA", "Panama" },
	{ "PE", "Peru" },
	{ "PF", "French Polynesia" },
	{ "PG", "Papua New Guinea" },
	{ "PH", "Philippines" },
	{ "PK", "Pakistan" },
	{ "PL", "Poland" },
	{ "PM", "St. Pierre and Miquelon" },
	{ "PN", "Pitcairn Islands" },
	{ "PR", "Puerto Rico" },
	{ "PS", "Palestine" },
	{ "PT", "Portugal" },
	{ "PW", "Palau" },
	{ "PY", "Paraguay" },
	{ "QA", "Qatar" },
	{ "RE", "Réunion" },
	{ "RO", "Romania" },
	{ "RS", "Serbia" },
	{ "RU", "Russia" },
	{ "RW", "Rwanda" },
	{ "SA", "Saudi Arabia" },
	{ "SB", "Solomon Islands" },
	{ "SC", "Seychelles" },
	{ "SD", "Sudan" },
	{ "SE", "Sweden" },
	{ "SG", "Singapore" },
	{ "SH", "St. Helena, Ascension and Tristan da Cunha" },
	{ "SI", "Slovenia" },
	{ "SJ", "Svalbard and Jan Mayen" },
	{ "SK", "Slovakia" },
	{ "SL", "Sierra Leone" },
	{ "SM", "San Marino" },
	{ "SN", "Senegal" },
	{ "SO", "Somalia" },
	{ "SR", "Suriname" },
	{ "SS", "South Sudan" },
	{ "ST", "Sao Tome and Principe" },
	{ "SV", "El Salvador" },
	{ "SX", "Sint Maarten" },
	{ "SY", "Syria" },
	{ "SZ", "Eswatini" },
	{ "TA", "Tristan da Cunha" }, // Exceptionally reserved.
	{ "TC", "Turks and Caicos Islands" },
	{ "TD", "Chad" },
	{ "TF", "French Southern Territories" },
	{ "TG", "Togo" },
	{ "TH", "Thailand" },
	{ "TJ", "Tajikistan" },
	{ "TK", "Tokelau" },
	{ "TL", "Timor-Leste" },
	{ "TM", "Turkmenistan" },
	{ "TN", "Tunisia" },
	{ "TO", "Tonga" },
	{ "TR", "Turkey" },
	{ "TT", "Trinidad and Tobago" },
	{ "TV", "Tuvalu" },
	{ "TW", "Taiwan" },
	{ "TZ", "Tanzania" },
	{ "UA", "Ukraine" },
	{ "UG", "Uganda" },
	{ "UM", "U.S. Outlying Islands" },
	{ "US", "United States of America" },
	{ "UY", "Uruguay" },
	{ "UZ", "Uzbekistan" },
	{ "VA", "Holy See" },
	{ "VC", "St. Vincent and the Grenadines" },
	{ "VE", "Venezuela" },
	{ "VG", "British Virgin Islands" },
	{ "VI", "U.S. Virgin Islands" },
	{ "VN", "Viet Nam" },
	{ "VU", "Vanuatu" },
	{ "WF", "Wallis and Futuna" },
	{ "WS", "Samoa" },
	{ "XK", "Kosovo" }, // Temporary code, no official ISO code assigned.
	{ "YE", "Yemen" },
	{ "YT", "Mayotte" },
	{ "ZA", "South Africa" },
	{ "ZM", "Zambia" },
	{ "ZW", "Zimbabwe" },
	{ nullptr, nullptr }
};

// Languages code, language name.
// Reference:
// - https://en.wikipedia.org/wiki/List_of_ISO_639-1_codes
// - https://www.localeplanet.com/icu/index.html
// - https://lh.2xlibre.net/locales/

static const char *language_list[][2] = {
	{ "aa", "Afar" },
	{ "ab", "Abkhazian" },
	{ "ace", "Achinese" },
	{ "ach", "Acoli" },
	{ "ada", "Adangme" },
	{ "ady", "Adyghe" },
	{ "ae", "Avestan" },
	{ "aeb", "Tunisian Arabic" },
	{ "af", "Afrikaans" },
	{ "afh", "Afrihili" },
	{ "agq", "Aghem" },
	{ "ain", "Ainu" },
	{ "agr", "Aguaruna" },
	{ "ak", "Akan" },
	{ "akk", "Akkadian" },
	{ "akz", "Alabama" },
	{ "ale", "Aleut" },
	{ "aln", "Gheg Albanian" },
	{ "alt", "Southern Altai" },
	{ "am", "Amharic" },
	{ "an", "Aragonese" },
	{ "ang", "Old English" },
	{ "anp", "Angika" },
	{ "ar", "Arabic" },
	{ "arc", "Aramaic" },
	{ "arn", "Mapudungun" },
	{ "aro", "Araona" },
	{ "arp", "Arapaho" },
	{ "arq", "Algerian Arabic" },
	{ "ars", "Najdi Arabic" },
	{ "arw", "Arawak" },
	{ "ary", "Moroccan Arabic" },
	{ "arz", "Egyptian Arabic" },
	{ "as", "Assamese" },
	{ "asa", "Asu" },
	{ "ase", "American Sign Language" },
	{ "ast", "Asturian" },
	{ "av", "Avaric" },
	{ "avk", "Kotava" },
	{ "awa", "Awadhi" },
	{ "ayc", "Southern Aymara" },
	{ "ay", "Aymara" },
	{ "az", "Azerbaijani" },
	{ "ba", "Bashkir" },
	{ "bal", "Baluchi" },
	{ "ban", "Balinese" },
	{ "bar", "Bavarian" },
	{ "bas", "Bassa" },
	{ "bax", "Bamun" },
	{ "bbc", "Batak Toba" },
	{ "bbj", "Ghomala" },
	{ "be", "Belarusian" },
	{ "bej", "Beja" },
	{ "bem", "Bemba" },
	{ "ber", "Berber" },
	{ "bew", "Betawi" },
	{ "bez", "Bena" },
	{ "bfd", "Bafut" },
	{ "bfq", "Badaga" },
	{ "bg", "Bulgarian" },
	{ "bhb", "Bhili" },
	{ "bgn", "Western Balochi" },
	{ "bho", "Bhojpuri" },
	{ "bi", "Bislama" },
	{ "bik", "Bikol" },
	{ "bin", "Bini" },
	{ "bjn", "Banjar" },
	{ "bkm", "Kom" },
	{ "bla", "Siksika" },
	{ "bm", "Bambara" },
	{ "bn", "Bengali" },
	{ "bo", "Tibetan" },
	{ "bpy", "Bishnupriya" },
	{ "bqi", "Bakhtiari" },
	{ "br", "Breton" },
	{ "brh", "Brahui" },
	{ "brx", "Bodo" },
	{ "bs", "Bosnian" },
	{ "bss", "Akoose" },
	{ "bua", "Buriat" },
	{ "bug", "Buginese" },
	{ "bum", "Bulu" },
	{ "byn", "Bilin" },
	{ "byv", "Medumba" },
	{ "ca", "Catalan" },
	{ "cad", "Caddo" },
	{ "car", "Carib" },
	{ "cay", "Cayuga" },
	{ "cch", "Atsam" },
	{ "ccp", "Chakma" },
	{ "ce", "Chechen" },
	{ "ceb", "Cebuano" },
	{ "cgg", "Chiga" },
	{ "ch", "Chamorro" },
	{ "chb", "Chibcha" },
	{ "chg", "Chagatai" },
	{ "chk", "Chuukese" },
	{ "chm", "Mari" },
	{ "chn", "Chinook Jargon" },
	{ "cho", "Choctaw" },
	{ "chp", "Chipewyan" },
	{ "chr", "Cherokee" },
	{ "chy", "Cheyenne" },
	{ "cic", "Chickasaw" },
	{ "ckb", "Central Kurdish" },
	{ "cmn", "Mandarin Chinese" },
	{ "co", "Corsican" },
	{ "cop", "Coptic" },
	{ "cps", "Capiznon" },
	{ "cr", "Cree" },
	{ "crh", "Crimean Tatar" },
	{ "crs", "Seselwa Creole French" },
	{ "cs", "Czech" },
	{ "csb", "Kashubian" },
	{ "cu", "Church Slavic" },
	{ "cv", "Chuvash" },
	{ "cy", "Welsh" },
	{ "da", "Danish" },
	{ "dak", "Dakota" },
	{ "dar", "Dargwa" },
	{ "dav", "Taita" },
	{ "de", "German" },
	{ "del", "Delaware" },
	{ "den", "Slave" },
	{ "dgr", "Dogrib" },
	{ "din", "Dinka" },
	{ "dje", "Zarma" },
	{ "doi", "Dogri" },
	{ "dsb", "Lower Sorbian" },
	{ "dtp", "Central Dusun" },
	{ "dua", "Duala" },
	{ "dum", "Middle Dutch" },
	{ "dv", "Dhivehi" },
	{ "dyo", "Jola-Fonyi" },
	{ "dyu", "Dyula" },
	{ "dz", "Dzongkha" },
	{ "dzg", "Dazaga" },
	{ "ebu", "Embu" },
	{ "ee", "Ewe" },
	{ "efi", "Efik" },
	{ "egl", "Emilian" },
	{ "egy", "Ancient Egyptian" },
	{ "eka", "Ekajuk" },
	{ "el", "Greek" },
	{ "elx", "Elamite" },
	{ "en", "English" },
	{ "enm", "Middle English" },
	{ "eo", "Esperanto" },
	{ "es", "Spanish" },
	{ "esu", "Central Yupik" },
	{ "et", "Estonian" },
	{ "eu", "Basque" },
	{ "ewo", "Ewondo" },
	{ "ext", "Extremaduran" },
	{ "fa", "Persian" },
	{ "fan", "Fang" },
	{ "fat", "Fanti" },
	{ "ff", "Fulah" },
	{ "fi", "Finnish" },
	{ "fil", "Filipino" },
	{ "fit", "Tornedalen Finnish" },
	{ "fj", "Fijian" },
	{ "fo", "Faroese" },
	{ "fon", "Fon" },
	{ "fr", "French" },
	{ "frc", "Cajun French" },
	{ "frm", "Middle French" },
	{ "fro", "Old French" },
	{ "frp", "Arpitan" },
	{ "frr", "Northern Frisian" },
	{ "frs", "Eastern Frisian" },
	{ "fur", "Friulian" },
	{ "fy", "Western Frisian" },
	{ "ga", "Irish" },
	{ "gaa", "Ga" },
	{ "gag", "Gagauz" },
	{ "gan", "Gan Chinese" },
	{ "gay", "Gayo" },
	{ "gba", "Gbaya" },
	{ "gbz", "Zoroastrian Dari" },
	{ "gd", "Scottish Gaelic" },
	{ "gez", "Geez" },
	{ "gil", "Gilbertese" },
	{ "gl", "Galician" },
	{ "glk", "Gilaki" },
	{ "gmh", "Middle High German" },
	{ "gn", "Guarani" },
	{ "goh", "Old High German" },
	{ "gom", "Goan Konkani" },
	{ "gon", "Gondi" },
	{ "gor", "Gorontalo" },
	{ "got", "Gothic" },
	{ "grb", "Grebo" },
	{ "grc", "Ancient Greek" },
	{ "gsw", "Swiss German" },
	{ "gu", "Gujarati" },
	{ "guc", "Wayuu" },
	{ "gur", "Frafra" },
	{ "guz", "Gusii" },
	{ "gv", "Manx" },
	{ "gwi", "Gwichʼin" },
	{ "ha", "Hausa" },
	{ "hai", "Haida" },
	{ "hak", "Hakka Chinese" },
	{ "haw", "Hawaiian" },
	{ "he", "Hebrew" },
	{ "hi", "Hindi" },
	{ "hif", "Fiji Hindi" },
	{ "hil", "Hiligaynon" },
	{ "hit", "Hittite" },
	{ "hmn", "Hmong" },
	{ "ho", "Hiri Motu" },
	{ "hne", "Chhattisgarhi" },
	{ "hr", "Croatian" },
	{ "hsb", "Upper Sorbian" },
	{ "hsn", "Xiang Chinese" },
	{ "ht", "Haitian" },
	{ "hu", "Hungarian" },
	{ "hup", "Hupa" },
	{ "hus", "Huastec" },
	{ "hy", "Armenian" },
	{ "hz", "Herero" },
	{ "ia", "Interlingua" },
	{ "iba", "Iban" },
	{ "ibb", "Ibibio" },
	{ "id", "Indonesian" },
	{ "ie", "Interlingue" },
	{ "ig", "Igbo" },
	{ "ii", "Sichuan Yi" },
	{ "ik", "Inupiaq" },
	{ "ilo", "Iloko" },
	{ "inh", "Ingush" },
	{ "io", "Ido" },
	{ "is", "Icelandic" },
	{ "it", "Italian" },
	{ "iu", "Inuktitut" },
	{ "izh", "Ingrian" },
	{ "ja", "Japanese" },
	{ "jam", "Jamaican Creole English" },
	{ "jbo", "Lojban" },
	{ "jgo", "Ngomba" },
	{ "jmc", "Machame" },
	{ "jpr", "Judeo-Persian" },
	{ "jrb", "Judeo-Arabic" },
	{ "jut", "Jutish" },
	{ "jv", "Javanese" },
	{ "ka", "Georgian" },
	{ "kaa", "Kara-Kalpak" },
	{ "kab", "Kabyle" },
	{ "kac", "Kachin" },
	{ "kaj", "Jju" },
	{ "kam", "Kamba" },
	{ "kaw", "Kawi" },
	{ "kbd", "Kabardian" },
	{ "kbl", "Kanembu" },
	{ "kcg", "Tyap" },
	{ "kde", "Makonde" },
	{ "kea", "Kabuverdianu" },
	{ "ken", "Kenyang" },
	{ "kfo", "Koro" },
	{ "kg", "Kongo" },
	{ "kgp", "Kaingang" },
	{ "kha", "Khasi" },
	{ "kho", "Khotanese" },
	{ "khq", "Koyra Chiini" },
	{ "khw", "Khowar" },
	{ "ki", "Kikuyu" },
	{ "kiu", "Kirmanjki" },
	{ "kj", "Kuanyama" },
	{ "kk", "Kazakh" },
	{ "kkj", "Kako" },
	{ "kl", "Kalaallisut" },
	{ "kln", "Kalenjin" },
	{ "km", "Central Khmer" },
	{ "kmb", "Kimbundu" },
	{ "kn", "Kannada" },
	{ "ko", "Korean" },
	{ "koi", "Komi-Permyak" },
	{ "kok", "Konkani" },
	{ "kos", "Kosraean" },
	{ "kpe", "Kpelle" },
	{ "kr", "Kanuri" },
	{ "krc", "Karachay-Balkar" },
	{ "kri", "Krio" },
	{ "krj", "Kinaray-a" },
	{ "krl", "Karelian" },
	{ "kru", "Kurukh" },
	{ "ks", "Kashmiri" },
	{ "ksb", "Shambala" },
	{ "ksf", "Bafia" },
	{ "ksh", "Colognian" },
	{ "ku", "Kurdish" },
	{ "kum", "Kumyk" },
	{ "kut", "Kutenai" },
	{ "kv", "Komi" },
	{ "kw", "Cornish" },
	{ "ky", "Kirghiz" },
	{ "la", "Latin" },
	{ "lad", "Ladino" },
	{ "lag", "Langi" },
	{ "lah", "Lahnda" },
	{ "lam", "Lamba" },
	{ "lb", "Luxembourgish" },
	{ "lez", "Lezghian" },
	{ "lfn", "Lingua Franca Nova" },
	{ "lg", "Ganda" },
	{ "li", "Limburgan" },
	{ "lij", "Ligurian" },
	{ "liv", "Livonian" },
	{ "lkt", "Lakota" },
	{ "lmo", "Lombard" },
	{ "ln", "Lingala" },
	{ "lo", "Lao" },
	{ "lol", "Mongo" },
	{ "lou", "Louisiana Creole" },
	{ "loz", "Lozi" },
	{ "lrc", "Northern Luri" },
	{ "lt", "Lithuanian" },
	{ "ltg", "Latgalian" },
	{ "lu", "Luba-Katanga" },
	{ "lua", "Luba-Lulua" },
	{ "lui", "Luiseno" },
	{ "lun", "Lunda" },
	{ "luo", "Luo" },
	{ "lus", "Mizo" },
	{ "luy", "Luyia" },
	{ "lv", "Latvian" },
	{ "lzh", "Literary Chinese" },
	{ "lzz", "Laz" },
	{ "mad", "Madurese" },
	{ "maf", "Mafa" },
	{ "mag", "Magahi" },
	{ "mai", "Maithili" },
	{ "mak", "Makasar" },
	{ "man", "Mandingo" },
	{ "mas", "Masai" },
	{ "mde", "Maba" },
	{ "mdf", "Moksha" },
	{ "mdr", "Mandar" },
	{ "men", "Mende" },
	{ "mer", "Meru" },
	{ "mfe", "Morisyen" },
	{ "mg", "Malagasy" },
	{ "mga", "Middle Irish" },
	{ "mgh", "Makhuwa-Meetto" },
	{ "mgo", "Metaʼ" },
	{ "mh", "Marshallese" },
	{ "mhr", "Eastern Mari" },
	{ "mi", "Māori" },
	{ "mic", "Mi'kmaq" },
	{ "min", "Minangkabau" },
	{ "miq", "Mískito" },
	{ "mjw", "Karbi" },
	{ "mk", "Macedonian" },
	{ "ml", "Malayalam" },
	{ "mn", "Mongolian" },
	{ "mnc", "Manchu" },
	{ "mni", "Manipuri" },
	{ "mnw", "Mon" },
	{ "mos", "Mossi" },
	{ "moh", "Mohawk" },
	{ "mr", "Marathi" },
	{ "mrj", "Western Mari" },
	{ "ms", "Malay" },
	{ "mt", "Maltese" },
	{ "mua", "Mundang" },
	{ "mus", "Muscogee" },
	{ "mwl", "Mirandese" },
	{ "mwr", "Marwari" },
	{ "mwv", "Mentawai" },
	{ "my", "Burmese" },
	{ "mye", "Myene" },
	{ "myv", "Erzya" },
	{ "mzn", "Mazanderani" },
	{ "na", "Nauru" },
	{ "nah", "Nahuatl" },
	{ "nan", "Min Nan Chinese" },
	{ "nap", "Neapolitan" },
	{ "naq", "Nama" },
	{ "nan", "Min Nan Chinese" },
	{ "nb", "Norwegian Bokmål" },
	{ "nd", "North Ndebele" },
	{ "nds", "Low German" },
	{ "ne", "Nepali" },
	{ "new", "Newari" },
	{ "nhn", "Central Nahuatl" },
	{ "ng", "Ndonga" },
	{ "nia", "Nias" },
	{ "niu", "Niuean" },
	{ "njo", "Ao Naga" },
	{ "nl", "Dutch" },
	{ "nmg", "Kwasio" },
	{ "nn", "Norwegian Nynorsk" },
	{ "nnh", "Ngiemboon" },
	{ "nog", "Nogai" },
	{ "non", "Old Norse" },
	{ "nov", "Novial" },
	{ "nqo", "N'ko" },
	{ "nr", "South Ndebele" },
	{ "nso", "Pedi" },
	{ "nus", "Nuer" },
	{ "nv", "Navajo" },
	{ "nwc", "Classical Newari" },
	{ "ny", "Nyanja" },
	{ "nym", "Nyamwezi" },
	{ "nyn", "Nyankole" },
	{ "nyo", "Nyoro" },
	{ "nzi", "Nzima" },
	{ "oc", "Occitan" },
	{ "oj", "Ojibwa" },
	{ "om", "Oromo" },
	{ "or", "Odia" },
	{ "os", "Ossetic" },
	{ "osa", "Osage" },
	{ "ota", "Ottoman Turkish" },
	{ "pa", "Panjabi" },
	{ "pag", "Pangasinan" },
	{ "pal", "Pahlavi" },
	{ "pam", "Pampanga" },
	{ "pap", "Papiamento" },
	{ "pau", "Palauan" },
	{ "pcd", "Picard" },
	{ "pcm", "Nigerian Pidgin" },
	{ "pdc", "Pennsylvania German" },
	{ "pdt", "Plautdietsch" },
	{ "peo", "Old Persian" },
	{ "pfl", "Palatine German" },
	{ "phn", "Phoenician" },
	{ "pi", "Pali" },
	{ "pl", "Polish" },
	{ "pms", "Piedmontese" },
	{ "pnt", "Pontic" },
	{ "pon", "Pohnpeian" },
	{ "pr", "Pirate" },
	{ "prg", "Prussian" },
	{ "pro", "Old Provençal" },
	{ "prs", "Dari" },
	{ "ps", "Pushto" },
	{ "pt", "Portuguese" },
	{ "qu", "Quechua" },
	{ "quc", "K'iche" },
	{ "qug", "Chimborazo Highland Quichua" },
	{ "quy", "Ayacucho Quechua" },
	{ "quz", "Cusco Quechua" },
	{ "raj", "Rajasthani" },
	{ "rap", "Rapanui" },
	{ "rar", "Rarotongan" },
	{ "rgn", "Romagnol" },
	{ "rif", "Riffian" },
	{ "rm", "Romansh" },
	{ "rn", "Rundi" },
	{ "ro", "Romanian" },
	{ "rof", "Rombo" },
	{ "rom", "Romany" },
	{ "rtm", "Rotuman" },
	{ "ru", "Russian" },
	{ "rue", "Rusyn" },
	{ "rug", "Roviana" },
	{ "rup", "Aromanian" },
	{ "rw", "Kinyarwanda" },
	{ "rwk", "Rwa" },
	{ "sa", "Sanskrit" },
	{ "sad", "Sandawe" },
	{ "sah", "Sakha" },
	{ "sam", "Samaritan Aramaic" },
	{ "saq", "Samburu" },
	{ "sas", "Sasak" },
	{ "sat", "Santali" },
	{ "saz", "Saurashtra" },
	{ "sba", "Ngambay" },
	{ "sbp", "Sangu" },
	{ "sc", "Sardinian" },
	{ "scn", "Sicilian" },
	{ "sco", "Scots" },
	{ "sd", "Sindhi" },
	{ "sdc", "Sassarese Sardinian" },
	{ "sdh", "Southern Kurdish" },
	{ "se", "Northern Sami" },
	{ "see", "Seneca" },
	{ "seh", "Sena" },
	{ "sei", "Seri" },
	{ "sel", "Selkup" },
	{ "ses", "Koyraboro Senni" },
	{ "sg", "Sango" },
	{ "sga", "Old Irish" },
	{ "sgs", "Samogitian" },
	{ "sh", "Serbo-Croatian" },
	{ "shi", "Tachelhit" },
	{ "shn", "Shan" },
	{ "shs", "Shuswap" },
	{ "shu", "Chadian Arabic" },
	{ "si", "Sinhala" },
	{ "sid", "Sidamo" },
	{ "sk", "Slovak" },
	{ "sl", "Slovenian" },
	{ "sli", "Lower Silesian" },
	{ "sly", "Selayar" },
	{ "sm", "Samoan" },
	{ "sma", "Southern Sami" },
	{ "smj", "Lule Sami" },
	{ "smn", "Inari Sami" },
	{ "sms", "Skolt Sami" },
	{ "sn", "Shona" },
	{ "snk", "Soninke" },
	{ "so", "Somali" },
	{ "sog", "Sogdien" },
	{ "son", "Songhai" },
	{ "sq", "Albanian" },
	{ "sr", "Serbian" },
	{ "srn", "Sranan Tongo" },
	{ "srr", "Serer" },
	{ "ss", "Swati" },
	{ "ssy", "Saho" },
	{ "st", "Southern Sotho" },
	{ "stq", "Saterland Frisian" },
	{ "su", "Sundanese" },
	{ "suk", "Sukuma" },
	{ "sus", "Susu" },
	{ "sux", "Sumerian" },
	{ "sv", "Swedish" },
	{ "sw", "Swahili" },
	{ "swb", "Comorian" },
	{ "swc", "Congo Swahili" },
	{ "syc", "Classical Syriac" },
	{ "syr", "Syriac" },
	{ "szl", "Silesian" },
	{ "ta", "Tamil" },
	{ "tcy", "Tulu" },
	{ "te", "Telugu" },
	{ "tem", "Timne" },
	{ "teo", "Teso" },
	{ "ter", "Tereno" },
	{ "tet", "Tetum" },
	{ "tg", "Tajik" },
	{ "th", "Thai" },
	{ "the", "Chitwania Tharu" },
	{ "ti", "Tigrinya" },
	{ "tig", "Tigre" },
	{ "tiv", "Tiv" },
	{ "tk", "Turkmen" },
	{ "tkl", "Tokelau" },
	{ "tkr", "Tsakhur" },
	{ "tl", "Tagalog" },
	{ "tlh", "Klingon" },
	{ "tli", "Tlingit" },
	{ "tly", "Talysh" },
	{ "tmh", "Tamashek" },
	{ "tn", "Tswana" },
	{ "to", "Tongan" },
	{ "tok", "Toki Pona" },
	{ "tog", "Nyasa Tonga" },
	{ "tpi", "Tok Pisin" },
	{ "tr", "Turkish" },
	{ "tru", "Turoyo" },
	{ "trv", "Taroko" },
	{ "ts", "Tsonga" },
	{ "tsd", "Tsakonian" },
	{ "tsi", "Tsimshian" },
	{ "tt", "Tatar" },
	{ "ttt", "Muslim Tat" },
	{ "tum", "Tumbuka" },
	{ "tvl", "Tuvalu" },
	{ "tw", "Twi" },
	{ "twq", "Tasawaq" },
	{ "ty", "Tahitian" },
	{ "tyv", "Tuvinian" },
	{ "tzm", "Central Atlas Tamazight" },
	{ "udm", "Udmurt" },
	{ "ug", "Uyghur" },
	{ "uga", "Ugaritic" },
	{ "uk", "Ukrainian" },
	{ "umb", "Umbundu" },
	{ "unm", "Unami" },
	{ "ur", "Urdu" },
	{ "uz", "Uzbek" },
	{ "vai", "Vai" },
	{ "ve", "Venda" },
	{ "vec", "Venetian" },
	{ "vep", "Veps" },
	{ "vi", "Vietnamese" },
	{ "vls", "West Flemish" },
	{ "vmf", "Main-Franconian" },
	{ "vo", "Volapük" },
	{ "vot", "Votic" },
	{ "vro", "Võro" },
	{ "vun", "Vunjo" },
	{ "wa", "Walloon" },
	{ "wae", "Walser" },
	{ "wal", "Wolaytta" },
	{ "war", "Waray" },
	{ "was", "Washo" },
	{ "wbp", "Warlpiri" },
	{ "wo", "Wolof" },
	{ "wuu", "Wu Chinese" },
	{ "xal", "Kalmyk" },
	{ "xh", "Xhosa" },
	{ "xmf", "Mingrelian" },
	{ "xog", "Soga" },
	{ "yao", "Yao" },
	{ "yap", "Yapese" },
	{ "yav", "Yangben" },
	{ "ybb", "Yemba" },
	{ "yi", "Yiddish" },
	{ "yo", "Yoruba" },
	{ "yrl", "Nheengatu" },
	{ "yue", "Yue Chinese" },
	{ "yuw", "Papua New Guinea" },
	{ "za", "Zhuang" },
	{ "zap", "Zapotec" },
	{ "zbl", "Blissymbols" },
	{ "zea", "Zeelandic" },
	{ "zen", "Zenaga" },
	{ "zgh", "Standard Moroccan Tamazight" },
	{ "zh", "Chinese" },
	{ "zu", "Zulu" },
	{ "zun", "Zuni" },
	{ "zza", "Zaza" },
	{ nullptr, nullptr },
};

// Scripts used by languages.
// Reference:
// - https://www.unicode.org/cldr/charts/48/supplemental/languages_and_scripts.html

static const char *language_script_list[][2] = {
	{ "aa", "Latn" },
	{ "ab", "Cyrl" },
	{ "ace", "Latn" },
	{ "ach", "Latn" },
	{ "ada", "Latn" },
	{ "ady", "Cyrl" },
	{ "ae", "Avst" },
	{ "aeb", "Arab" },
	{ "af", "Latn" },
	{ "afh", "Latn" },
	{ "agq", "Latn" },
	{ "ain", "Kana Latn" },
	{ "agr", "Latn" },
	{ "ak", "Latn" },
	{ "akk", "Xsux" },
	{ "akz", "Latn" },
	{ "ale", "Latn" },
	{ "aln", "Latn" },
	{ "alt", "Cyrl" },
	{ "am", "Ethi" },
	{ "an", "Latn" },
	{ "ang", "Latn" },
	{ "anp", "Deva" },
	{ "ar", "Arab Syrc" },
	{ "arc", "Armi Nbat Palm" },
	{ "arn", "Latn" },
	{ "aro", "Latn" },
	{ "arp", "Latn" },
	{ "arq", "Arab" },
	{ "ars", "Arab" },
	{ "arw", "Latn" },
	{ "ary", "Arab" },
	{ "arz", "Arab" },
	{ "as", "Beng" },
	{ "asa", "Latn" },
	{ "ast", "Latn" },
	{ "av", "Cyrl" },
	{ "avk", "Latn" },
	{ "awa", "Deva" },
	{ "ayc", "Latn" },
	{ "ay", "Latn" },
	{ "az", "Latn Arab Cyrl" },
	{ "ba", "Cyrl" },
	{ "bal", "Arab Latn" },
	{ "ban", "Latn Bali" },
	{ "bar", "Latn" },
	{ "bas", "Latn" },
	{ "bax", "Bamu" },
	{ "bbc", "Latn Batk" },
	{ "bbj", "Latn" },
	{ "be", "Cyrl" },
	{ "bej", "Arab" },
	{ "bem", "Latn" },
	{ "ber", "Latn Arab Tfng" },
	{ "bew", "Latn" },
	{ "bez", "Latn" },
	{ "bfd", "Latn" },
	{ "bfq", "Taml" },
	{ "bg", "Cyrl" },
	{ "bhb", "Deva" },
	{ "bgn", "Arab" },
	{ "bho", "Deva" },
	{ "bi", "Latn" },
	{ "bik", "Latn" },
	{ "bin", "Latn" },
	{ "bjn", "Latn" },
	{ "bkm", "Latn" },
	{ "bla", "Latn" },
	{ "bm", "Latn Nkoo" },
	{ "bn", "Beng" },
	{ "bo", "Tibt" },
	{ "bpy", "Beng" },
	{ "bqi", "Arab" },
	{ "br", "Latn" },
	{ "brh", "Arab Latn" },
	{ "brx", "Deva" },
	{ "bs", "Latn Cyrl" },
	{ "bss", "Latn" },
	{ "bua", "Cyrl" },
	{ "bug", "Latn Bug" },
	{ "bum", "Latn" },
	{ "byn", "Ethi" },
	{ "byv", "Latn" },
	{ "ca", "Latn" },
	{ "cad", "Latn" },
	{ "car", "Latn" },
	{ "cay", "Latn" },
	{ "cch", "Latn" },
	{ "ccp", "Cakm Beng" },
	{ "ce", "Cyrl" },
	{ "ceb", "Latn" },
	{ "cgg", "Latn" },
	{ "ch", "Latn" },
	{ "chb", "Latn" },
	{ "chg", "Arab" },
	{ "chk", "Latn" },
	{ "chm", "Cyrl" },
	{ "chn", "Latn" },
	{ "cho", "Latn" },
	{ "chp", "Latn Cans" },
	{ "chr", "Cher" },
	{ "chy", "Latn" },
	{ "cic", "Latn" },
	{ "ckb", "Arab" },
	{ "cmn", "Hant Hans Hani" },
	{ "co", "Latn" },
	{ "cop", "Copt Arab Grek" },
	{ "cps", "Latn" },
	{ "cr", "Cans Latn" },
	{ "crh", "Cyrl" },
	{ "crs", "Latn" },
	{ "cs", "Latn" },
	{ "csb", "Latn" },
	{ "cu", "Cyrl" },
	{ "cv", "Cyrl" },
	{ "cy", "Latn" },
	{ "da", "Latn" },
	{ "dak", "Latn" },
	{ "dar", "Cyrl" },
	{ "dav", "Latn" },
	{ "de", "Latn Runr" },
	{ "del", "Latn" },
	{ "den", "Latn Cans" },
	{ "dgr", "Latn" },
	{ "din", "Latn" },
	{ "dje", "Latn" },
	{ "doi", "Deva Arab Takr" },
	{ "dsb", "Latn" },
	{ "dtp", "Latn" },
	{ "dua", "Latn" },
	{ "dum", "Latn" },
	{ "dv", "Thaa" },
	{ "dyo", "Latn Arab" },
	{ "dyu", "Latn" },
	{ "dz", "Tibt" },
	{ "dzg", "Latn" },
	{ "ebu", "Latn" },
	{ "ee", "Latn" },
	{ "efi", "Latn" },
	{ "egl", "Latn" },
	{ "egy", "Egyp" },
	{ "eka", "Latn" },
	{ "el", "Grek" },
	{ "elx", "Xsux" },
	{ "en", "Latn Dsrt Shaw" },
	{ "enm", "Latn" },
	{ "eo", "Latn" },
	{ "es", "Latn" },
	{ "esu", "Latn" },
	{ "et", "Latn" },
	{ "eu", "Latn" },
	{ "ewo", "Latn" },
	{ "ext", "Latn" },
	{ "fa", "Arab" },
	{ "fan", "Latn" },
	{ "fat", "Latn" },
	{ "ff", "Latn Adlm" },
	{ "fi", "Latn" },
	{ "fil", "Latn Tglg" },
	{ "fit", "Latn" },
	{ "fj", "Latn" },
	{ "fo", "Latn" },
	{ "fon", "Latn" },
	{ "fr", "Latn Dupl" },
	{ "frc", "Latn" },
	{ "frm", "Latn" },
	{ "fro", "Latn" },
	{ "frp", "Latn" },
	{ "frr", "Latn" },
	{ "frs", "Latn" },
	{ "fur", "Latn" },
	{ "fy", "Latn" },
	{ "ga", "Latn" },
	{ "gaa", "Latn" },
	{ "gag", "Latn Cyrl" },
	{ "gan", "Hans Hani" },
	{ "gay", "Latn" },
	{ "gba", "Latn" },
	{ "gbz", "Arab" },
	{ "gd", "Latn" },
	{ "gez", "Ethi" },
	{ "gil", "Latn" },
	{ "gl", "Latn" },
	{ "glk", "Arab" },
	{ "gmh", "Latn" },
	{ "gn", "Latn" },
	{ "goh", "Latn" },
	{ "gom", "Deav Latn Knda Mlym Arab" },
	{ "gon", "Deva Telu" },
	{ "gor", "Latn" },
	{ "got", "Goth" },
	{ "grb", "Latn" },
	{ "grc", "Grek" },
	{ "gsw", "Latn" },
	{ "gu", "Gujr" },
	{ "guc", "Latn" },
	{ "gur", "Latn" },
	{ "guz", "Latn" },
	{ "gv", "Latn" },
	{ "gwi", "Latn" },
	{ "ha", "Latn Arab" },
	{ "hai", "Latn" },
	{ "hak", "Hans Hant Hani" },
	{ "haw", "Latn" },
	{ "he", "Hebr" },
	{ "hi", "Deva Latn Mahj" },
	{ "hif", "Deva Latn" },
	{ "hil", "Latn" },
	{ "hit", "Xsux" },
	{ "hmn", "Latn Hmng" },
	{ "ho", "Latn" },
	{ "hne", "Deva" },
	{ "hr", "Latn" },
	{ "hsb", "Latn" },
	{ "hsn", "Hans Hani" },
	{ "ht", "Latn" },
	{ "hu", "Latn" },
	{ "hup", "Latn" },
	{ "hus", "Latn" },
	{ "hy", "Armn" },
	{ "hz", "Latn" },
	{ "ia", "Latn" },
	{ "iba", "Latn" },
	{ "ibb", "Latn" },
	{ "id", "Latn Arab" },
	{ "ie", "Latn" },
	{ "ig", "Latn" },
	{ "ii", "Yiii Latn" },
	{ "ik", "Latn" },
	{ "ilo", "Latn" },
	{ "inh", "Cyrl" },
	{ "io", "Latn" },
	{ "is", "Latn" },
	{ "it", "Latn" },
	{ "iu", "Cans Latn" },
	{ "izh", "Latn" },
	{ "ja", "Jpan Hani Hira Kana" },
	{ "jam", "Latn" },
	{ "jbo", "Latn" },
	{ "jgo", "Latn" },
	{ "jmc", "Latn" },
	{ "jpr", "Hebr" },
	{ "jrb", "Hebr" },
	{ "jut", "Latn" },
	{ "jv", "Latn Java" },
	{ "ka", "Geor" },
	{ "kaa", "Cyrl Latn" },
	{ "kab", "Latn" },
	{ "kac", "Latn" },
	{ "kaj", "Latn" },
	{ "kam", "Latn" },
	{ "kaw", "Bali Java Kawi" },
	{ "kbd", "Cyrl" },
	{ "kbl", "Arab" },
	{ "kcg", "Latn" },
	{ "kde", "Latn" },
	{ "kea", "Latn" },
	{ "ken", "Latn" },
	{ "kfo", "Latn" },
	{ "kg", "Latn" },
	{ "kgp", "Latn" },
	{ "kha", "Latn Beng" },
	{ "kho", "Brah Khar" },
	{ "khq", "Latn" },
	{ "khw", "Arab" },
	{ "ki", "Latn" },
	{ "kiu", "Latn" },
	{ "kj", "Latn" },
	{ "kk", "Cyrl Arab" },
	{ "kkj", "Latn" },
	{ "kl", "Latn" },
	{ "kln", "Latn" },
	{ "km", "Khmr" },
	{ "kmb", "Latn" },
	{ "kn", "Knda" },
	{ "ko", "Kore Hang Hani" },
	{ "koi", "Cyrl" },
	{ "kok", "Deva Latn" },
	{ "kos", "Latn" },
	{ "kpe", "Latn" },
	{ "kr", "Latn" },
	{ "krc", "Cyrl" },
	{ "kri", "Latn" },
	{ "krj", "Latn" },
	{ "krl", "Latn" },
	{ "kru", "Deva" },
	{ "ks", "Arab Deva" },
	{ "ksb", "Latn" },
	{ "ksf", "Latn" },
	{ "ksh", "Latn" },
	{ "ku", "Latn Arab Cyrl" },
	{ "kum", "Cyrl" },
	{ "kut", "Latn" },
	{ "kv", "Cyrl Perm" },
	{ "kw", "Latn" },
	{ "ky", "Cyrl Arab Latn" },
	{ "la", "Latn" },
	{ "lad", "Hebr" },
	{ "lag", "Latn" },
	{ "lah", "Arab" },
	{ "lam", "Latn" },
	{ "lb", "Latn" },
	{ "lez", "Cyrl Aghb" },
	{ "lfn", "Latn Cyrl" },
	{ "lg", "Latn" },
	{ "li", "Latn" },
	{ "lij", "Latn" },
	{ "liv", "Latn" },
	{ "lkt", "Latn" },
	{ "lmo", "Latn" },
	{ "ln", "Latn" },
	{ "lo", "Laoo" },
	{ "lol", "Latn" },
	{ "lou", "Latn" },
	{ "loz", "Latn" },
	{ "lrc", "Arab" },
	{ "lt", "Latn" },
	{ "ltg", "Latn" },
	{ "lu", "Latn" },
	{ "lua", "Latn" },
	{ "lui", "Latn" },
	{ "lun", "Latn" },
	{ "luo", "Latn" },
	{ "lus", "Beng" },
	{ "luy", "Latn" },
	{ "lv", "Latn" },
	{ "lzh", "Hant" },
	{ "lzz", "Latn Geor" },
	{ "mad", "Latn" },
	{ "maf", "Latn" },
	{ "mag", "Deva" },
	{ "mai", "Deva Tirh" },
	{ "mak", "Latn Bugi" },
	{ "man", "Latn Nkoo" },
	{ "mas", "Latn" },
	{ "mde", "Arab Latn" },
	{ "mdf", "Cyrl" },
	{ "mdr", "Latn Bugi" },
	{ "men", "Latn Mend" },
	{ "mer", "Latn" },
	{ "mfe", "Latn" },
	{ "mg", "Latn" },
	{ "mga", "Latn" },
	{ "mgh", "Latn" },
	{ "mgo", "Latn" },
	{ "mh", "Latn" },
	{ "mhr", "Cyrl" },
	{ "mi", "Latn" },
	{ "mic", "Latn" },
	{ "min", "Latn" },
	{ "miq", "Latn" },
	{ "mjw", "Latn" },
	{ "mk", "Cyrl" },
	{ "ml", "Mlym" },
	{ "mn", "Cyrl Mong Phag" },
	{ "mnc", "Mong" },
	{ "mni", "Beng Mtei" },
	{ "mnw", "Mymr" },
	{ "mos", "Latn" },
	{ "moh", "Latn" },
	{ "mr", "Deva Modi" },
	{ "mrj", "Cyrl" },
	{ "ms", "Latn Arab" },
	{ "mt", "Latn" },
	{ "mua", "Latn" },
	{ "mus", "Latn" },
	{ "mwl", "Latn" },
	{ "mwr", "Deva" },
	{ "mwv", "Latn" },
	{ "my", "Mymr" },
	{ "mye", "Latn" },
	{ "myv", "Cyrl" },
	{ "mzn", "Arab" },
	{ "na", "Latn" },
	{ "nah", "Latn" },
	{ "nan", "Hans Hant Hani" },
	{ "nap", "Latn" },
	{ "naq", "Latn" },
	{ "nan", "Latn Hans Hant Hani" },
	{ "nb", "Latn" },
	{ "nd", "Latn" },
	{ "nds", "Latn" },
	{ "ne", "Deva" },
	{ "new", "Deva" },
	{ "nhn", "Latn" },
	{ "ng", "Latn" },
	{ "nia", "Latn" },
	{ "niu", "Latn" },
	{ "njo", "Latn" },
	{ "nl", "Latn" },
	{ "nmg", "Latn" },
	{ "nn", "Latn" },
	{ "nnh", "Latn" },
	{ "nog", "Cyrl" },
	{ "non", "Runr" },
	{ "nov", "Latn" },
	{ "nqo", "Nkoo" },
	{ "nr", "Latn" },
	{ "nso", "Latn" },
	{ "nus", "Latn" },
	{ "nv", "Latn" },
	{ "nwc", "Ranj Newa Deva Sidd Brah" },
	{ "ny", "Latn" },
	{ "nym", "Latn" },
	{ "nyn", "Latn" },
	{ "nyo", "Latn" },
	{ "nzi", "Latn" },
	{ "oc", "Latn" },
	{ "oj", "Cans Latn" },
	{ "om", "Latn Ethi" },
	{ "or", "Orya" },
	{ "os", "Cyrl" },
	{ "osa", "Osge Latn" },
	{ "ota", "Arab" },
	{ "pa", "Guru Arab" },
	{ "pag", "Latn" },
	{ "pal", "Phli Phlp" },
	{ "pam", "Latn" },
	{ "pap", "Latn" },
	{ "pau", "Latn" },
	{ "pcd", "Latn" },
	{ "pcm", "Latn" },
	{ "pdc", "Latn" },
	{ "pdt", "Latn" },
	{ "peo", "Xpeo" },
	{ "pfl", "Latn" },
	{ "phn", "Phnx" },
	{ "pi", "Latn Deva Mymr Sinh Thai" },
	{ "pl", "Latn" },
	{ "pms", "Latn" },
	{ "pnt", "Grek Cyrl Latn" },
	{ "pon", "Latn" },
	{ "pr", "Latn" },
	{ "prg", "Latn" },
	{ "pro", "Latn" },
	{ "prs", "Arab" },
	{ "ps", "Arab" },
	{ "pt", "Latn" },
	{ "qu", "Latn" },
	{ "quc", "Latn" },
	{ "qug", "Latn" },
	{ "quy", "Latn" },
	{ "quz", "Latn" },
	{ "raj", "Deva" },
	{ "rap", "Latn" },
	{ "rar", "Latn" },
	{ "rgn", "Latn" },
	{ "rif", "Latn Tfng" },
	{ "rm", "Latn" },
	{ "rn", "Latn" },
	{ "ro", "Latn Cyrl" },
	{ "rof", "Latn" },
	{ "rom", "Latn Cyrl" },
	{ "rtm", "Latn" },
	{ "ru", "Cyrl" },
	{ "rue", "Cyrl" },
	{ "rug", "Latn" },
	{ "rup", "Latn" },
	{ "rw", "Latn" },
	{ "rwk", "Latn" },
	{ "sa", "Deva Gran Shrd Sidd Sinh" },
	{ "sad", "Latn" },
	{ "sah", "Cyrl" },
	{ "sam", "Samr Hebr" },
	{ "saq", "Latn" },
	{ "sas", "Latn" },
	{ "sat", "Olck Beng Deva Latn Orya" },
	{ "saz", "Saur" },
	{ "sba", "Latn" },
	{ "sbp", "Latn" },
	{ "sc", "Latn" },
	{ "scn", "Latn" },
	{ "sco", "Latn" },
	{ "sd", "Arab Deva Khoj Sind" },
	{ "sdc", "Latn" },
	{ "sdh", "Arab" },
	{ "se", "Latn Cyrl Arab" },
	{ "see", "Latn" },
	{ "seh", "Latn" },
	{ "sei", "Latn" },
	{ "sel", "Cyrl" },
	{ "ses", "Latn" },
	{ "sg", "Latn" },
	{ "sga", "Latn Ogam" },
	{ "sgs", "Latn" },
	{ "sh", "Latn Cyrl" },
	{ "shi", "Tfng Latn Arab" },
	{ "shn", "Mymr" },
	{ "shs", "Latn Dupl" },
	{ "shu", "Arab" },
	{ "si", "Sinh" },
	{ "sid", "Latn" },
	{ "sk", "Latn" },
	{ "sl", "Latn" },
	{ "sli", "Latn" },
	{ "sly", "Latn" },
	{ "sm", "Latn" },
	{ "sma", "Latn" },
	{ "smj", "Latn" },
	{ "smn", "Latn" },
	{ "sms", "Latn" },
	{ "sn", "Latn" },
	{ "snk", "Latn" },
	{ "so", "Latn Arab Osma" },
	{ "sog", "Sogd Syrc Mani" },
	{ "son", "Latn Arab" },
	{ "sq", "Latn Elba" },
	{ "sr", "Cyrl Latn" },
	{ "srn", "Latn" },
	{ "srr", "Latn" },
	{ "ss", "Latn" },
	{ "ssy", "Latn" },
	{ "st", "Latn" },
	{ "stq", "Latn" },
	{ "su", "Latn Sund" },
	{ "suk", "Latn" },
	{ "sus", "Latn Arab" },
	{ "sux", "Xsux" },
	{ "sv", "Latn" },
	{ "sw", "Latn" },
	{ "swb", "Arab Latn" },
	{ "swc", "Arab Latn" },
	{ "syc", "Syrc" },
	{ "syr", "Syrc" },
	{ "szl", "Latn" },
	{ "ta", "Taml" },
	{ "tcy", "Knda" },
	{ "te", "Telu" },
	{ "tem", "Latn" },
	{ "teo", "Latn" },
	{ "ter", "Latn" },
	{ "tet", "Latn" },
	{ "tg", "Cyrl Arab Latn" },
	{ "th", "Thai" },
	{ "the", "Deva" },
	{ "ti", "Ethi" },
	{ "tig", "Ethi" },
	{ "tiv", "Latn" },
	{ "tk", "Latn Arab Cyrl" },
	{ "tkl", "Latn" },
	{ "tkr", "Latn Cyrl" },
	{ "tl", "Latn Arab Blis" },
	{ "tlh", "Piqd Latn" },
	{ "tli", "Latn" },
	{ "tly", "Latn Arab Cyrl" },
	{ "tmh", "Latn" },
	{ "tn", "Latn" },
	{ "to", "Latn" },
	{ "tog", "Latn" },
	{ "tok", "Latn" },
	{ "tpi", "Latn" },
	{ "tr", "Latn Arab" },
	{ "tru", "Latn Syrc" },
	{ "trv", "Latn" },
	{ "ts", "Latn" },
	{ "tsd", "Grek" },
	{ "tsi", "Latn" },
	{ "tt", "Cyrl" },
	{ "ttt", "Latn Arab Cyrl" },
	{ "tum", "Latn" },
	{ "tvl", "Latn" },
	{ "tw", "Latn" },
	{ "twq", "Latn" },
	{ "ty", "Latn" },
	{ "tyv", "Cyrl" },
	{ "tzm", "Latn Tfng" },
	{ "udm", "Cyrl Latn" },
	{ "ug", "Arab Cyrl Latn" },
	{ "uga", "Ugar" },
	{ "uk", "Cyrl" },
	{ "umb", "Latn" },
	{ "unm", "Latn" },
	{ "ur", "Arab" },
	{ "uz", "Latn Cyrl Arab" },
	{ "vai", "Vaii Latn" },
	{ "ve", "Latn" },
	{ "vec", "Latn" },
	{ "vep", "Latn" },
	{ "vi", "Latn Hani" },
	{ "vls", "Latn" },
	{ "vmf", "Latn" },
	{ "vo", "Latn" },
	{ "vot", "Latn" },
	{ "vro", "Latn" },
	{ "vun", "Latn" },
	{ "wa", "Latn" },
	{ "wae", "Latn" },
	{ "wal", "Ethi" },
	{ "war", "Latn" },
	{ "was", "Latn" },
	{ "wbp", "Latn" },
	{ "wo", "Latn Arab" },
	{ "wuu", "Hans Hani" },
	{ "xal", "Cyrl" },
	{ "xh", "Latn" },
	{ "xmf", "Geor" },
	{ "xog", "Latn" },
	{ "yao", "Latn" },
	{ "yap", "Latn" },
	{ "yav", "Latn" },
	{ "ybb", "Latn" },
	{ "yi", "Hebr" },
	{ "yo", "Latn" },
	{ "yrl", "Latn" },
	{ "yue", "Hant Hans Hani" },
	{ "yuw", "Latn" },
	{ "za", "Latn Hans Hani" },
	{ "zap", "Latn" },
	{ "zbl", "Blis" },
	{ "zea", "Latn" },
	{ "zen", "Tfng" },
	{ "zgh", "Tfng" },
	{ "zh", "Hans Hant Hani Bopo Latn Phag" },
	{ "zu", "Latn" },
	{ "zun", "Latn" },
	{ "zza", "Latn" },
	{ nullptr, nullptr },
};

// Additional regional variants.
// Variant name, supported languages.

static const char *locale_variants[][2] = {
	{ "valencia", "ca" },
	{ "iqtelif", "tt" },
	{ "saaho", "aa" },
	{ "tradnl", "es" },
	{ nullptr, nullptr },
};

// Script names and codes (excludes typographic variants, special codes, reserved codes and aliases for combined scripts).
// Reference:
// - https://en.wikipedia.org/wiki/ISO_15924

static const char *script_list[][2] = {
	{ "Adlam", "Adlm" },
	{ "Afaka", "Afak" },
	{ "Caucasian Albanian", "Aghb" },
	{ "Ahom", "Ahom" },
	{ "Arabic", "Arab" },
	{ "Imperial Aramaic", "Armi" },
	{ "Armenian", "Armn" },
	{ "Avestan", "Avst" },
	{ "Balinese", "Bali" },
	{ "Bamum", "Bamu" },
	{ "Bassa Vah", "Bass" },
	{ "Batak", "Batk" },
	{ "Bengali", "Beng" },
	{ "Bhaiksuki", "Bhks" },
	{ "Blissymbols", "Blis" },
	{ "Bopomofo", "Bopo" },
	{ "Brahmi", "Brah" },
	{ "Braille", "Brai" },
	{ "Buginese", "Bugi" },
	{ "Buhid", "Buhd" },
	{ "Chakma", "Cakm" },
	{ "Unified Canadian Aboriginal", "Cans" },
	{ "Carian", "Cari" },
	{ "Cham", "Cham" },
	{ "Cherokee", "Cher" },
	{ "Chorasmian", "Chrs" },
	{ "Cirth", "Cirt" },
	{ "Coptic", "Copt" },
	{ "Cypro-Minoan", "Cpmn" },
	{ "Cypriot", "Cprt" },
	{ "Cyrillic", "Cyrl" },
	{ "Devanagari", "Deva" },
	{ "Dives Akuru", "Diak" },
	{ "Dogra", "Dogr" },
	{ "Deseret", "Dsrt" },
	{ "Duployan", "Dupl" },
	{ "Egyptian demotic", "Egyd" },
	{ "Egyptian hieratic", "Egyh" },
	{ "Egyptian hieroglyphs", "Egyp" },
	{ "Elbasan", "Elba" },
	{ "Elymaic", "Elym" },
	{ "Ethiopic", "Ethi" },
	{ "Khutsuri", "Geok" },
	{ "Georgian", "Geor" },
	{ "Glagolitic", "Glag" },
	{ "Gunjala Gondi", "Gong" },
	{ "Masaram Gondi", "Gonm" },
	{ "Gothic", "Goth" },
	{ "Grantha", "Gran" },
	{ "Greek", "Grek" },
	{ "Gujarati", "Gujr" },
	{ "Gurmukhi", "Guru" },
	{ "Hangul", "Hang" },
	{ "Han", "Hani" },
	{ "Hanunoo", "Hano" },
	{ "Simplified Han", "Hans" },
	{ "Traditional Han", "Hant" },
	{ "Hatran", "Hatr" },
	{ "Hebrew", "Hebr" },
	{ "Hiragana", "Hira" },
	{ "Anatolian Hieroglyphs", "Hluw" },
	{ "Pahawh Hmong", "Hmng" },
	{ "Nyiakeng Puachue Hmong", "Hmnp" },
	{ "Old Hungarian", "Hung" },
	{ "Indus", "Inds" },
	{ "Old Italic", "Ital" },
	{ "Javanese", "Java" },
	{ "Jurchen", "Jurc" },
	{ "Kayah Li", "Kali" },
	{ "Katakana", "Kana" },
	{ "Kawi", "Kawi" },
	{ "Kharoshthi", "Khar" },
	{ "Khmer", "Khmr" },
	{ "Khojki", "Khoj" },
	{ "Khitan large script", "Kitl" },
	{ "Khitan small script", "Kits" },
	{ "Kannada", "Knda" },
	{ "Kpelle", "Kpel" },
	{ "Kaithi", "Kthi" },
	{ "Tai Tham", "Lana" },
	{ "Lao", "Laoo" },
	{ "Latin", "Latn" },
	{ "Leke", "Leke" },
	{ "Lepcha", "Lepc" },
	{ "Limbu", "Limb" },
	{ "Linear A", "Lina" },
	{ "Linear B", "Linb" },
	{ "Lisu", "Lisu" },
	{ "Loma", "Loma" },
	{ "Lycian", "Lyci" },
	{ "Lydian", "Lydi" },
	{ "Mahajani", "Mahj" },
	{ "Makasar", "Maka" },
	{ "Mandaic", "Mand" },
	{ "Manichaean", "Mani" },
	{ "Marchen", "Marc" },
	{ "Mayan Hieroglyphs", "Maya" },
	{ "Medefaidrin", "Medf" },
	{ "Mende Kikakui", "Mend" },
	{ "Meroitic Cursive", "Merc" },
	{ "Meroitic Hieroglyphs", "Mero" },
	{ "Malayalam", "Mlym" },
	{ "Modi", "Modi" },
	{ "Mongolian", "Mong" },
	{ "Moon", "Moon" },
	{ "Mro", "Mroo" },
	{ "Meitei Mayek", "Mtei" },
	{ "Multani", "Mult" },
	{ "Myanmar / Burmese", "Mymr" },
	{ "Nag Mundari", "Nagm" },
	{ "Nandinagari", "Nand" },
	{ "Old North Arabian", "Narb" },
	{ "Nabataean", "Nbat" },
	{ "Newa", "Newa" },
	{ "Naxi Dongba", "Nkdb" },
	{ "Nakhi Geba", "Nkgb" },
	{ "N'ko", "Nkoo" },
	{ "Nüshu", "Nshu" },
	{ "Ogham", "Ogam" },
	{ "Ol Chiki", "Olck" },
	{ "Old Turkic", "Orkh" },
	{ "Oriya", "Orya" },
	{ "Osage", "Osge" },
	{ "Osmanya", "Osma" },
	{ "Old Uyghur", "Ougr" },
	{ "Palmyrene", "Palm" },
	{ "Pau Cin Hau", "Pauc" },
	{ "Proto-Cuneiform", "Pcun" },
	{ "Proto-Elamite", "Pelm" },
	{ "Old Permic", "Perm" },
	{ "Phags-pa", "Phag" },
	{ "Inscriptional Pahlavi", "Phli" },
	{ "Psalter Pahlavi", "Phlp" },
	{ "Book Pahlavi", "Phlv" },
	{ "Phoenician", "Phnx" },
	{ "Klingon", "Piqd" },
	{ "Miao", "Plrd" },
	{ "Inscriptional Parthian", "Prti" },
	{ "Proto-Sinaitic", "Psin" },
	{ "Ranjana", "Ranj" },
	{ "Rejang", "Rjng" },
	{ "Hanifi Rohingya", "Rohg" },
	{ "Rongorongo", "Roro" },
	{ "Runic", "Runr" },
	{ "Samaritan", "Samr" },
	{ "Sarati", "Sara" },
	{ "Old South Arabian", "Sarb" },
	{ "Saurashtra", "Saur" },
	{ "SignWriting", "Sgnw" },
	{ "Shavian", "Shaw" },
	{ "Sharada", "Shrd" },
	{ "Shuishu", "Shui" },
	{ "Siddham", "Sidd" },
	{ "Khudawadi", "Sind" },
	{ "Sinhala", "Sinh" },
	{ "Sogdian", "Sogd" },
	{ "Old Sogdian", "Sogo" },
	{ "Sora Sompeng", "Sora" },
	{ "Soyombo", "Soyo" },
	{ "Sundanese", "Sund" },
	{ "Syloti Nagri", "Sylo" },
	{ "Syriac", "Syrc" },
	{ "Tagbanwa", "Tagb" },
	{ "Takri", "Takr" },
	{ "Tai Le", "Tale" },
	{ "New Tai Lue", "Talu" },
	{ "Tamil", "Taml" },
	{ "Tangut", "Tang" },
	{ "Tai Viet", "Tavt" },
	{ "Telugu", "Telu" },
	{ "Tengwar", "Teng" },
	{ "Tifinagh", "Tfng" },
	{ "Tagalog", "Tglg" },
	{ "Thaana", "Thaa" },
	{ "Thai", "Thai" },
	{ "Tibetan", "Tibt" },
	{ "Tirhuta", "Tirh" },
	{ "Tangsa", "Tnsa" },
	{ "Toto", "Toto" },
	{ "Ugaritic", "Ugar" },
	{ "Vai", "Vaii" },
	{ "Visible Speech", "Visp" },
	{ "Vithkuqi", "Vith" },
	{ "Warang Citi", "Wara" },
	{ "Wancho", "Wcho" },
	{ "Woleai", "Wole" },
	{ "Old Persian", "Xpeo" },
	{ "Cuneiform", "Xsux" },
	{ "Yezidi", "Yezi" },
	{ "Yi", "Yiii" },
	{ "Zanabazar Square", "Zanb" },
	{ nullptr, nullptr }
};

// Plural rules.
// Reference:
// - https://cgit.git.savannah.gnu.org/cgit/gettext.git/tree/gettext-tools/src/plural-table.c
// - https://github.com/unicode-org/cldr/blob/release-47/common/supplemental/plurals.xml
static const char *plural_rules[][2] = {
	{ "bm bo dz hnj id ig ii in ja jbo jv jw kde kea km ko lkt lo ms my nqo osa root sah ses sg su th to tpi vi wo yo yue zh", "nplurals=1; plural=0;" },
	{ "af an asa ast az bal bem bez bg brx ca ce cgg chr ckb da de dv ee el en eo es et eu fi fo fur fy gl gsw ha haw he hu ia io it jgo ji jmc ka kaj kcg kk kkj kl ks ksb ku ky lb lg lij mas mgo ml mn mr nah nb nd ne nl nn nnh no nr ny nyn om or os pap ps pt rm rof rwk saq sc sd sdh seh sn so sq ss ssy st sv sw syr ta te teo tig tk tn tr ts ug ur uz ve vo vun wae xh xog yi", "nplurals=2; plural=(n != 1);" },
	{ "ak bho csw ff fr guw hy kab ln mg nso pa pt_BR si ti wa", "nplurals=2; plural=(n > 1);" },
	{ "is mk", "nplurals=2; plural=(n%10==1 && n%100!=11);" },
	{ "tzm", "nplurals=2; plural=(n<=1 || (n>=11 && n<=99));" },
	{ "am as bn doi fa gu hi kn pcm zu", "nplurals=2; plural=(n==0 || n==1);" },
	{ "ceb fil tl", "nplurals=2; plural=(n==1 || n==2 || n==3 || (n%10!=4 && n%10!=6 && n%10!=9));" },
	{ "prg", "nplurals=3; plural=(n%10==0 || (n%100>=11 && n%100<=19) ? 0 : n%10==1 && n%100!=11 ? 1 : 2);" },
	{ "lv", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n != 0 ? 1 : 2);" },
	{ "lt", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && (n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "be hr ru sr uk", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "bs sh", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2);" },
	{ "lag", "nplurals=3; plural=(n==0 ? 0 : (n==0 || n==1) && n!=0 ? 1 : 2);" },
	{ "blo ksh", "nplurals=3; plural=(n==0 ? 0 : n==1 ? 1 : 2);" },
	{ "shi", "nplurals=3; plural=(n==0 || n==1 ? 0 : n>=2 && n<=10 ? 1 : 2);" },
	{ "pl", "nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "mo", "nplurals=3; plural=(n==1 ? 0 : n==0 || (n!=1 && n%100>=1 && n%100<=19) ? 1 : 2);" },
	{ "iu iw naq sat se sma smi smj smn sms", "nplurals=3; plural=(n==1 ? 0 : n==2 ? 1 : 2);" },
	{ "cs sk", "nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;" },
	{ "ro", "nplurals=3; plural=n==1 ? 0 : (n==0 || (n%100 > 0 && n%100 < 20)) ? 1 : 2;" },
	{ "ga", "nplurals=3; plural=n==1 ? 0 : n==2 ? 1 : 2;" },
	{ "sl", "nplurals=4; plural=(n%100==1 ? 0 : n%100==2 ? 1 : n%100==3 || n%100==4 ? 2 : 3);" },
	{ "dsb hsb", "nplurals=4; plural=(n%100==1 ? 0 : n%100==2 ? 1 : n%100>=3 && n%100<=4 ? 2 : 3);" },
	{ "gv", "nplurals=4; plural=(n%10==1 ? 0 : n%10==2 ? 1 : n%100==0 || n%100==20 || n%100==40 || n%100==60 || n%100==80 ? 2 : 3);" },
	{ "gd", "nplurals=4; plural=(n==1 || n==11 ? 0 : n==2 || n==12 ? 1 : (n>=3 && n<=10) || (n>=13 && n<=19) ? 2 : 3);" },
	{ "br", "nplurals=5; plural=(n%10==1 && n%100!=11 && n%100!=71 && n%100!=91 ? 0 : n%10==2 && n%100!=12 && n%100!=72 && n%100!=92 ? 1 : ((n%10>=3 && n%10<=4) || n%10==9) && (n%100<10 || n%100>19) && (n%100<70 || n%100>79) && (n%100<90 || n%100>99) ? 2 : n!=0 && n%1000000==0 ? 3 : 4);" },
	{ "mt", "nplurals=5; plural=(n==1 ? 0 : n==2 ? 1 : n==0 || (n%100>=3 && n%100<=10) ? 2 : n%100>=11 && n%100<=19 ? 3 : 4);" },
	{ "kw", "nplurals=6; plural=(n==0 ? 0 : n==1 ? 1 : n%100==2 || n%100==22 || n%100==42 || n%100==62 || n%100==82 || (n%1000==0 && ((n%100000>=1000 && n%100000<=20000) || n%100000==40000 || n%100000==60000 || n%100000==80000)) || (n!=0 && n%1000000==100000) ? 2 : n%100==3 || n%100==23 || n%100==43 || n%100==63 || n%100==83 ? 3 : n!=1 && (n%100==1 || n%100==21 || n%100==41 || n%100==61 || n%100==81) ? 4 : 5);" },
	{ "ar ars", "nplurals=6; plural=(n==0 ? 0 : n==1 ? 1 : n==2 ? 2 : n%100>=3 && n%100<=10 ? 3 : n%100>=11 && n%100<=99 ? 4 : 5);" },
	{ "cy", "nplurals=6; plural=(n==0 ? 0 : n==1 ? 1 : n==2 ? 2 : n==3 ? 3 : n==6 ? 4 : 5);" },
	{ nullptr, nullptr }
};

using NumSystemData = std::tuple<const char *, const char32_t *, const char32_t *, const char32_t *, const char32_t *>;
static const NumSystemData num_system_data[] = {
	// Eastern Arabic numerals.
	{ "ar ar_AE ar_BH ar_DJ ar_EG ar_ER ar_IL ar_IQ ar_JO ar_KM ar_KW ar_LB ar_MR ar_OM ar_PS ar_QA ar_SA ar_SD ar_SO ar_SS ar_SY ar_TD ar_YE ckb ckb_IQ ckb_IR sd sd_PK sd_Arab sd_Arab_PK", U"٠١٢٣٤٥٦٧٨٩٫", U"٪", U"اس", U"اس" },
	// Persian and Urdu numerals.
	{ "fa fa_AF fa_IR ks ks_IN ks_Arab ks_Arab_IN lrc lrc_IQ lrc_IR mzn mzn_IR pa_PK pa_Arab pa_Arab_PK ps ps_AF ps_PK ur_IN uz_AF uz_Arab uz_Arab_AF", U"۰۱۲۳۴۵۶۷۸۹٫", U"٪", U"اس", U"اس" },
	// Bengali numerals.
	{ "as as_IN bn bn_BD bn_IN mni mni_IN mni_Beng mni_Beng_IN", U"০১২৩৪৫৬৭৮৯.", U"%", U"e", U"E" },
	// Devanagari numerals.
	{ "mr mr_IN ne ne_IN ne_NP sa sa_IN", U"०१२३४५६७८९.", U"%", U"e", U"E" },
	// Dzongkha numerals.
	{ "dz dz_BT", U"༠༡༢༣༤༥༦༧༨༩.", U"%", U"e", U"E" },
	// Santali numerals.
	{ "sat sat_IN sat_Olck sat_Olck_IN", U"᱐᱑᱒᱓᱔᱕᱖᱗᱘᱙.", U"%", U"e", U"E" },
	// Burmese numerals.
	{ "my my_MM", U"၀၁၂၃၄၅၆၇၈၉.", U"%", U"e", U"E" },
	// Chakma numerals.
	{ "ccp ccp_BD ccp_IN", U"𑄶𑄷𑄸𑄹𑄺𑄻𑄼𑄽𑄾𑄿.", U"%", U"e", U"E" },
	// Adlam numerals.
	{ "ff ff_Adlm_BF ff_Adlm_CM ff_Adlm_GH ff_Adlm_GM ff_Adlm_GN ff_Adlm_GW ff_Adlm_LR ff_Adlm_MR ff_Adlm_NE ff_Adlm_NG ff_Adlm_SL ff_Adlm_SN", U"𞥐𞥑𞥒𞥓𞥔𞥕𞥖𞥗𞥘𞥙.", U"%", U"𞤉", U"𞤉" },
	// End sentinel.
	{ nullptr, nullptr, nullptr, nullptr, nullptr }
};

// --- translation_server.compat.inc ---
/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef DISABLE_DEPRECATED

String TranslationServer::_standardize_locale_bind_compat_98972(const String& p_locale)
{
	return standardize_locale(p_locale, false);
}

void TranslationServer::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

void TranslationServer::init_locale_info()
{
	// Init locale info.
	language_map.clear();
	int idx = 0;
	while (language_list[idx][0] != nullptr) {
		language_map[language_list[idx][0]] = String::utf8(language_list[idx][1]);
		idx++;
	}

	// Init locale-script map.
	locale_script_info.clear();
	idx = 0;
	while (locale_scripts[idx][0] != nullptr) {
		LocaleScriptInfo info;
		info.first.first = locale_scripts[idx][0];
		info.first.second = locale_scripts[idx][1];
		info.second.first = locale_scripts[idx][2];
		Vector<String> supported_countries = String(locale_scripts[idx][3]).split(",", false);
		for (int i = 0; i < supported_countries.size(); i++) {
			info.second.second.insert(supported_countries[i]);
		}
		locale_script_info.push_back(info);
		idx++;
	}

	// Init supported script list.
	script_map.clear();
	idx = 0;
	while (script_list[idx][0] != nullptr) {
		script_map[script_list[idx][1]] = String::utf8(script_list[idx][0]);
		idx++;
	}

	// Init regional variant map.
	variant_map.clear();
	idx = 0;
	while (locale_variants[idx][0] != nullptr) {
		variant_map[locale_variants[idx][0]] = locale_variants[idx][1];
		idx++;
	}

	// Init locale renames.
	locale_rename_map.clear();
	idx = 0;
	while (locale_renames[idx][0] != nullptr) {
		if (!String(locale_renames[idx][1]).is_empty()) {
			locale_rename_map[locale_renames[idx][0]] = locale_renames[idx][1];
		}
		idx++;
	}

	// Init locale scripts.
	language_script_map.clear();
	idx = 0;
	while (language_script_list[idx][0] != nullptr) {
		HashSet<String>& set = language_script_map[language_script_list[idx][0]];
		Vector<String> scripts = String(language_script_list[idx][1]).split(" ");
		for (const String& s : scripts) {
			set.insert(s);
		}
		idx++;
	}

	// Init country names.
	country_name_map.clear();
	idx = 0;
	while (country_names[idx][0] != nullptr) {
		country_name_map[String(country_names[idx][0])] = String::utf8(country_names[idx][1]);
		idx++;
	}

	// Init country renames.
	country_rename_map.clear();
	idx = 0;
	while (country_renames[idx][0] != nullptr) {
		if (!String(country_renames[idx][1]).is_empty()) {
			country_rename_map[country_renames[idx][0]] = country_renames[idx][1];
		}
		idx++;
	}

	// Init plural rules.
	plural_rules_map.clear();
	idx = 0;
	while (plural_rules[idx][0] != nullptr) {
		const Vector<String> rule_locs = String(plural_rules[idx][0]).split(" ");
		const String rule = String(plural_rules[idx][1]);
		for (const String& l : rule_locs) {
			plural_rules_map[l] = rule;
		}
		idx++;
	}

	// Init number systems.
	num_system_map.clear();
	idx = 0;
	while (std::get<0>(num_system_data[idx]) != nullptr) {
		const NumSystemData& nsd = num_system_data[idx];

		// These fields must not be empty.
		DEV_ASSERT(std::get<2>(nsd) && std::get<2>(nsd)[0] != '\0');
		DEV_ASSERT(std::get<1>(nsd) && std::get<1>(nsd)[0] != '\0');
		DEV_ASSERT(std::get<3>(nsd) && std::get<3>(nsd)[0] != '\0');
		DEV_ASSERT(std::get<4>(nsd) && std::get<4>(nsd)[0] != '\0');
		DEV_ASSERT(strlen(std::get<1>(nsd)) == 11);

		const Vector<String> locales = String(std::get<0>(nsd)).split(" ");
		for (const String& l : locales) {
			num_system_map[l] = idx;
		}
		idx++;
	}
}

TranslationServer::Locale::operator String() const
{
	String out = language;
	if (!script.is_empty()) {
		out = out + "_" + script;
	}
	if (!country.is_empty()) {
		out = out + "_" + country;
	}
	if (!variant.is_empty()) {
		out = out + "_" + variant;
	}
	return out;
}

TranslationServer::Locale::Locale(
	const String& p_locale, bool p_add_defaults)
{
	// Replaces '-' with '_' for macOS style locales.
	String univ_locale = p_locale.replace_char('-', '_');

	// Extract locale elements.
	Vector<String> locale_elements = univ_locale.get_slicec('@', 0).split("_");
	language = locale_elements[0];
	if (locale_elements.size() >= 2) {
		if (locale_elements[1].length() == 4 && is_ascii_upper_case(locale_elements[1][0]) &&
			is_ascii_lower_case(locale_elements[1][1]) &&
			is_ascii_lower_case(locale_elements[1][2]) &&
			is_ascii_lower_case(locale_elements[1][3])) {
			script = locale_elements[1];
		}
		if (locale_elements[1].length() == 2 && is_ascii_upper_case(locale_elements[1][0]) &&
			is_ascii_upper_case(locale_elements[1][1])) {
			country = locale_elements[1];
		}
	}
	if (locale_elements.size() >= 3) {
		if (locale_elements[2].length() == 2 && is_ascii_upper_case(locale_elements[2][0]) &&
			is_ascii_upper_case(locale_elements[2][1])) {
			country = locale_elements[2];
		}
		else if (TranslationServer::variant_map.has(locale_elements[2].to_lower()) &&
				   TranslationServer::variant_map[locale_elements[2].to_lower()] == language) {
			variant = locale_elements[2].to_lower();
		}
	}
	if (locale_elements.size() >= 4) {
		if (TranslationServer::variant_map.has(locale_elements[3].to_lower()) &&
			TranslationServer::variant_map[locale_elements[3].to_lower()] == language) {
			variant = locale_elements[3].to_lower();
		}
	}

	// Try extract script and variant from the extra part.
	Vector<String> script_extra = univ_locale.get_slicec('@', 1).split(";");
	for (int i = 0; i < script_extra.size(); i++) {
		if (script_extra[i].to_lower() == "cyrillic") {
			script = "Cyrl";
			break;
		}
		else if (script_extra[i].to_lower() == "latin") {
			script = "Latn";
			break;
		}
		else if (script_extra[i].to_lower() == "devanagari") {
			script = "Deva";
			break;
		}
		else if (TranslationServer::variant_map.has(script_extra[i].to_lower()) &&
				   TranslationServer::variant_map[script_extra[i].to_lower()] == language) {
			variant = script_extra[i].to_lower();
		}
	}

	// Handles known non-ISO language names used e.g. on Windows.
	if (TranslationServer::locale_rename_map.has(language)) {
		language = TranslationServer::locale_rename_map[language];
	}

	// Handle country renames.
	if (TranslationServer::country_rename_map.has(country)) {
		country = TranslationServer::country_rename_map[country];
	}

	// Remove unsupported script codes.
	if (!TranslationServer::script_map.has(script)) {
		script = "";
	}

	// Add script code base on language and country codes for some ambiguous cases.
	if (p_add_defaults) {
		if (script.is_empty()) {
			for (int i = 0; i < TranslationServer::locale_script_info.size(); i++) {
				const LocaleScriptInfo& info = TranslationServer::locale_script_info[i];
				if (info.first.first == language) {
					if (country.is_empty() || info.second.second.has(country)) {
						script = info.first.second;
						break;
					}
				}
			}
		}
		if (!script.is_empty() && country.is_empty()) {
			// Add conntry code based on script for some ambiguous cases.
			for (int i = 0; i < TranslationServer::locale_script_info.size(); i++) {
				const LocaleScriptInfo& info = TranslationServer::locale_script_info[i];
				if (info.first.first == language && info.first.second == script) {
					country = info.second.first;
					break;
				}
			}
		}
	}
}

String TranslationServer::format_number(const String& p_string, const String& p_locale)
{
	ERR_FAIL_COND_V(p_locale.is_empty(), p_string);
	if (!num_system_map.has(p_locale)) {
		return p_string;
	}

	int index = num_system_map[p_locale];
	const NumSystemData& nsd = num_system_data[index];

	String res = p_string;
	res = res.replace("e", std::get<3>(nsd));
	res = res.replace("E", std::get<4>(nsd));
	char32_t* res_data = res.ptrw();
	for (int j = 0; j < res.length(); j++) {
		if (res_data[j] >= 0x30 && res_data[j] <= 0x39) {
			res_data[j] = std::get<1>(nsd)[res_data[j] - 0x30];
		}
		else if (res_data[j] == '.' || res_data[j] == ',') {
			res_data[j] = std::get<1>(nsd)[10];
		}
	}
	return res;
}

String TranslationServer::parse_number(const String& p_string, const String& p_locale)
{
	ERR_FAIL_COND_V(p_locale.is_empty(), p_string);
	if (!num_system_map.has(p_locale)) {
		return p_string;
	}

	int index = num_system_map[p_locale];
	const NumSystemData& nsd = num_system_data[index];

	String res = p_string;
	res = res.replace(std::get<3>(nsd), "e");
	res = res.replace(std::get<4>(nsd), "E");
	char32_t* res_data = res.ptrw();
	for (int j = 0; j < res.length(); j++) {
		if (res_data[j] == std::get<1>(nsd)[10]) {
			res_data[j] = '.';
		}
		else {
			for (int k = 0; k < 10; k++) {
				if (res_data[j] == std::get<1>(nsd)[k]) {
					res_data[j] = 0x30 + k;
				}
			}
		}
	}
	return res;
}

String TranslationServer::get_percent_sign(const String& p_locale)
{
	ERR_FAIL_COND_V(p_locale.is_empty(), "%");
	if (!num_system_map.has(p_locale)) {
		return "%";
	}

	int index = num_system_map[p_locale];
	return std::get<2>(num_system_data[index]);
}

String TranslationServer::standardize_locale(const String& p_locale, bool p_add_defaults)
{
	return Locale(p_locale, p_add_defaults).operator String();
}

int TranslationServer::compare_locales(const String& p_locale_a, const String& p_locale_b)
{
	if (p_locale_a == p_locale_b) {
		// Exact match.
		return 10;
	}

	const String cache_key = p_locale_a + "|" + p_locale_b;
	const int* cached_result = locale_compare_cache.getptr(cache_key);
	if (cached_result) {
		return *cached_result;
	}

	Locale locale_a = Locale(p_locale_a, true);
	Locale locale_b = Locale(p_locale_b, true);

	if (locale_a == locale_b) {
		// Exact match.
		locale_compare_cache.insert(cache_key, 10);
		return 10;
	}

	if (locale_a.language != locale_b.language) {
		// No match.
		locale_compare_cache.insert(cache_key, 0);
		return 0;
	}

	// Matching language, both locales have extra parts. Compare the
	// remaining elements. If both elements are non-empty, check the
	// match to increase or decrease the score. If either element or
	// both are empty, leave the score as is.
	int score = 5;
	if (!locale_a.script.is_empty() && !locale_b.script.is_empty()) {
		if (locale_a.script == locale_b.script) {
			score++;
		}
		else {
			score--;
		}
	}
	if (!locale_a.country.is_empty() && !locale_b.country.is_empty()) {
		if (locale_a.country == locale_b.country) {
			score++;
		}
		else {
			score--;
		}
	}
	if (!locale_a.variant.is_empty() && !locale_b.variant.is_empty()) {
		if (locale_a.variant == locale_b.variant) {
			score++;
		}
		else {
			score--;
		}
	}

	locale_compare_cache.insert(cache_key, score);
	return score;
}

String TranslationServer::get_locale_name(const String& p_locale)
{
	String lang_name, script_name, country_name;
	Vector<String> locale_elements = standardize_locale(p_locale).split("_");
	lang_name = locale_elements[0];
	if (locale_elements.size() >= 2) {
		if (locale_elements[1].length() == 4 && is_ascii_upper_case(locale_elements[1][0]) &&
			is_ascii_lower_case(locale_elements[1][1]) &&
			is_ascii_lower_case(locale_elements[1][2]) &&
			is_ascii_lower_case(locale_elements[1][3])) {
			script_name = locale_elements[1];
		}
		if (locale_elements[1].length() == 2 && is_ascii_upper_case(locale_elements[1][0]) &&
			is_ascii_upper_case(locale_elements[1][1])) {
			country_name = locale_elements[1];
		}
	}
	if (locale_elements.size() >= 3) {
		if (locale_elements[2].length() == 2 && is_ascii_upper_case(locale_elements[2][0]) &&
			is_ascii_upper_case(locale_elements[2][1])) {
			country_name = locale_elements[2];
		}
	}

	String name = get_language_name(lang_name);
	if (!script_name.is_empty()) {
		name = name + " (" + get_script_name(script_name) + ")";
	}
	if (!country_name.is_empty()) {
		name = name + ", " + get_country_name(country_name);
	}
	return name;
}

String TranslationServer::get_plural_rules(const String& p_locale)
{
	const String* rule = plural_rules_map.getptr(p_locale);
	if (rule) {
		return *rule;
	}

	Locale l = Locale(p_locale, false);
	if (!l.country.is_empty()) {
		rule = plural_rules_map.getptr(l.language + "_" + l.country);
		if (rule) {
			return *rule;
		}
	}
	rule = plural_rules_map.getptr(l.language);
	if (rule) {
		return *rule;
	}
	return String();
}

Vector<String> TranslationServer::get_all_languages()
{
	Vector<String> languages;

	for (const KeyValue<String, String>& E : language_map) {
		languages.push_back(E.key);
	}

	return languages;
}

String TranslationServer::get_language_name(const String& p_language)
{
	if (language_map.has(p_language)) {
		return language_map[p_language];
	}
	else {
		return p_language;
	}
}

Vector<String> TranslationServer::get_all_scripts()
{
	Vector<String> scripts;

	for (const KeyValue<String, String>& E : script_map) {
		scripts.push_back(E.key);
	}

	return scripts;
}

String TranslationServer::get_script_name(const String& p_script)
{
	if (script_map.has(p_script)) {
		return script_map[p_script];
	}
	else {
		return p_script;
	}
}

Vector<String> TranslationServer::get_all_countries()
{
	Vector<String> countries;

	for (const KeyValue<String, String>& E : country_name_map) {
		countries.push_back(E.key);
	}

	return countries;
}

String TranslationServer::get_country_name(const String& p_country)
{
	if (country_name_map.has(p_country)) {
		return country_name_map[p_country];
	}
	else {
		return p_country;
	}
}

void TranslationServer::set_locale(const String& p_locale)
{
	ERR_FAIL_COND_MSG(p_locale.is_empty(), "Locale cannot be an empty string.");

	String new_locale = standardize_locale(p_locale);
	if (locale == new_locale) {
		return;
	}

	locale = new_locale;
	ResourceLoader::reload_translation_remaps();
}

String TranslationServer::get_locale() { return locale; }

void TranslationServer::set_fallback_allowed(const bool& p_allow) { allow_fallback = p_allow; }

bool TranslationServer::is_fallback_allowed() { return allow_fallback; }

void TranslationServer::set_fallback_locale(const String& p_locale) { fallback = p_locale; }

String TranslationServer::get_fallback_locale() { return fallback; }

bool TranslationServer::is_script_suppored_by_locale(
	const String& p_locale, const String& p_script)
{
	Locale l = Locale(p_locale, true);
	if (l.script == p_script) {
		return true;
	}
	if (!language_script_map.has(l.language)) {
		return false;
	}
	return language_script_map[l.language].has(p_script);
}

PackedStringArray TranslationServer::get_loaded_locales()
{
	return main_domain->get_loaded_locales();
}

void TranslationServer::add_translation(const Ref<Translation>& p_translation)
{
	main_domain->add_translation(p_translation);
}

void TranslationServer::remove_translation(const Ref<Translation>& p_translation)
{
	main_domain->remove_translation(p_translation);
}

#ifndef DISABLE_DEPRECATED
Ref<Translation> TranslationServer::get_translation_object(const String& p_locale)
{
	return main_domain->get_translation_object(p_locale);
}
#endif

bool TranslationServer::has_translation(const Ref<Translation>& p_translation)
{
	return main_domain->has_translation(p_translation);
}

bool TranslationServer::has_translation_for_locale(const String& p_locale, bool p_exact)
{
	return main_domain->has_translation_for_locale(p_locale, p_exact);
}

void TranslationServer::clear() { main_domain->clear(); }

String TranslationServer::translate(
	const String& p_message, const String& p_context)
{
	return main_domain->translate(p_message, p_context);
}

String TranslationServer::translate_plural(const String& p_message,
	const String& p_message_plural, int p_n, const String& p_context)
{
	return main_domain->translate_plural(p_message, p_message_plural, p_n, p_context);
}

bool TranslationServer::has_domain(const String& p_domain)
{
	if (p_domain == String()) {
		return true;
	}
	return custom_domains.has(p_domain);
}

Ref<TranslationDomain> TranslationServer::get_or_add_domain(const String& p_domain)
{
	if (p_domain == String()) {
		return main_domain;
	}
	const Ref<TranslationDomain>* domain = custom_domains.getptr(p_domain);
	if (domain) {
		if (domain->is_valid()) {
			return *domain;
		}
		ERR_PRINT("Bug (please report): Found invalid translation domain.");
	}
	Ref<TranslationDomain> new_domain = memnew(TranslationDomain);
	custom_domains[p_domain] = new_domain;
	return new_domain;
}

void TranslationServer::remove_domain(const String& p_domain)
{
	ERR_FAIL_COND_MSG(p_domain == String(), "Cannot remove main translation domain.");
	custom_domains.erase(p_domain);
}

String TranslationServer::get_tool_locale()
{
#ifdef TOOLS_ENABLED
	if (Engine::is_editor_hint() ||
		Engine::is_project_manager_hint()) {
		if (editor_domain->has_translation_for_locale(locale, true)) {
			return locale;
		}
		return "en";
	}
#endif

	Ref<Translation> res;
	int best_score = 0;

	for (const Ref<Translation>& E : main_domain->get_translations()) {
		int score = TranslationServer::compare_locales(locale, E->get_locale());
		if (score > 0 && score >= best_score) {
			res = E;
			best_score = score;
			if (score == 10) {
				return locale; // Exact match.
			}
		}
	}
	return res.is_valid() ? res->get_locale() : fallback;
}

bool TranslationServer::is_pseudolocalization_enabled()
{
	return main_domain->is_pseudolocalization_enabled();
}

void TranslationServer::set_pseudolocalization_enabled(bool p_enabled)
{
	main_domain->set_pseudolocalization_enabled(p_enabled);

	ResourceLoader::reload_translation_remaps();
}

String TranslationServer::pseudolocalize(const String& p_message)
{
	return main_domain->pseudolocalize(p_message);
}

void TranslationServer::load_project_translations(Ref<TranslationDomain> p_domain)
{
	DEV_ASSERT(p_domain.is_valid());

	p_domain->clear();
	const String prop = "internationalization/locale/translations";
	if (!ProjectSettings::has_setting(prop)) {
		return;
	}
}
void TranslationServer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options) {}

void TranslationServer::initialize()
{
	if (_initialized) {
		return;
	}
	_initialized = true;
	locale = "en";
	allow_fallback = true;
	fallback = String();

	main_domain.instantiate();

#ifdef TOOLS_ENABLED
	editor_domain = get_or_add_domain("godot.editor");
	property_domain = get_or_add_domain("godot.properties");
	doc_domain = get_or_add_domain("godot.documentation");
#endif // TOOLS_ENABLED

	init_locale_info();
}

void TranslationServer::finalize()
{
	if (!_initialized) {
		return;
	}
	main_domain.unref();
#ifdef TOOLS_ENABLED
	editor_domain.unref();
	property_domain.unref();
	doc_domain.unref();
#endif // TOOLS_ENABLED
	custom_domains = HashMap<String, Ref<TranslationDomain>>();
	locale_compare_cache = HashMap<String, int>();
	locale = String();
	fallback = String();
	_initialized = false;
}

void TranslationServer::setup() {}

void NodePath::_update_hash_cache() const
{
	String path = get_concatenated_names();
	String subpath = get_concatenated_subnames();
	uint32_t hash =
		HashMapHasherDefault::hash(Pair<const String&, const String&>(path, subpath));
	std::get<7>(*data) = is_absolute() ? hash : ~hash;
	std::get<6>(*data) = true;
}

void NodePath::prepend_period()
{
	if (std::get<1>(*data).size() && std::get<1>(*data)[0] != ".") {
		_copy_on_write();
		std::get<1>(*data).insert(0, ".");
		std::get<3>(*data) = String();
		std::get<6>(*data) = false;
	}
}

bool NodePath::is_absolute() const
{
	if (!data) {
		return false;
	}

	return std::get<5>(*data);
}

int NodePath::get_name_count() const
{
	if (!data) {
		return 0;
	}

	return std::get<1>(*data).size();
}

String NodePath::get_name(int p_idx) const
{
	ERR_FAIL_NULL_V(data, String());
	ERR_FAIL_INDEX_V(p_idx, std::get<1>(*data).size(), String());
	return std::get<1>(*data)[p_idx];
}

int NodePath::get_subname_count() const
{
	if (!data) {
		return 0;
	}

	return std::get<2>(*data).size();
}

String NodePath::get_subname(int p_idx) const
{
	ERR_FAIL_NULL_V(data, String());
	ERR_FAIL_INDEX_V(p_idx, std::get<2>(*data).size(), String());
	return std::get<2>(*data)[p_idx];
}

int NodePath::get_total_name_count() const
{
	if (!data) {
		return 0;
	}

	return std::get<1>(*data).size() + std::get<2>(*data).size();
}

void NodePath::unref()
{
	if (data && std::get<0>(*data).unref()) {
		memdelete(data);
	}
	data = nullptr;
}

bool NodePath::operator==(const NodePath& p_path) const
{
	if (data == p_path.data) {
		return true;
	}

	if (!data || !p_path.data) {
		return false;
	}

	if (std::get<6>(*data) && std::get<6>(*p_path.data)) {
		if (std::get<7>(*data) != std::get<7>(*p_path.data)) {
			return false;
		}
	}

	if (std::get<5>(*data) != std::get<5>(*p_path.data)) {
		return false;
	}

	int path_size = std::get<1>(*data).size();

	if (path_size != std::get<1>(*p_path.data).size()) {
		return false;
	}

	int subpath_size = std::get<2>(*data).size();

	if (subpath_size != std::get<2>(*p_path.data).size()) {
		return false;
	}

	const String* l_path_ptr = std::get<1>(*data).ptr();
	const String* r_path_ptr = std::get<1>(*p_path.data).ptr();

	for (int i = 0; i < path_size; i++) {
		if (l_path_ptr[i] != r_path_ptr[i]) {
			return false;
		}
	}

	const String* l_subpath_ptr = std::get<2>(*data).ptr();
	const String* r_subpath_ptr = std::get<2>(*p_path.data).ptr();

	for (int i = 0; i < subpath_size; i++) {
		if (l_subpath_ptr[i] != r_subpath_ptr[i]) {
			return false;
		}
	}

	return true;
}

bool NodePath::operator!=(const NodePath& p_path) const { return (!(*this == p_path)); }

void NodePath::operator=(const NodePath& p_path)
{
	if (this == &p_path) {
		return;
	}

	unref();

	if (p_path.data && std::get<0>(*p_path.data).ref()) {
		data = p_path.data;
	}
}

void NodePath::_copy_on_write()
{
	if (!data) {
		return; // No data; nothing to do.
	}

	if (std::get<0>(*data).get() == 1) {
		return; // Already the only owner of data.
	}

	// Make a copy.
	Data* new_data = memnew(Data);
	std::get<0>(*new_data).init();
	std::get<1>(*new_data) = std::get<1>(*data);
	std::get<2>(*new_data) = std::get<2>(*data);
	std::get<3>(*new_data) = std::get<3>(*data);
	std::get<4>(*new_data) = std::get<4>(*data);
	std::get<5>(*new_data) = std::get<5>(*data);
	std::get<6>(*new_data) = std::get<6>(*data);
	std::get<7>(*new_data) = std::get<7>(*data);
	unref();
	data = new_data;
}

NodePath::operator String() const
{
	if (!data) {
		return String();
	}

	String ret;
	if (std::get<5>(*data)) {
		ret = "/";
	}

	ret += get_concatenated_names();

	String subpath = get_concatenated_subnames();
	if (!subpath.is_empty()) {
		ret += ":" + subpath;
	}

	return ret;
}

Vector<String> NodePath::get_names() const
{
	if (data) {
		return std::get<1>(*data);
	}
	return Vector<String>();
}

Vector<String> NodePath::get_subnames() const
{
	if (data) {
		return std::get<2>(*data);
	}
	return Vector<String>();
}

String NodePath::get_concatenated_names() const
{
	ERR_FAIL_NULL_V(data, String());

	if (std::get<3>(*data).is_empty()) {
		int pc = std::get<1>(*data).size();
		String concatenated;
		const String* sn = std::get<1>(*data).ptr();
		for (int i = 0; i < pc; i++) {
			if (i > 0) {
				concatenated += "/";
			}
			concatenated += sn[i];
		}
		std::get<3>(*data) = concatenated;
	}
	return std::get<3>(*data);
}

String NodePath::get_concatenated_subnames() const
{
	ERR_FAIL_NULL_V(data, String());

	if (std::get<4>(*data).is_empty()) {
		int spc = std::get<2>(*data).size();
		String concatenated;
		const String* ssn = std::get<2>(*data).ptr();
		for (int i = 0; i < spc; i++) {
			if (i > 0) {
				concatenated += ":";
			}
			concatenated += ssn[i];
		}
		std::get<4>(*data) = concatenated;
	}
	return std::get<4>(*data);
}

NodePath NodePath::slice(int p_begin, int p_end) const
{
	const int name_count = get_name_count();
	const int total_count = get_total_name_count();

	int begin = CLAMP(p_begin, -total_count, total_count);
	if (begin < 0) {
		begin += total_count;
	}
	int end = CLAMP(p_end, -total_count, total_count);
	if (end < 0) {
		end += total_count;
	}
	const int sub_begin = MAX(begin - name_count, 0);
	const int sub_end = MAX(end - name_count, 0);

	const Vector<String> names = get_names().slice(begin, end);
	const Vector<String> sub_names = get_subnames().slice(sub_begin, sub_end);
	const bool absolute = is_absolute() && (begin == 0);
	return NodePath(names, sub_names, absolute);
}

NodePath NodePath::rel_path_to(const NodePath& p_np) const
{
	ERR_FAIL_COND_V(!is_absolute(), NodePath());
	ERR_FAIL_COND_V(!p_np.is_absolute(), NodePath());

	Vector<String> src_dirs = get_names();
	Vector<String> dst_dirs = p_np.get_names();

	// find common parent
	int common_parent = 0;

	while (true) {
		if (src_dirs.size() == common_parent) {
			break;
		}
		if (dst_dirs.size() == common_parent) {
			break;
		}
		if (src_dirs[common_parent] != dst_dirs[common_parent]) {
			break;
		}
		common_parent++;
	}

	common_parent--;

	Vector<String> relpath;
	relpath.resize(src_dirs.size() + dst_dirs.size() + 1);

	String* relpath_ptr = relpath.ptrw();

	int path_size = 0;
	String back_str("..");
	for (int i = common_parent + 1; i < src_dirs.size(); i++) {
		relpath_ptr[path_size++] = back_str;
	}

	for (int i = common_parent + 1; i < dst_dirs.size(); i++) {
		relpath_ptr[path_size++] = dst_dirs[i];
	}

	if (path_size == 0) {
		relpath_ptr[path_size++] = ".";
	}

	relpath.resize(path_size);

	return NodePath(relpath, p_np.get_subnames(), false);
}

NodePath NodePath::get_as_property_path() const
{
	if (!data || !std::get<1>(*data).size()) {
		return *this;
	}
	else {
		Vector<String> new_path = std::get<2>(*data);

		String initial_subname = std::get<1>(*data)[0];

		for (int i = 1; i < std::get<1>(*data).size(); i++) {
			initial_subname += "/" + std::get<1>(*data)[i];
		}
		new_path.insert(0, initial_subname);

		return NodePath(Vector<String>(), new_path, false);
	}
}

bool NodePath::is_empty() const { return !data; }

void NodePath::simplify()
{
	if (!data) {
		return;
	}
	_copy_on_write();
	for (int i = 0; i < std::get<1>(*data).size(); i++) {
		if (std::get<1>(*data).size() == 1) {
			break;
		}
		if (std::get<1>(*data)[i] == ".") {
			std::get<1>(*data).remove_at(i);
			i--;
		}
		else if (i > 0 && std::get<1>(*data)[i] == ".." && std::get<1>(*data)[i - 1] != "." &&
				   std::get<1>(*data)[i - 1] != "..") {
			// remove both
			std::get<1>(*data).remove_at(i - 1);
			std::get<1>(*data).remove_at(i - 1);
			i -= 2;
			if (std::get<1>(*data).is_empty()) {
				std::get<1>(*data).push_back(".");
				break;
			}
		}
	}
	std::get<3>(*data) = String();
	std::get<6>(*data) = false;
}

NodePath NodePath::simplified() const
{
	NodePath np = *this;
	np.simplify();
	return np;
}

NodePath::NodePath(const Vector<String>& p_path, bool p_absolute)
{
	if (p_path.is_empty() && !p_absolute) {
		return;
	}

	data = memnew(Data);
	std::get<0>(*data).init();
	std::get<5>(*data) = p_absolute;
	std::get<1>(*data) = p_path;
	std::get<6>(*data) = false;
}

NodePath::NodePath(
	const Vector<String>& p_path, const Vector<String>& p_subpath, bool p_absolute)
{
	if (p_path.is_empty() && p_subpath.is_empty() && !p_absolute) {
		return;
	}

	data = memnew(Data);
	std::get<0>(*data).init();
	std::get<5>(*data) = p_absolute;
	std::get<1>(*data) = p_path;
	std::get<2>(*data) = p_subpath;
	std::get<6>(*data) = false;
}

NodePath::NodePath(const NodePath& p_path)
{
	if (p_path.data && std::get<0>(*p_path.data).ref()) {
		data = p_path.data;
	}
}

NodePath::NodePath(const String& p_path)
{
	if (p_path.length() == 0) {
		return;
	}

	String path = p_path;
	Vector<String> subpath;

	bool absolute = (path[0] == '/');
	bool last_is_slash = true;
	int slices = 0;
	int subpath_pos = path.find_char(':');

	if (subpath_pos != -1) {
		int from = subpath_pos + 1;

		for (int i = from; i <= path.length(); i++) {
			if (path[i] == ':' || path[i] == 0) {
				String str = path.substr(from, i - from);
				if (str.is_empty()) {
					if (path[i] == 0) {
						continue; // Allow end-of-path :
					}

					ERR_FAIL_MSG(vformat("Invalid NodePath '%s'.", p_path));
				}
				subpath.push_back(str);

				from = i + 1;
			}
		}

		path = path.substr(0, subpath_pos);
	}

	for (int i = (int)absolute; i < path.length(); i++) {
		if (path[i] == '/') {
			last_is_slash = true;
		}
		else {
			if (last_is_slash) {
				slices++;
			}

			last_is_slash = false;
		}
	}

	if (slices == 0 && !absolute && !subpath.size()) {
		return;
	}

	data = memnew(Data);
	std::get<0>(*data).init();
	std::get<5>(*data) = absolute;
	std::get<2>(*data) = subpath;
	std::get<6>(*data) = false;

	if (slices == 0) {
		return;
	}
	std::get<1>(*data).resize(slices);
	last_is_slash = true;
	int from = (int)absolute;
	int slice = 0;

	for (int i = (int)absolute; i < path.length() + 1; i++) {
		if (path[i] == '/' || path[i] == 0) {
			if (!last_is_slash) {
				String name = path.substr(from, i - from);
				ERR_FAIL_INDEX(slice, std::get<1>(*data).size());
				std::get<1>(*data).write[slice++] = name;
			}
			from = i + 1;
			last_is_slash = true;
		}
		else {
			last_is_slash = false;
		}
	}
}

NodePath::~NodePath() { unref(); }

// print_string.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include <cstdio>

static PrintHandlerList* print_handler_list = nullptr;
static thread_local bool is_printing = false;

static void __print_fallback(const String& p_string, bool p_err, bool p_reentrance)
{
	if (p_reentrance) {
		fprintf(p_err ? stderr : stdout,
			"While attempting to print an error, another error was printed:\n");
	}

	fprintf(p_err ? stderr : stdout, "%s\n", p_string.utf8().get_data());
}

void add_print_handler(PrintHandlerList* p_handler)
{
	_global_lock();
	std::get<2>(*p_handler) = print_handler_list;
	print_handler_list = p_handler;
	_global_unlock();
}

void remove_print_handler(const PrintHandlerList* p_handler)
{
	_global_lock();

	PrintHandlerList* prev = nullptr;
	PrintHandlerList* l = print_handler_list;

	while (l) {
		if (l == p_handler) {
			if (prev) {
				std::get<2>(*prev) = std::get<2>(*l);
			}
			else {
				print_handler_list = static_cast<PrintHandlerList*>(std::get<2>(*l));
			}
			break;
		}
		prev = l;
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}
	// OS::print("print handler list is %p\n",print_handler_list);

	_global_unlock();
	ERR_FAIL_NULL(l);
}

void __print_line(const String& p_string)
{
	if (!CoreGlobals::print_line_enabled) {
		return;
	}

	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, false, true);
		return;
	}

	is_printing = true;

	OS::print("%s\n", p_string.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, false, false);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

void __print_line_rich(const String& p_string)
{
	if (!CoreGlobals::print_line_enabled) {
		return;
	}

	// Convert a subset of BBCode tags to ANSI escape codes for correct display in the terminal.
	// Support of those ANSI escape codes varies across terminal emulators,
	// especially for italic and strikethrough.

	String output;
	int pos = 0;
	bool in_named_url = false;
	while (pos <= p_string.length()) {
		int brk_pos = p_string.find_char('[', pos);

		if (brk_pos < 0) {
			brk_pos = p_string.length();
		}

		String txt = brk_pos > pos ? p_string.substr(pos, brk_pos - pos) : "";
		if (brk_pos == p_string.length()) {
			output += txt;
			break;
		}

		int brk_end = p_string.find_char(']', brk_pos + 1);

		if (brk_end == -1) {
			txt += p_string.substr(brk_pos);
			output += txt;
			break;
		}
		pos = brk_end + 1;
		output += txt;

		String tag = p_string.substr(brk_pos + 1, brk_end - brk_pos - 1);
		if (tag == "b") {
			output += "\u001b[1m";
		}
		else if (tag == "/b") {
			output += "\u001b[22m";
		}
		else if (tag == "i") {
			output += "\u001b[3m";
		}
		else if (tag == "/i") {
			output += "\u001b[23m";
		}
		else if (tag == "u") {
			output += "\u001b[4m";
		}
		else if (tag == "/u") {
			output += "\u001b[24m";
		}
		else if (tag == "s") {
			output += "\u001b[9m";
		}
		else if (tag == "/s") {
			output += "\u001b[29m";
		}
		else if (tag == "indent") {
			output += "    ";
		}
		else if (tag == "/indent") {
			output += "";
		}
		else if (tag == "code") {
			output += "\u001b[2m";
		}
		else if (tag == "/code") {
			output += "\u001b[22m";
		}
		else if (tag.begins_with("url=")) {
			// Support named URLs using OSC 8 escape codes:
			// <https://gist.github.com/egmontkob/eb114294efbcd5adb1944c9f3cb5feda>
			in_named_url = true;
			const String url_link = tag.substr(strlen("url="));
			output += vformat("\u001b]8;;%s\u001b\\", url_link);
		}
		else if (tag == "url") {
			output += "";
		}
		else if (tag == "/url") {
			if (in_named_url) {
				output += "\u001b]8;;\u001b\\";
				in_named_url = false;
			}
			else {
				// While it's legal to close an URL that was never opened using OSC 8 escape codes,
				// it would result in the code being printed to unsupported terminal emulators
				// when using unnamed URLs.
				output += "";
			}
		}
		else if (tag == "center") {
			output += "\n\t\t\t";
		}
		else if (tag == "/center") {
			output += "";
		}
		else if (tag == "right") {
			output += "\n\t\t\t\t\t\t";
		}
		else if (tag == "/right") {
			output += "";
		}
		else if (tag.begins_with("color=")) {
			String color_name = tag.trim_prefix("color=");
			if (color_name == "black") {
				output += "\u001b[30m";
			}
			else if (color_name == "red") {
				output += "\u001b[91m";
			}
			else if (color_name == "green") {
				output += "\u001b[92m";
			}
			else if (color_name == "lime") {
				output += "\u001b[92m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[93m";
			}
			else if (color_name == "blue") {
				output += "\u001b[94m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[95m";
			}
			else if (color_name == "pink") {
				output += "\u001b[38;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[38;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[96m";
			}
			else if (color_name == "white") {
				output += "\u001b[97m";
			}
			else if (color_name == "orange") {
				output += "\u001b[38;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[90m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[38;2;%d;%d;%dm", c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/color") {
			output += "\u001b[39m";
		}
		else if (tag.begins_with("bgcolor=")) {
			String color_name = tag.trim_prefix("bgcolor=");
			if (color_name == "black") {
				output += "\u001b[40m";
			}
			else if (color_name == "red") {
				output += "\u001b[101m";
			}
			else if (color_name == "green") {
				output += "\u001b[102m";
			}
			else if (color_name == "lime") {
				output += "\u001b[102m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[103m";
			}
			else if (color_name == "blue") {
				output += "\u001b[104m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[105m";
			}
			else if (color_name == "pink") {
				output += "\u001b[48;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[48;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[106m";
			}
			else if (color_name == "white") {
				output += "\u001b[107m";
			}
			else if (color_name == "orange") {
				output += "\u001b[48;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[100m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[48;2;%d;%d;%dm", c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/bgcolor") {
			output += "\u001b[49m";
		}
		else if (tag.begins_with("fgcolor=")) {
			String color_name = tag.trim_prefix("fgcolor=");
			if (color_name == "black") {
				output += "\u001b[30;40m";
			}
			else if (color_name == "red") {
				output += "\u001b[91;101m";
			}
			else if (color_name == "green") {
				output += "\u001b[92;102m";
			}
			else if (color_name == "lime") {
				output += "\u001b[92;102m";
			}
			else if (color_name == "yellow") {
				output += "\u001b[93;103m";
			}
			else if (color_name == "blue") {
				output += "\u001b[94;104m";
			}
			else if (color_name == "magenta") {
				output += "\u001b[95;105m";
			}
			else if (color_name == "pink") {
				output += "\u001b[38;5;218;48;5;218m";
			}
			else if (color_name == "purple") {
				output += "\u001b[38;5;98;48;5;98m";
			}
			else if (color_name == "cyan") {
				output += "\u001b[96;106m";
			}
			else if (color_name == "white") {
				output += "\u001b[97;107m";
			}
			else if (color_name == "orange") {
				output += "\u001b[38;5;208;48;5;208m";
			}
			else if (color_name == "gray") {
				output += "\u001b[90;100m";
			}
			else {
				Color c = Color::from_string(color_name, Color());
				output += vformat("\u001b[38;2;%d;%d;%d;48;2;%d;%d;%dm", c.r * 255, c.g * 255,
					c.b * 255, c.r * 255, c.g * 255, c.b * 255);
			}
		}
		else if (tag == "/fgcolor") {
			output += "\u001b[39;49m";
		}
		else {
			output += "[";
			pos = brk_pos + 1;
		}
	}
	output += "\u001b[0m"; // Reset.

	if (!CoreGlobals::print_ready) {
		__print_fallback(output, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(output, false, true);
		return;
	}

	is_printing = true;

	OS::print_rich("%s\n", output.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, false, true);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

void print_raw(const String& p_string)
{
	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, true, true);
		return;
	}

	is_printing = true;

	OS::print("%s", p_string.utf8().get_data());

	is_printing = false;
}

void print_error(const String& p_string)
{
	if (!CoreGlobals::print_error_enabled) {
		return;
	}

	if (!CoreGlobals::print_ready) {
		__print_fallback(p_string, false, false);
		return;
	}

	if (is_printing) {
		__print_fallback(p_string, true, true);
		return;
	}

	is_printing = true;

	OS::printerr("%s\n", p_string.utf8().get_data());

	_global_lock();
	PrintHandlerList* l = print_handler_list;
	while (l) {
		std::get<0>(*l)(std::get<1>(*l), p_string, true, false);
		l = static_cast<PrintHandlerList*>(std::get<2>(*l));
	}

	_global_unlock();

	is_printing = false;
}

bool is_print_verbose_enabled() { return OS::is_stdout_verbose(); }

// string_builder.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

StringBuilder &StringBuilder::append(const String &p_string) {
	if (p_string.is_empty()) {
		return *this;
	}

	strings.push_back(p_string);
	appended_strings.push_back(-1);

	string_length += p_string.length();

	return *this;
}

StringBuilder &StringBuilder::append(const char *p_cstring) {
	int32_t len = strlen(p_cstring);

	c_strings.push_back(p_cstring);
	appended_strings.push_back(len);

	string_length += len;

	return *this;
}

String StringBuilder::as_string() const {
	if (string_length == 0) {
		return "";
	}

	String string;
	string.resize_uninitialized(string_length + 1);
	char32_t *buffer = string.ptrw();

	int current_position = 0;

	int godot_string_elem = 0;
	int c_string_elem = 0;

	for (uint32_t i = 0; i < appended_strings.size(); i++) {
		const int32_t str_len = appended_strings[i];

		if (str_len == -1) {
			// Godot string
			const String &s = strings[godot_string_elem];

			memcpy(buffer + current_position, s.ptr(), s.length() * sizeof(char32_t));

			current_position += s.length();

			godot_string_elem++;
		} else {
			const char *s = c_strings[c_string_elem];

			for (int32_t j = 0; j < str_len; j++) {
				buffer[current_position + j] = s[j];
			}

			current_position += str_len;

			c_string_elem++;
		}
	}
	buffer[current_position] = 0;

	return string;
}

// fuzzy_search.cpp

/* Copyright (c) 2026-present Bland Logic LLC.                            */
/* Copyright (c) 2014-2026 Godot Engine contributors (see AUTHORS.md).    */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

static const String boundary_chars = "/\\-_. ";

static bool _is_valid_interval(const Vector2i& p_interval)
{
	// Empty intervals are represented as (-1, -1).
	return p_interval.x >= 0 && p_interval.y >= p_interval.x;
}

static Vector2i _extend_interval(const Vector2i& p_a, const Vector2i& p_b)
{
	if (!_is_valid_interval(p_a)) {
		return p_b;
	}
	if (!_is_valid_interval(p_b)) {
		return p_a;
	}
	return Vector2i(MIN(p_a.x, p_b.x), MAX(p_a.y, p_b.y));
}

static bool _is_word_boundary(const String& p_str, int p_index)
{
	if (p_index == -1 || p_index == p_str.size()) {
		return true;
	}
	return boundary_chars.find_char(p_str[p_index]) != -1;
}

static inline int _ftm_get_miss_count(const FuzzyTokenMatch& p_match)
{
	return std::get<1>(p_match) - std::get<0>(p_match);
}

static void _ftm_add_substring(FuzzyTokenMatch& r_match, int p_substring_start, int p_substring_length)
{
	std::get<5>(r_match).append(Vector2i(p_substring_start, p_substring_length));
	std::get<0>(r_match) += p_substring_length;
	Vector2i substring_interval = {p_substring_start, p_substring_start + p_substring_length - 1};
	std::get<3>(r_match) = _extend_interval(std::get<3>(r_match), substring_interval);
}

static bool _ftm_intersects(const FuzzyTokenMatch& p_match, const Vector2i& p_other_interval)
{
	if (!_is_valid_interval(std::get<3>(p_match)) || !_is_valid_interval(p_other_interval)) {
		return false;
	}
	return std::get<3>(p_match).y >= p_other_interval.x && std::get<3>(p_match).x <= p_other_interval.y;
}

static bool _ftm_is_case_insensitive(const FuzzyTokenMatch& p_match, const String& p_original, const String& p_adjusted)
{
	for (const Vector2i& substr : std::get<5>(p_match)) {
		const int end = substr.x + substr.y;
		for (int i = substr.x; i < end; i++) {
			if (p_original[i] != p_adjusted[i]) {
				return true;
			}
		}
	}
	return false;
}

static bool _ftm_try_exact_match(
	const FuzzySearchToken& p_tok, FuzzyTokenMatch& p_match, const String& p_target, int p_offset)
{
	std::get<2>(p_match) = p_tok.first;
	std::get<1>(p_match) = p_tok.second.length();
	int match_idx = p_target.find(p_tok.second, p_offset);
	if (match_idx == -1) {
		return false;
	}
	_ftm_add_substring(p_match, match_idx, p_tok.second.length());
	return true;
}

static bool _ftm_try_fuzzy_match(const FuzzySearchToken& p_tok,
	FuzzyTokenMatch& p_match, const String& p_target, int p_offset, int p_miss_budget)
{
	std::get<2>(p_match) = p_tok.first;
	std::get<1>(p_match) = p_tok.second.length();
	int run_start = -1;
	int run_len = 0;

	for (int i = 0; i < p_tok.second.length(); i++) {
		int new_offset = p_target.find_char(p_tok.second[i], p_offset);
		if (new_offset < 0) {
			p_miss_budget--;
			if (p_miss_budget < 0) {
				return false;
			}
		}
		else {
			if (run_start == -1 || p_offset != new_offset) {
				if (run_start != -1) {
					_ftm_add_substring(p_match, run_start, run_len);
				}
				run_start = new_offset;
				run_len = 1;
			}
			else {
				run_len += 1;
			}
			p_offset = new_offset + 1;
		}
	}

	if (run_start != -1) {
		_ftm_add_substring(p_match, run_start, run_len);
	}

	return true;
}

bool FuzzySearchMatch::_can_add_token_match(const FuzzyTokenMatch& p_match) const
{
	if (_ftm_get_miss_count(p_match) > miss_budget) {
		return false;
	}

	if (_ftm_intersects(p_match, match_interval)) {
		if (token_matches.size() == 1) {
			return false;
		}
		for (const FuzzyTokenMatch& existing_match : token_matches) {
			if (_ftm_intersects(existing_match, std::get<3>(p_match))) {
				return false;
			}
		}
	}

	return true;
}



void FuzzySearchMatch::_score_token_match(FuzzyTokenMatch& p_match, bool p_case_insensitive) const
{
	// This can always be tweaked more. The intuition is that exact matches should almost always
	// be prioritized over broken up matches, and other criteria more or less act as tie breakers.

	std::get<4>(p_match) = -20 * _ftm_get_miss_count(p_match) - (p_case_insensitive ? 3 : 0);

	for (const Vector2i& substring : std::get<5>(p_match)) {
		// Score longer substrings higher than short substrings.
		int substring_score = substring.y * substring.y;
		// Score matches deeper in path higher than shallower matches
		if (substring.x > dir_index) {
			substring_score *= 2;
		}
		// Score matches on a word boundary higher than matches within a word
		if (_is_word_boundary(target, substring.x - 1) ||
			_is_word_boundary(target, substring.x + substring.y)) {
			substring_score += 4;
		}
		// Score exact query matches higher than non-compact subsequence matches
		if (substring.y == std::get<1>(p_match)) {
			substring_score += 100;
		}
		std::get<4>(p_match) += substring_score;
	}
}

void FuzzySearchMatch::_maybe_apply_token_order_score_bonus()
{
	// This adds a small bonus to results which match tokens in the same order they appear in the
	// query.
	if (token_matches.is_empty()) {
		return;
	}

	int* token_range_starts = (int*)alloca(sizeof(int) * token_matches.size());

	for (const FuzzyTokenMatch& match : token_matches) {
		token_range_starts[std::get<2>(match)] = std::get<3>(match).x;
	}

	for (int i = 1; i < token_matches.size(); i++) {
		// Individual tokens can match without a range if the missed-character budget allows for it.
		// If the i'th token matches in this manner, skip ahead so we check neither (i-1, i) nor (i,
		// i+1). It's safe that this skips i=0 since any valid start will be > -1.
		if (token_range_starts[i] == -1) {
			i++;
			continue;
		}
		if (token_range_starts[i - 1] > token_range_starts[i]) {
			return;
		}
	}

	score += 1;
}

void FuzzySearchMatch::_add_token_match(const FuzzyTokenMatch& p_match)
{
	score += std::get<4>(p_match);
	match_interval = _extend_interval(match_interval, std::get<3>(p_match));
	miss_budget -= _ftm_get_miss_count(p_match);
	token_matches.append(p_match);
}

static void remove_low_scores(Vector<Ref<FuzzySearchMatch>>& p_results, float p_cull_score)
{
	// Removes all results with score < p_cull_score in-place.
	int i = 0;
	int j = p_results.size() - 1;
	Ref<FuzzySearchMatch>* results = p_results.ptrw();

	while (true) {
		// Advances i to an element to remove and j to an element to keep.
		while (j >= i && results[j]->get_score() < p_cull_score) {
			j--;
		}
		while (i < j && results[i]->get_score() >= p_cull_score) {
			i++;
		}
		if (i >= j) {
			break;
		}
		results[i++] = results[j--];
	}

	p_results.resize(j + 1);
}

Vector<FuzzySearchToken> FuzzySearch::_get_tokens(const String& p_query) const
{
	Vector<FuzzySearchToken> tokens;

	for (const String& string : p_query.split(" ", false)) {
		tokens.append({
			static_cast<int>(tokens.size()),
			case_sensitive ? string : string.to_lower(),
		});
	}

	auto tok_cmp = [](const FuzzySearchToken& p_left, const FuzzySearchToken& p_right) {
		return p_left.second.length() == p_right.second.length() ? (p_left.first < p_right.first) : (p_left.second.length() > p_right.second.length());
	};
	tokens.sort_custom<decltype(tok_cmp)>(tok_cmp);
	return tokens;
}

void FuzzySearch::_sort_and_filter(Vector<Ref<FuzzySearchMatch>>& p_results) const
{
	if (p_results.is_empty()) {
		return;
	}

	if (filter_low_scores) {
		float avg_score = 0;
		float max_score = 0;

		for (const Ref<FuzzySearchMatch>& result : p_results) {
			avg_score += result->get_score();
			max_score = MAX(max_score, result->get_score());
		}

		avg_score /= p_results.size();
		float cull_score = MIN(filter_cutoff, Math::lerp(avg_score, max_score, filter_factor));
		remove_low_scores(p_results, cull_score);
	}

	auto res_cmp = [](const Ref<FuzzySearchMatch>& p_lhs, const Ref<FuzzySearchMatch>& p_rhs) {
		if (p_lhs->score == p_rhs->score) {
			return p_lhs->target.length() == p_rhs->target.length() ? (p_lhs->target < p_rhs->target) : (p_lhs->target.length() < p_rhs->target.length());
		}
		return p_lhs->score > p_rhs->score;
	};
	SortArray<Ref<FuzzySearchMatch>, decltype(res_cmp)> sorter{ res_cmp };

	if (p_results.size() > max_results) {
		sorter.partial_sort(0, p_results.size(), max_results, p_results.ptrw());
		p_results.resize(max_results);
	}
	else {
		sorter.sort(p_results.ptrw(), p_results.size());
	}
}

void FuzzySearch::set_case_sensitive(bool p_case_sensitive) { case_sensitive = p_case_sensitive; }

bool FuzzySearch::_search_tokens(const Vector<FuzzySearchToken>& p_tokens, const String& p_target,
	Ref<FuzzySearchMatch>& r_result) const
{
	r_result->target = p_target;
	r_result->dir_index = p_target.rfind_char('/');
	r_result->miss_budget = max_misses;
	r_result->token_matches.reserve(p_tokens.size());

	String adjusted_target = case_sensitive ? p_target : p_target.to_lower();

	// For each token, eagerly generate subsequences starting from index 0 and keep the best scoring
	// one which does not conflict with prior token matches. This is not ensured to find the highest
	// scoring combination of matches, or necessarily the highest scoring single subsequence, as it
	// only considers eager subsequences for a given index, and likewise eagerly finds matches for
	// each token in sequence.
	for (const FuzzySearchToken& token : p_tokens) {
		FuzzyTokenMatch best_match = make_fuzzy_token_match();
		int offset = start_offset;

		while (true) {
			FuzzyTokenMatch match = make_fuzzy_token_match();
			if (exact_token_matches) {
				if (!_ftm_try_exact_match(token, match, adjusted_target, offset)) {
					break;
				}
			}
			else {
				if (!_ftm_try_fuzzy_match(token, match, adjusted_target, offset, r_result->miss_budget)) {
					break;
				}
			}
			if (r_result->_can_add_token_match(match)) {
				r_result->_score_token_match(
					match, _ftm_is_case_insensitive(match, p_target, adjusted_target));
				if (std::get<2>(best_match) == -1 || std::get<4>(best_match) < std::get<4>(match)) {
					best_match = match;
				}
			}
			if (_is_valid_interval(std::get<3>(match))) {
				offset = std::get<3>(match).x + 1;
			}
			else {
				break;
			}
		}

		if (std::get<2>(best_match) == -1) {
			return false;
		}

		r_result->_add_token_match(best_match);
	}

	if (r_result->match_interval.x == -1) {
		// Reject matches which rely entirely on misses.
		return false;
	}

	r_result->_maybe_apply_token_order_score_bonus();
	return true;
}

Ref<FuzzySearchMatch> FuzzySearch::search(const String& p_query, const String& p_target) const
{
	Ref<FuzzySearchMatch> result;
	result.instantiate();
	if (_search_tokens(_get_tokens(p_query), p_target, result)) {
		return result;
	}
	return nullptr;
}

Vector<Ref<FuzzySearchMatch>> FuzzySearch::search_all(
	const String& p_query, const PackedStringArray& p_targets) const
{
	Vector<Ref<FuzzySearchMatch>> results;
	const Vector<FuzzySearchToken> tokens = _get_tokens(p_query);

	for (int i = 0; i < p_targets.size(); i++) {
		Ref<FuzzySearchMatch> result;
		result.instantiate();
		result->original_index = i;
		if (_search_tokens(tokens, p_targets[i], result)) {
			results.append(result);
		}
	}

	_sort_and_filter(results);
	return results;
}
#undef vert

#include <cstdlib>
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
#include <cstdint>

using MainFrameTime = Pair<Pair<double, int>, double>;
static inline void main_frame_time_clamp_process_step(MainFrameTime& r_ft, double min_process_step, double max_process_step) {
	if (r_ft.first.first < min_process_step) {
		r_ft.first.first = min_process_step;
	} else if (r_ft.first.first > max_process_step) {
		r_ft.first.first = max_process_step;
	}
}

namespace MainTimerSync {
int64_t smooth_delta(int64_t p_delta);
void made_new_estimate();
void update_refresh_rate_estimator(int64_t p_delta);
bool fps_allows_smoothing(int64_t p_delta);

inline constexpr int MEASURE_FPS_OVER_NUM_FRAMES = 64;
inline int64_t _vsync_delta = 16666;
inline int64_t _leftover_time = 0;
inline int64_t _measurement_time = 0;
inline int64_t _measurement_frame_count = 0;
inline int64_t _measurement_end_frame = MEASURE_FPS_OVER_NUM_FRAMES;
inline int64_t _measurement_start_time = 0;
inline bool _measurement_allows_smoothing = true;
inline int32_t _estimated_fps = 0;
inline int32_t _hits_at_estimated = 0;
inline int32_t _hits_above_estimated = 0;
inline int32_t _hits_below_estimated = 0;
inline int32_t _hits_one_above_estimated = 0;
inline int32_t _hits_one_below_estimated = 0;
inline bool _estimate_complete = false;
inline bool _estimate_locked = false;
inline int64_t _estimator_total_delta = 0;
inline int32_t _estimator_delta_readings = 0;

inline uint64_t last_cpu_ticks_usec = 0;
inline uint64_t current_cpu_ticks_usec = 0;
inline double time_accum = 0;
inline double time_deficit = 0;

inline constexpr int CONTROL_STEPS = 12;
inline int accumulated_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int typical_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int fixed_fps = 0;

double get_physics_jitter_fix();
int get_average_physics_steps(double &p_min, double &p_max);
MainFrameTime advance_core(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
MainFrameTime advance_checked(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
double get_cpu_process_step();

void init(uint64_t p_cpu_ticks_usec);
void set_cpu_ticks_usec(uint64_t p_cpu_ticks_usec);
void set_fixed_fps(int p_fixed_fps);
MainFrameTime advance(double p_physics_step, int p_physics_ticks_per_second);
} // namespace MainTimerSync

#define PERF_WARN_OFFLINE_FUNCTION
#define PERF_WARN_PROCESS_SYNC

template <typename T> class TypedArray;

namespace Performance
{
	inline bool _initialized = false;

	int _get_node_count();
	int _get_orphan_node_count();

	inline double _process_time = 0.0;
	inline double _physics_process_time = 0.0;
	inline double _navigation_process_time = 0.0;
	inline uint64_t _monitor_modification_time = 0;
	enum Monitor
	{
		TIME_FPS,
		TIME_PROCESS,
		TIME_PHYSICS_PROCESS,
		TIME_NAVIGATION_PROCESS,
		MEMORY_STATIC,
		MEMORY_STATIC_MAX,
		MEMORY_MESSAGE_BUFFER_MAX,
		OBJECT_COUNT,
		OBJECT_RESOURCE_COUNT,
		OBJECT_NODE_COUNT,
		OBJECT_ORPHAN_NODE_COUNT,
		RENDER_TOTAL_OBJECTS_IN_FRAME,
		RENDER_TOTAL_PRIMITIVES_IN_FRAME,
		RENDER_TOTAL_DRAW_CALLS_IN_FRAME,
		RENDER_VIDEO_MEM_USED,
		RENDER_TEXTURE_MEM_USED,
		RENDER_BUFFER_MEM_USED,
		PHYSICS_2D_ACTIVE_OBJECTS,
		PHYSICS_2D_COLLISION_PAIRS,
		PHYSICS_2D_ISLAND_COUNT,
		PHYSICS_3D_ACTIVE_OBJECTS,
		PHYSICS_3D_COLLISION_PAIRS,
		PHYSICS_3D_ISLAND_COUNT,
		AUDIO_OUTPUT_LATENCY,
		// Deprecated, use the 2D/3D specific ones instead.
		NAVIGATION_ACTIVE_MAPS,
		NAVIGATION_REGION_COUNT,
		NAVIGATION_AGENT_COUNT,
		NAVIGATION_LINK_COUNT,
		NAVIGATION_POLYGON_COUNT,
		NAVIGATION_EDGE_COUNT,
		NAVIGATION_EDGE_MERGE_COUNT,
		NAVIGATION_EDGE_CONNECTION_COUNT,
		NAVIGATION_EDGE_FREE_COUNT,
		NAVIGATION_OBSTACLE_COUNT,
		PIPELINE_COMPILATIONS_CANVAS,
		PIPELINE_COMPILATIONS_MESH,
		PIPELINE_COMPILATIONS_SURFACE,
		PIPELINE_COMPILATIONS_DRAW,
		PIPELINE_COMPILATIONS_SPECIALIZATION,
		NAVIGATION_2D_ACTIVE_MAPS,
		NAVIGATION_2D_REGION_COUNT,
		NAVIGATION_2D_AGENT_COUNT,
		NAVIGATION_2D_LINK_COUNT,
		NAVIGATION_2D_POLYGON_COUNT,
		NAVIGATION_2D_EDGE_COUNT,
		NAVIGATION_2D_EDGE_MERGE_COUNT,
		NAVIGATION_2D_EDGE_CONNECTION_COUNT,
		NAVIGATION_2D_EDGE_FREE_COUNT,
		NAVIGATION_2D_OBSTACLE_COUNT,
#ifndef _3D_DISABLED
		NAVIGATION_3D_ACTIVE_MAPS,
		NAVIGATION_3D_REGION_COUNT,
		NAVIGATION_3D_AGENT_COUNT,
		NAVIGATION_3D_LINK_COUNT,
		NAVIGATION_3D_POLYGON_COUNT,
		NAVIGATION_3D_EDGE_COUNT,
		NAVIGATION_3D_EDGE_MERGE_COUNT,
		NAVIGATION_3D_EDGE_CONNECTION_COUNT,
		NAVIGATION_3D_EDGE_FREE_COUNT,
		NAVIGATION_3D_OBSTACLE_COUNT,
#endif // _3D_DISABLED
		MONITOR_MAX
	};

	enum MonitorType
	{
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_PERCENTAGE,
	};

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	double get_monitor(Monitor p_monitor);
	String get_monitor_name(Monitor p_monitor);

	MonitorType get_monitor_type(Monitor p_monitor);

	void set_process_time(double p_pt);
	void set_physics_process_time(double p_pt);
	void set_navigation_process_time(double p_pt);

	uint64_t get_monitor_modification_time();
} // namespace Performance

#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// 2D
#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

// 3D
#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED

#ifdef TESTS_ENABLED
#include "servers/display/display_server.h"
#endif

#ifdef TOOLS_ENABLED
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

// Composable, zero-inheritance Canvas UI state structs and drawing primitives
// shared by Voltaire's EditorUI and ProjectManager.

using UIContext = std::tuple<RID, RID, RID, Size2i, Point2, Ref<Font>, Input::EventDispatchFunc, bool, bool>;
inline UIContext make_ui_context()
{
	return UIContext(RID(), RID(), RID(), Size2i(), Point2(), Ref<Font>(), nullptr, false, true);
}
void ui_ctx_initialize(UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size,
	Input::EventDispatchFunc p_handler);
void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler);
void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler);
bool ui_ctx_sync_window_size(UIContext& r_ui);
RID ui_ctx_begin_draw(const UIContext& p_ui);

using UIButton = std::tuple<String, Rect2, void (*)(), bool (*)(), bool, bool, bool, bool>;
using UIButtonGroup = LocalVector<UIButton>;

void ui_buttons_clear_rects(UIButtonGroup& r_group);
void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)() = nullptr, bool p_primary = false, bool p_active_tab = false);
bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse);
bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse);
void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))();

using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;
inline bool ui_tf_has_point(const UITextField& p_tf, Point2 p_point) { return std::get<0>(p_tf).has_point(p_point); }
inline void ui_tf_select_all(UITextField& r_tf)
{
	std::get<4>(r_tf) = 0;
	std::get<3>(r_tf) = std::get<1>(r_tf).length();
}
inline void ui_tf_set_text(UITextField& r_tf, const String& p_text, bool p_select_all = false)
{
	std::get<1>(r_tf) = p_text;
	std::get<3>(r_tf) = p_text.length();
	std::get<4>(r_tf) = p_select_all ? 0 : std::get<3>(r_tf);
	std::get<5>(r_tf) = 0.0f;
}
int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x);
bool ui_tf_handle_mouse_button(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

using UIScrollView = std::tuple<Rect2, float, float>;
void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h);
bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step);
void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent = Color(0.0f, 0.75f, 0.95f, 1.0f));

using UISplitLayout = std::tuple<Rect2, Rect2, bool, Rect2, Rect2, Rect2, Rect2, bool, bool, bool>;
void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap);
void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap);

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);

void draw_bordered_rect(RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border,
	float p_border_w = 1.0f);

void draw_header_banner(RID p_ci, const Rect2& p_rect, const Color& p_bg, const Color& p_accent,
	float p_strip_w = 4.0f);

void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h = 30.0f,
	float p_right_reserve = 12.0f);

void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size = 13);

bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b);

void draw_clipped_line(RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col,
	float p_width = 1.0f);

String read_project_name(const String& p_dir);
} // namespace UIDraw

namespace EditorUI
{
	inline bool _initialized = false;

	inline constexpr int DEFAULT_WINDOW_WIDTH = 1280;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 720;

	enum ViewMode
	{
		VIEW_2D = 0,
		VIEW_3D = 1,
		VIEW_SCRIPT = 2,
	};

	enum FocusField
	{
		FOCUS_NONE = 0,
		FOCUS_NODE_NAME,
		FOCUS_SCRIPT_EDITOR,
		FOCUS_PS_NAME,
		FOCUS_PS_MAIN_SCENE,
	};

	using SceneEntity = std::tuple<String, String, Vector2, Size2, Color, Vector2, Vector2, Rect2, bool, String, Ref<Texture2D>, String>;
	inline SceneEntity make_scene_entity()
	{
		return SceneEntity(String(), "Node2D", Vector2(), Size2(96.0f, 64.0f),
			Color(0.0f, 0.75f, 0.95f, 1.0f), Vector2(), Vector2(140.0f, 95.0f), Rect2(), false,
			String(), Ref<Texture2D>(), String());
	}

	using FileEntry = Pair<Pair<String, String>, Pair<bool, Pair<Rect2, bool>>>;

	using ColorSwatch = Pair<Pair<Color, Rect2>, bool>;

	// Live C++ preview tree entry:
	// <0>=Node*, <1>=display_name, <2>=type_label, <3>=depth, <4>=badge_color,
	// <5>=row_rect, <6>=arrow_rect, <7>=hovered, <8>=has_children
	using CppNodeEntry = std::tuple<Node*, String, String, int, Color, Rect2, Rect2, bool, bool>;

	struct Data
	{
		// Composed shared Canvas UI context, layout & widgets
		UIContext ui = make_ui_context();
		UISplitLayout layout;
		UIButtonGroup top_buttons;
		UIButtonGroup dock_buttons;
		UIButtonGroup inspector_buttons;
		UIButtonGroup runtime_buttons;
		UITextField inspector_name_field;
		VoltaireProjectFile project_data;
		bool show_project_settings = false;
		VoltaireProjectFile ps_draft;
		UITextField ps_name_field;
		UITextField ps_main_scene_field;
		UIButtonGroup ps_buttons;

		String project_path;
		String project_name = "Untitled Project";

		ViewMode view_mode = VIEW_2D;
		FocusField focus_field = FOCUS_NONE;

		bool playing = false;
		bool live_scenetree_active = false;
		bool launched_directly_to_play = false;
		ProcessID game_pid = 0;
		double play_time = 0.0;
		double fps_accum = 0.0;
		int fps_frames = 0;
		int display_fps = 60;

		// Viewport interaction state
		Rect2 center_viewport_rect;
		Vector2 pan_2d = Vector2(0.0f, 0.0f);
		float zoom_2d = 0.58f;
		bool zoom_2d_auto = true;
		bool dragging_node_2d = false;
		Vector2 drag_node_offset;
		bool panning_viewport = false;
		bool panning_3d_target = false;
		float orbit_yaw = 0.65f;
		float orbit_pitch = 0.42f;
		float orbit_distance = 10.5f;
		Vector3 orbit_target_3d = Vector3(0.0f, 1.0f, -4.0f);
		float default_orbit_yaw = 0.65f;
		float default_orbit_pitch = 0.42f;
		float default_orbit_distance = 10.5f;
		Vector3 default_orbit_target_3d = Vector3(0.0f, 1.0f, -4.0f);

		// Live C++ GameModule offscreen preview state
		bool cpp_preview_active = false;
		bool cpp_has_3d_content = false;
		bool cpp_has_2d_content = false;
		bool use_game_cam_3d = false;
		Size2i preview_vp_size;
		Camera3D* editor_cam_3d = nullptr;
		Camera3D* game_cam_3d = nullptr;
		Light3D* editor_fallback_light = nullptr;
		WorldEnvironment* editor_fallback_env = nullptr;
		LocalVector<CppNodeEntry> cpp_nodes;
		HashSet<String> expanded_cpp_paths;
		String selected_cpp_path;
		int selected_cpp_idx = 0;
		bool dragging_cpp_node_2d = false;
		Vector2 drag_cpp_offset_2d;
		Point2 drag_cpp_start_local_2d;
		Point2 drag_cpp_start_global_2d;
		bool play_after_build = false;

		// Dock scroll & hit-testing rects
		int scene_scroll_idx = 0;
		int fs_scroll_idx = 0;
		Rect2 scene_dock_rect;
		Rect2 fs_dock_rect;

		// Scene & Inspector state
		LocalVector<SceneEntity> entities;
		int selected_entity_idx = 0;
		int next_entity_serial = 1;
		bool scene_dirty = false;
		LocalVector<ColorSwatch> swatches;

		// FileSystem & Script editor state
		LocalVector<FileEntry> files;
		int selected_file_idx = -1;
		String open_file_path;
		String open_file_name;
		Vector<String> script_lines;
		int caret_line = 0;
		int script_scroll_line = 0;
		bool script_dirty = false;

		// Output log
		Vector<String> logs;

		// Asynchronous build_game.sh runner state
		ProcessID build_pid = 0;
		String build_log_path;
		int64_t build_log_offset = 0;
		uint64_t build_start_msec = 0;

		bool pending_return_to_pm = false;
		uint32_t prewarm_frames = 0;
		uint32_t preview_settle_frames = 0;
	};

	inline Data* data = nullptr;

	inline bool is_initialized() { return _initialized; }
	inline bool is_playing_live() { return _initialized && data && data->playing && data->live_scenetree_active; }

	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void process_and_draw();
	void finalize();

	void handle_input_event(const InputEvent& p_event);
	void add_log(const String& p_msg);
	void scan_project_files();
	void load_scene();
	void save_scene();
	void open_text_file(const String& p_path);
	void save_open_text_file();
	void start_play();
	void stop_play();
	bool refresh_cpp_preview(bool p_reset_camera = false);
	void teardown_cpp_preview();
	void rebuild_cpp_node_list();
	void sync_preview_camera_and_viewport(const Rect2& p_vp_rect);
	void sync_cpp_selected_node_position(Node* p_node, bool p_is_3d, const Vector3& p_old_local,
		const Vector3& p_new_local, const Vector3& p_old_global, const Vector3& p_new_global);
	void sync_cpp_selected_node_color(Node* p_node, const Color& p_old_col, const Color& p_new_col);

	// Button callbacks
	void _back_to_project_list();
	void _switch_view_2d();
	void _switch_view_3d();
	void _switch_view_script();
	void _add_node();
	void _save_all();
	void _build_game();
	void _toggle_play();
	void _stop_and_edit();
	void _reset_simulation();
	void _reset_camera_view();
	void _focus_selected_node();
	void _toggle_preview_camera_mode();
	void _reload_cpp_preview();
	void _find_selected_in_cpp();
	void _refresh_files();
	void _new_script_file();
	void _clear_output();
	void _duplicate_selected_node();
	void _delete_selected_node();
	void _nudge_pos_x_neg();
	void _nudge_pos_x_pos();
	void _nudge_pos_y_neg();
	void _nudge_pos_y_pos();
	void _nudge_pos_z_neg();
	void _nudge_pos_z_pos();
	void _nudge_size_w_neg();
	void _nudge_size_w_pos();
	void _nudge_size_h_neg();
	void _nudge_size_h_pos();
	void _open_project_settings();
	void _close_project_settings();
	void _save_project_settings();
	void _ps_width_dec();
	void _ps_width_inc();
	void _ps_height_dec();
	void _ps_height_inc();
	void _ps_ticks_dec();
	void _ps_ticks_inc();
	void _ps_toggle_vsync();
	void _ps_toggle_resizable();
	void _ps_toggle_borderless();
	void _ps_toggle_use_3d();

	bool _can_modify_selected_node();
	bool _can_delete_selected_node();
	bool _can_build_game();
} // namespace EditorUI

class XMLParser;

namespace DocTools
{
	Error erase_classes(const String& p_dir);
	Error load_classes(const String& p_dir);
	Error save_classes(const String& p_default_path, const HashMap<String, String>& p_class_path,
		bool p_use_relative_schema = true);
	Error _load(Ref<XMLParser> parser);
	Error load_compressed(
		const uint8_t* p_data, int64_t p_compressed_size, int64_t p_uncompressed_size);
	Error load_xml(const uint8_t* p_data, int64_t p_size);
} // namespace DocTools


namespace ProjectManager
{
	inline bool _initialized = false;

	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;

	enum ModalMode
	{
		MODAL_NONE = 0,
		MODAL_NEW_PROJECT,
		MODAL_IMPORT_PROJECT,
		MODAL_SCAN_PROJECTS,
	};

	enum ActiveField
	{
		FIELD_NONE = 0,
		FIELD_SEARCH,
		FIELD_MODAL_PRIMARY,
		FIELD_MODAL_SECONDARY,
	};

	using ProjectEntry = std::tuple<String, String, bool, bool, Rect2, bool>;

	struct Data
	{
		// Composed shared Canvas UI context, layout & widgets
		UIContext ui = make_ui_context();
		UISplitLayout layout;
		UIScrollView list_scroll;
		UIButtonGroup buttons;
		UIButtonGroup sidebar_buttons;
		UIButtonGroup modal_buttons;
		UITextField search_field;
		UITextField modal_primary_field;
		UITextField modal_secondary_field;

		String status_text = "Voltaire Project Manager ready.";
		String config_path;

		LocalVector<ProjectEntry> projects;
		LocalVector<int> filtered_indices;
		int selected_project_idx = -1;
		int hovered_project_idx = -1;

		Rect2 clear_search_rect;
		bool clear_search_hovered = false;

		ModalMode modal_mode = MODAL_NONE;
		ActiveField active_field = FIELD_NONE;
		String modal_error_text;
		Rect2 modal_panel_rect;

		String pending_open_path;
		String pending_open_name;
		bool pending_open_play = false;

		ProcessID build_pid = 0;
		String build_project_name;
		String build_log_path;
		int64_t build_log_offset = 0;
		uint64_t build_start_msec = 0;
	};

	inline Data* data = nullptr;

	// Lifecycle & Frame Hooks
	inline bool is_initialized() { return _initialized; }

	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void process_and_draw();
	void finalize();

	void handle_input_event(const InputEvent& p_event);
	void load_projects();
	void save_projects();
	void rebuild_filtered_list();

	// Button callbacks
	void _new_project();
	void _import_project();
	void _scan_projects();
	void _open_donate_page();
	void _edit_selected_project();
	void _run_selected_project();
	void _build_selected_project();
	void _open_selected_folder();
	void _toggle_favorite_selected();
	void _remove_selected_project();
	void _quit_manager();
	void _cancel_modal();
	void _confirm_modal();
	void _confirm_modal_and_edit();

	bool _has_valid_selected_project();
	bool _has_any_selected_project();
	bool _can_build_selected_project();
	bool _read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out);
	String _get_default_projects_dir();
	void _scan_dir_for_projects(
		const String& p_dir, int p_depth, int p_max_depth, LocalVector<String>& r_found);
} // namespace ProjectManager


#define EditorString(m_name) SceneStrings::_get_data()->m_name

#include "servers/display/display_server.h"

#if defined(TOOLS_ENABLED) && !defined(NO_EDITOR_SPLASH)
#include "main/splash_editor.gen.h"
#endif

#ifndef DISABLE_DEPRECATED

#endif // DISABLE_DEPRECATED
#endif // TOOLS_ENABLED

#if defined(STEAMAPI_ENABLED)
#if defined(STEAMAPI_ENABLED)

// SteamTracker is used to load SteamAPI dynamic library and initialize
// the interface, this notifies Steam that Godot editor is running and
// allow tracking of the usage time of child instances of the engine
// (e.g., opened projects).
//
// Currently, SteamAPI is not used by the engine in any way, and is not
// exposed to the scripting APIs.

enum SteamAPIInitResult {
	SteamAPIInitResult_OK = 0,
	SteamAPIInitResult_FailedGeneric = 1,
	SteamAPIInitResult_NoSteamClient = 2,
	SteamAPIInitResult_VersionMismatch = 3,
};

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Init
typedef bool (*SteamAPI_InitFunction)();
typedef SteamAPIInitResult (*SteamAPI_InitFlatFunction)(char *r_err_msg);

// https://partner.steamgames.com/doc/api/steam_api#SteamAPI_Shutdown
typedef void (*SteamAPI_ShutdownFunction)();

namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

#endif

#include "core/version_generated.gen.h" // For mono.
#ifdef MODULE_TEXT_SERVER_ADV_ENABLED
#include "servers/display/display_server.h"
#endif

#if defined(MODULE_MONO_ENABLED) && defined(TOOLS_ENABLED)
#include "modules/mono/editor/bindings_generator.h"
#endif

#ifdef MODULE_GDSCRIPT_ENABLED
#include "modules/gdscript/gdscript.h"
#if defined(TOOLS_ENABLED) && !defined(GDSCRIPT_NO_LSP)
#include "modules/gdscript/language_server/gdscript_language_server.h"
#endif // TOOLS_ENABLED && !GDSCRIPT_NO_LSP
#endif // MODULE_GDSCRIPT_ENABLED

/* Static members */

// Singletons

// We error out if setup2() doesn't turn this true
static bool _start_success = false;

// Drivers

String display_driver = "";
String tablet_driver = "";
String text_driver = "";
static int text_driver_idx = -1;
static int audio_driver_idx = -1;

// Engine config/tools

static AccessibilityServerEnums::AccessibilityMode accessibility_mode =
	AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO;
static String accessibility_driver_name;
static bool accessibility_mode_set = false;
static bool single_window = false;
static bool editor = false;
static bool project_manager = false;
static bool cmdline_tool = false;
static String locale;
static String log_file;
static bool show_help = false;
static uint64_t quit_after = 0;
static ProcessID editor_pid = 0;
#ifdef TOOLS_ENABLED
static bool found_project = false;
static bool recovery_mode = false;
static bool auto_build_solutions = false;
static String debug_server_uri;
static bool wait_for_import = false;
static bool restore_editor_window_layout = true;

HashMap<Main::CLIScope, Vector<String>> forwardable_cli_arguments;
#endif
static bool single_threaded_scene = false;

// Display

static DisplayServerEnums::WindowMode window_mode = DisplayServerEnums::WINDOW_MODE_WINDOWED;
static DisplayServerEnums::ScreenOrientation window_orientation =
	DisplayServerEnums::SCREEN_LANDSCAPE;
static DisplayServerEnums::VSyncMode window_vsync_mode = DisplayServerEnums::VSYNC_ENABLED;
static uint32_t window_flags = 0;
static Size2i window_size = Size2i(1152, 648);

static int init_screen = DisplayServerEnums::SCREEN_PRIMARY;
static bool init_fullscreen = false;
static bool init_maximized = false;
static bool init_windowed = false;
static bool init_always_on_top = false;
static bool init_use_custom_pos = false;
static bool init_use_custom_screen = false;
static Vector2 init_custom_pos;
static int64_t init_embed_parent_window_id = 0;
#ifdef TOOLS_ENABLED
static bool init_display_scale_found = false;
static int init_display_scale = 0;
static bool init_custom_scale_found = false;
static float init_custom_scale = 1.0;
static bool init_expand_to_title = false;
static bool init_expand_to_title_found = false;
#endif
static bool use_custom_res = true;
static bool force_res = false;

// Debug

static bool use_debug_profiler = false;
#ifdef DEBUG_ENABLED
static bool debug_collisions = false;
static bool debug_paths = false;
static bool debug_navigation = false;
static bool debug_avoidance = false;
static bool debug_canvas_item_redraw = false;
static bool debug_mute_audio = false;
#endif
static int max_fps = -1;
static int frame_delay = 0;
static int audio_output_latency = 0;
static bool disable_render_loop = false;
static int fixed_fps = -1;
static MovieWriter* movie_writer = nullptr;
static bool disable_vsync = false;
static bool print_fps = false;
#ifdef TOOLS_ENABLED
static bool editor_pseudolocalization = false;
static bool dump_gdextension_interface = false;
static bool dump_gdextension_interface_header = false;
static bool dump_extension_api = false;
static bool include_docs_in_extension_api_dump = false;
static bool validate_extension_api = false;
static String validate_extension_api_file;
#endif
bool profile_gpu = false;

// Constants.

static const String NULL_DISPLAY_DRIVER("headless");
static const String EMBEDDED_DISPLAY_DRIVER("embedded");
static const String NULL_AUDIO_DRIVER("Dummy");

// The length of the longest column in the command-line help we should align to
// (excluding the 2-space left and right margins).
// Currently, this is `--export-release <preset> <path>`.
static const int OPTION_COLUMN_LENGTH = 32;

/* Helper methods */

bool Main::is_cmdline_tool() { return cmdline_tool; }

#ifdef TOOLS_ENABLED
const Vector<String>& Main::get_forwardable_cli_arguments(Main::CLIScope p_scope)
{
	return forwardable_cli_arguments[p_scope];
}
#endif

static String unescape_cmdline(const String& p_str) { return p_str.replace("%20", " "); }

static String get_full_version_string()
{
	String hash = String(VLTR_VERSION_HASH);
	if (!hash.is_empty()) {
		hash = "." + hash.left(9);
	}
	return String(VLTR_VERSION_FULL_BUILD) + hash;
}

#if defined(TOOLS_ENABLED) && defined(MODULE_GDSCRIPT_ENABLED)
static Vector<String> get_files_with_extension(const String& p_root, const String& p_extension)
{
	Vector<String> paths;

	Ref<DirAccess> dir = DirAccess::open(p_root);
	if (dir.is_valid()) {
		dir->list_dir_begin();
		String fn = dir->get_next();
		while (!fn.is_empty()) {
			if (!dir->current_is_hidden() && fn != "." && fn != "..") {
				if (dir->current_is_dir()) {
					paths.append_array(get_files_with_extension(p_root.path_join(fn), p_extension));
				}
				else if (fn.get_extension() == p_extension) {
					paths.append(p_root.path_join(fn));
				}
			}
			fn = dir->get_next();
		}
		dir->list_dir_end();
	}

	return paths;
}
#endif

void finalize_physics()
{
#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::is_initialized()) {
		PhysicsServer3D::finish();
		PhysicsServer3D::finalize();
	}
#endif // PHYSICS_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::finish();
		PhysicsServer2D::finalize();
	}
#endif // PHYSICS_2D_DISABLED
}

void finalize_display()
{
	ShaderLanguage::finish();
	Renderer::finalize();
	DisplayServer::finalize();
	AccessibilityServer::finalize();
}

void initialize_theme_db() { ThemeDB::initialize(); }

void finalize_theme_db() { ThemeDB::finalize(); }

// #define DEBUG_INIT
#ifdef DEBUG_INIT
#define MAIN_PRINT(m_txt) __print_line(m_txt)
#else
#define MAIN_PRINT(m_txt)
#endif

void Main::print_header(bool p_rich)
{
	if (VLTR_VERSION_TIMESTAMP > 0) {
		// Version timestamp available.
		if (p_rich) {
			Engine::print_header_rich(
				"\u001b[38;5;39m" + String(VLTR_VERSION_NAME) + "\u001b[0m v" +
				get_full_version_string() + " (" +
				Time::get_datetime_string_from_unix_time(VLTR_VERSION_TIMESTAMP, true) +
				" UTC) - \u001b[4m" + String(VLTR_VERSION_WEBSITE));
		}
		else {
			Engine::print_header(
				String(VLTR_VERSION_NAME) + " v" + get_full_version_string() + " (" +
				Time::get_datetime_string_from_unix_time(VLTR_VERSION_TIMESTAMP, true) +
				" UTC) - " + String(VLTR_VERSION_WEBSITE));
		}
	}
	else {
		if (p_rich) {
			Engine::print_header_rich("\u001b[38;5;39m" + String(VLTR_VERSION_NAME) +
									  "\u001b[0m v" + get_full_version_string() + " - \u001b[4m" +
									  String(VLTR_VERSION_WEBSITE));
		}
		else {
			Engine::print_header(String(VLTR_VERSION_NAME) + " v" + get_full_version_string() +
								 " - " + String(VLTR_VERSION_WEBSITE));
		}
	}
}

/**
 * Prints a copyright notice in the command-line help with colored text. A newline is
 * automatically added at the end.
 */
void Main::print_help_copyright(const char* p_notice)
{
	OS::print("\u001b[90m%s\u001b[0m\n", p_notice);
}

/**
 * Prints a title in the command-line help with colored text. A newline is
 * automatically added at beginning and at the end.
 */
void Main::print_help_title(const char* p_title)
{
	OS::print("\n\u001b[1;93m%s:\u001b[0m\n", p_title);
}

/**
 * Returns the option string with required and optional arguments colored separately from the rest
 * of the option. This color replacement must be done *after* calling `rpad()` for the length
 * padding to be done correctly.
 */
String Main::format_help_option(const char* p_option)
{
	return (String(p_option)
				.rpad(OPTION_COLUMN_LENGTH)
				.replace("[", "\u001b[96m[")
				.replace("]", "]\u001b[0m")
				.replace("<", "\u001b[95m<")
				.replace(">", ">\u001b[0m"));
}

/**
 * Prints an option in the command-line help with colored text. No newline is
 * added at the end. `p_availability` denotes which build types the argument is
 * available in. Support in release export templates implies support in debug
 * export templates and editor. Support in debug export templates implies
 * support in editor.
 */
void Main::print_help_option(
	const char* p_option, const char* p_description, CLIOptionAvailability p_availability)
{
	const bool option_empty = (p_option && !p_option[0]);
	if (!option_empty) {
		const char* availability_badge = "";
		switch (p_availability) {
		case CLI_OPTION_AVAILABILITY_EDITOR:
			availability_badge = "\u001b[1;91mE";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG:
			availability_badge = "\u001b[1;94mD";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE:
			availability_badge = "\u001b[1;93mX";
			break;
		case CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE:
			availability_badge = "\u001b[1;92mR";
			break;
		case CLI_OPTION_AVAILABILITY_HIDDEN:
			// Use for multiline option names (but not when the option name is empty).
			availability_badge = " ";
			break;
		}
		OS::print("  \u001b[92m%s  %s\u001b[0m  %s", format_help_option(p_option).utf8().ptr(),
			availability_badge, p_description);
	}
	else {
		// Make continuation lines for descriptions faint if the option name is empty.
		OS::print("  \u001b[92m%s   \u001b[0m  \u001b[90m%s",
			format_help_option(p_option).utf8().ptr(), p_description);
	}
}

void Main::print_help(const char* p_binary)
{
	print_header(true);
	print_help_copyright("Free and open source software under the terms of the MIT license.");
	print_help_copyright("(c) 2014-present Godot Engine contributors. (c) 2007-present Juan "
						 "Linietsky, Ariel Manzur.");

	print_help_title("Usage");
	OS::print("  %s \u001b[96m[options] [path to \"project.vltr\" file]\u001b[0m\n", p_binary);

#if defined(TOOLS_ENABLED)
	print_help_title("Option legend (this build = editor)");
#elif defined(DEBUG_ENABLED)
	print_help_title("Option legend (this build = debug export template)");
#else
	print_help_title("Option legend (this build = release export template)");
#endif

	OS::print("  \u001b[1;92mR\u001b[0m  Available in editor builds, debug export "
			  "templates and release export templates.\n");
#ifdef DEBUG_ENABLED
	OS::print(
		"  \u001b[1;94mD\u001b[0m  Available in editor builds and debug export templates only.\n");
#endif
#if defined(OVERRIDE_PATH_ENABLED)
	OS::print("  \u001b[1;93mX\u001b[0m  Only available in editor builds, and "
			  "export templates compiled with `disable_path_overrides=false`.\n");
#endif
#ifdef TOOLS_ENABLED
	OS::print("  \u001b[1;91mE\u001b[0m  Only available in editor builds.\n");
#endif

	print_help_title("General options");
	print_help_option("-h, --help", "Display this help message.\n");
	print_help_option("--version", "Display the version string.\n");
	print_help_option("-v, --verbose", "Use verbose stdout mode.\n");
	print_help_option(
		"--quiet", "Quiet mode, silences stdout messages. Errors are still displayed.\n");
	print_help_option("--no-header",
		"Do not print engine version and rendering driver/method header on startup.\n");

	print_help_title("Run options");
	print_help_option("--, ++",
		"Separator for user-provided arguments. Following arguments are not used by the "
		"engine, but can be read from `OS.get_cmdline_user_args()`.\n");
#ifdef TOOLS_ENABLED
	print_help_option("-e, --editor", "Start the editor instead of running the scene.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("-p, --project-manager",
		"Start the project manager, even if a project is auto-detected.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--recovery-mode",
		"Start the editor in recovery mode, which disables features that can typically cause "
		"startup crashes, such as tool scripts, editor plugins, GDExtension addons, and others.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--debug-server <uri>",
		"Start the editor debug server (<protocol>://<host/IP>[:port], e.g. "
		"tcp://127.0.0.1:6007)\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dap-port <port>",
		"Use the specified port for the GDScript Debug Adapter Protocol. Recommended port range "
		"[1024, 49151].\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#if defined(MODULE_GDSCRIPT_ENABLED) && !defined(GDSCRIPT_NO_LSP)
	print_help_option("--lsp-port <port>",
		"Use the specified port for the GDScript Language Server Protocol. Recommended port range "
		"[1024, 49151].\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // MODULE_GDSCRIPT_ENABLED && !GDSCRIPT_NO_LSP
#endif
	print_help_option("--quit", "Quit after the first iteration.\n");
	print_help_option(
		"--quit-after <int>", "Quit after the given number of iterations. Set to 0 to disable.\n");
	print_help_option(
		"-l, --language <locale>", "Use a specific locale (<locale> being a two-letter code).\n");
#if defined(OVERRIDE_PATH_ENABLED)
	print_help_option("--path <directory>",
		"Path to a project (<directory> must contain a \"project.vltr\" file).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--scene <path>",
		"Path or UID of a scene in the project that should be started.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED)
#if defined(OVERRIDE_PATH_ENABLED) || defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
	print_help_option("--main-pack <file>", "Path to a pack (.pck) file to load.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(ANDROID_ENABLED) || defined(WEB_ENABLED)

#ifdef DISABLE_DEPRECATED
	print_help_option("--render-thread <mode>", "Render thread mode (\"safe\", \"separate\").\n");
#else
	print_help_option("--render-thread <mode>",
		"Render thread mode (\"unsafe\" [deprecated], \"safe\", \"separate\").\n");
#endif // DISABLE_DEPRECATED
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	print_help_option("--remote-fs <address>", "Remote filesystem (<host/IP>[:<port>] address).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--remote-fs-password <password>", "Password for remote filesystem.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)

	print_help_option("--audio-driver <driver>", "Audio driver [");
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		if (i > 0) {
			OS::print(", ");
		}
		OS::print("\"%s\"", AudioDriverManager::get_driver(i)->get_name());
	}
	OS::print("].\n");

	print_help_option("--display-driver <driver>", "Display driver (and rendering driver) [");
	for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
		if (i > 0) {
			OS::print(", ");
		}
		OS::print("\"%s\" (", DisplayServer::get_create_function_name(i));
		Vector<String> rd = DisplayServer::get_create_function_rendering_drivers(i);
		for (int j = 0; j < rd.size(); j++) {
			if (j > 0) {
				OS::print(", ");
			}
			OS::print("\"%s\"", rd[j].utf8().get_data());
		}
		OS::print(")");
	}
	OS::print("].\n");
	print_help_option("--audio-output-latency <ms>",
		"Override audio output latency in milliseconds (default is 15 ms).\n");
	print_help_option("", "Lower values make sound playback more reactive but increase CPU usage, "
						  "and may result in audio cracking if the CPU can't keep up.\n");

	print_help_option("--rendering-method <renderer>", "Renderer name. Requires driver support.\n");
	print_help_option(
		"--rendering-driver <driver>", "Rendering driver (depends on display driver).\n");
	print_help_option("--gpu-index <device_index>",
		"Use a specific GPU (only available on the Forward+/Mobile renderers; run with --verbose "
		"to get a list of available devices).\n");
	print_help_option("--text-driver <driver>",
		"Text driver (used for font rendering, bidirectional support and shaping).\n");
	print_help_option("--tablet-driver <driver>", "Pen tablet input driver.\n");
	print_help_option("--headless",
		"Enable headless mode (--display-driver headless --audio-driver Dummy). "
		"Useful for servers and with --script.\n");
	print_help_option("--log-file <file>", "Write output/error log to the specified path instead "
										   "of the default location defined by the project.\n");
	print_help_option("", "<file> path should be absolute or relative to the project directory.\n");
	print_help_option("--write-movie <file>",
		"Write a video to the specified path (usually with .avi or .png extension).\n");
	print_help_option(
		"", "--fixed-fps is forced when enabled, but it can be used to change movie FPS.\n");
	print_help_option(
		"", "--disable-vsync can speed up movie writing but makes interaction more difficult.\n");
	print_help_option("", "--quit-after can be used to specify the number of frames to write.\n");

	print_help_title("Display options");
	print_help_option("-f, --fullscreen", "Request fullscreen mode.\n");
	print_help_option("-m, --maximized", "Request a maximized window.\n");
	print_help_option("-w, --windowed", "Request windowed mode.\n");
	print_help_option("-t, --always-on-top", "Request an always-on-top window.\n");
	print_help_option("--resolution <W>x<H>", "Request window resolution.\n");
	print_help_option("--position <X>,<Y>", "Request window position.\n");
	print_help_option("--screen <N>", "Request window screen.\n");
	print_help_option("--single-window", "Use a single window (no separate subwindows).\n");
#ifndef _3D_DISABLED
	print_help_option(
		"--xr-mode <mode>", "Select XR (Extended Reality) mode [\"default\", \"off\", \"on\"].\n");
#endif
	print_help_option("--wid <window_id>", "Request parented to window.\n");
	print_help_option("--accessibility <mode>",
		"Select accessibility mode ['auto' (when screen reader is "
		"running, default), 'always', 'disabled'].\n");
	print_help_option(
		"--accessibility-driver <driver>", "Select accessibility driver ['accesskit', 'dummy'].\n");

	print_help_title("Debug options");
	print_help_option("-d, --debug", "Debug (local stdout debugger).\n");
	print_help_option("-b, --breakpoints",
		"Breakpoint list as source::line comma-separated pairs, no spaces (use %%20 instead).\n");
	print_help_option(
		"--ignore-error-breaks", "If debugger is connected, prevents sending error breakpoints.\n");
	print_help_option("--profiling", "Enable profiling in the script debugger.\n");
	print_help_option("--gpu-profile",
		"Show a GPU profile of the tasks that took the most time during frame rendering.\n");
	print_help_option("--gpu-validation", "Enable graphics API validation layers for debugging.\n");
#ifdef DEBUG_ENABLED
	print_help_option("--gpu-abort",
		"Abort on graphics API usage errors (usually validation layer errors). May help see the "
		"problem if your system freezes.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
#endif
	print_help_option("--generate-spirv-debug-info",
		"Generate SPIR-V debug information (Vulkan only). This "
		"allows source-level shader debugging with RenderDoc.\n");
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
	print_help_option("--extra-gpu-memory-tracking",
		"Enables additional memory tracking (see class reference for "
		"`RenderingDevice.get_driver_and_device_memory_report()` and linked methods). Currently "
		"only implemented for Vulkan. Enabling this feature may cause crashes on some systems due "
		"to buggy drivers or bugs in the Vulkan Loader. See "
		"https://github.com/godotengine/godot/issues/95967\n");
	print_help_option("--accurate-breadcrumbs",
		"Force barriers between breadcrumbs. Useful for narrowing down a command causing GPU "
		"resets. Currently only implemented for Vulkan.\n");
#endif
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	print_help_option("--remote-debug <uri>",
		"Remote debug (<protocol>://<host/IP>[:<port>], e.g. tcp://127.0.0.1:6007).\n");
#endif
	print_help_option("--single-threaded-scene",
		"Force scene tree to run in single-threaded mode. Sub-thread "
		"groups are disabled and run on the main thread.\n");
#ifdef DEBUG_ENABLED
	print_help_option("--debug-collisions", "Show collision shapes when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-paths", "Show path lines when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-navigation", "Show navigation polygons when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-avoidance",
		"Show navigation avoidance debug visuals when running the scene.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-stringnames",
		"Print all String allocations to stdout when the engine quits.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);
	print_help_option("--debug-canvas-item-redraw",
		"Display a rectangle each time a canvas item requests a redraw (useful to troubleshoot low "
		"processor mode).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG);

#endif
	print_help_option("--max-fps <fps>",
		"Set a maximum number of frames per second rendered (can be used to "
		"limit power usage). A value of 0 results in unlimited framerate.\n");
	print_help_option("--frame-delay <ms>",
		"Simulate high CPU load (delay each frame by <ms> milliseconds). Do "
		"not use as a FPS limiter; use --max-fps instead.\n");
	print_help_option("--time-scale <scale>",
		"Force time scale (higher values are faster, 1.0 is normal speed).\n");
	print_help_option("--disable-vsync",
		"Forces disabling of vertical synchronization, even if enabled in the project settings. "
		"Does not override driver-level V-Sync enforcement.\n");
	print_help_option("--disable-render-loop",
		"Disable render loop so rendering only occurs when called explicitly from script.\n");
	print_help_option(
		"--disable-crash-handler", "Disable crash handler when supported by the platform code.\n");
	print_help_option("--fixed-fps <fps>", "Force a fixed number of frames per second. This "
										   "setting disables real-time synchronization.\n");
	print_help_option("--delta-smoothing <enable>",
		"Enable or disable frame delta smoothing [\"enable\", \"disable\"].\n");
	print_help_option("--print-fps", "Print the frames per second to the stdout.\n");
#ifdef TOOLS_ENABLED
	print_help_option("--editor-pseudolocalization",
		"Enable pseudolocalization for the editor and the project manager.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif

#if defined(OVERRIDE_PATH_ENABLED) || defined(TESTS_ENABLED)
	print_help_title("Standalone tools");
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(TESTS_ENABLED)
#if defined(OVERRIDE_PATH_ENABLED)
	print_help_option(
		"-s, --script <script>", "Run a script.\n", CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--main-loop <main_loop_name>",
		"Run a MainLoop specified by its global class name.\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
	print_help_option("--check-only", "Only parse for errors and quit (use with --script).\n",
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE);
#endif // defined(OVERRIDE_PATH_ENABLED)
#ifdef TOOLS_ENABLED
	print_help_option("--import",
		"Starts the editor, waits for any resources to be imported, and then quits.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-release <preset> <path>",
		"Export the project in release mode using the given preset and output path. The preset "
		"name should match one defined in \"export_presets.cfg\".\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("", "<path> should be absolute or relative to the project directory, and "
						  "include the filename for the binary (e.g. \"builds/game.exe\").\n");
	print_help_option("", "The target directory must exist.\n");
	print_help_option("--export-debug <preset> <path>",
		"Export the project in debug mode using the given preset and output path. See "
		"--export-release description for other considerations.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-pack <preset> <path>",
		"Export the project data only using the given preset and output path. The <path> extension "
		"determines whether it will be in PCK or ZIP format.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--export-patch <preset> <path>",
		"Export pack with changed files only. See --export-pack description for other "
		"considerations.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--patches <paths>",
		"List of patches to use with --export-patch. The list is comma-separated.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--install-android-build-template",
		"Install the Android build template. Used in conjunction with --export-release or "
		"--export-debug.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#ifndef DISABLE_DEPRECATED
	// Commands are long; split the description to a second line.
	print_help_option("--convert-3to4 ", "\n", CLI_OPTION_AVAILABILITY_HIDDEN);
	print_help_option("  [max_file_kb] [max_line_size]",
		"Converts project from Godot 3.x to Godot 4.x.\n", CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--validate-conversion-3to4 ", "\n", CLI_OPTION_AVAILABILITY_HIDDEN);
	print_help_option("  [max_file_kb] [max_line_size]",
		"Shows what elements will be renamed when converting project from Godot 3.x to Godot "
		"4.x.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // DISABLE_DEPRECATED
	print_help_option("--doctool [path]",
		"Dump the engine API reference to the given <path> (defaults to current directory) in XML "
		"format, merging if existing files are found.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--no-docbase", "Disallow dumping the base types (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--gdextension-docs",
		"Rather than dumping the engine API, generate API reference from all the GDExtensions "
		"loaded in the current project (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#ifdef MODULE_GDSCRIPT_ENABLED
	print_help_option("--gdscript-docs <path>",
		"Rather than dumping the engine API, generate API reference from the inline documentation "
		"in the GDScript files found in <path> (used with --doctool).\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif
	print_help_option("--build-solutions",
		"Build the scripting solutions (e.g. for C# projects). Implies --editor and requires a "
		"valid project to edit.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-gdextension-interface",
		"Generate a GDExtension header file \"gdextension_interface.h\" in the current folder. "
		"This file is the base file required to implement a GDExtension.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-gdextension-interface-json",
		"Generate a JSON dump of the GDExtension interface named \"gdextension_interface.json\" in "
		"the current folder.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-extension-api",
		"Generate a JSON dump of the Godot API for GDExtension bindings named "
		"\"extension_api.json\" in the current folder.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--dump-extension-api-with-docs",
		"Generate JSON dump of the Godot API like the previous option, but including "
		"documentation.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--validate-extension-api <path>",
		"Validate an extension API file dumped (with one of the two previous options) from a "
		"previous version of the engine to ensure API compatibility.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option(
		"", "If incompatibilities or errors are detected, the exit code will be non-zero.\n");
	print_help_option("--benchmark", "Benchmark the run time and print it to console.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
	print_help_option("--benchmark-file <path>",
		"Benchmark the run time and save it to a given file in JSON format. The path should be "
		"absolute.\n",
		CLI_OPTION_AVAILABILITY_EDITOR);
#endif // TOOLS_ENABLED
#ifdef TESTS_ENABLED
	print_help_option(
		"--test [--help]", "Run unit tests. Use --test --help for more information.\n");
#endif // TESTS_ENABLED
	OS::print("\n");
}

#ifndef TESTS_ENABLED
Error Main::test_setup() { ERR_FAIL_V(ERR_UNAVAILABLE); }

void Main::test_cleanup() {}
#else
// The order is the same as in `Main::setup()`, only core and some editor types
// are initialized here. This also combines `Main::setup2()` initialization.
Error Main::test_setup()
{
	Thread::make_main_thread();

	set_current_thread_safe_for_nodes(true);

	OS::initialize();

	CoreGlobals::print_ready = true;

	engine = memnew(Engine);

	register_core_types();
	register_core_driver_types();

	PackedData::initialize();

	register_core_settings(); // Here globals are present.

	TranslationServer::initialize();
	TextServerManager::initialize();

	if (TextServerManager::is_initialized()) {
		Ref<TextServer> ts;
		ts.instantiate();
		TextServerManager::add_interface(ts);
	}

	// From `Main::setup2()`.
	register_early_core_singletons();
	initialize_modules(MODULE_INITIALIZATION_LEVEL_CORE);
	register_core_extensions();

	register_core_singletons();

	/** INITIALIZE SERVERS **/
	register_server_types();
#ifndef XR_DISABLED
	XRServer::set_xr_mode(XRServer::XRMODE_OFF); // Skip in tests.
#endif // XR_DISABLED
	initialize_modules(MODULE_INITIALIZATION_LEVEL_SERVERS);

	TranslationServer::setup(); // register translations, load them, etc.
	if (!locale.is_empty()) {
		TranslationServer::set_locale(locale);
	}
	TranslationServer::load_project_translations(TranslationServer::get_main_domain());
	ResourceLoader::load_translation_remaps(); // load remaps for resources

	RasterizerDummy::make_current();
	rendering_server = memnew(Renderer());
	rendering_server->init();
	rendering_server->set_render_loop_enabled(false);

	// Initialize ThemeDB early so that scene types can register their theme items.
	// Default theme will be initialized later, after modules and ScriptServer are ready.
	initialize_theme_db();

#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::initialize();
#endif // NAVIGATION_3D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::initialize();
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::initialize();
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::initialize();
#endif // PHYSICS_2D_DISABLED

	register_scene_types();
	register_driver_types();

	register_scene_singletons();

	initialize_modules(MODULE_INITIALIZATION_LEVEL_SCENE);

#ifdef TOOLS_ENABLED
	ClassDB::set_current_api(ClassDB::API_EDITOR);
	register_editor_types();

	initialize_modules(MODULE_INITIALIZATION_LEVEL_EDITOR);

	ClassDB::set_current_api(ClassDB::API_CORE);
#endif
	register_platform_apis();

	// Theme needs modules to be initialized so that sub-resources can be loaded.
	ThemeDB::initialize_theme_noproject();

	ERR_FAIL_COND_V(TextServerManager::get_interface_count() == 0, ERR_CANT_CREATE);

	/* Use one with the most features available. */
	int max_features = 0;
	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		uint32_t features = TextServerManager::get_interface(i)->get_features();
		int feature_number = 0;
		while (features) {
			feature_number += features & 1;
			features >>= 1;
		}
		if (feature_number >= max_features) {
			max_features = feature_number;
			text_driver_idx = i;
		}
	}
	if (text_driver_idx >= 0) {
		Ref<TextServer> ts = TextServerManager::get_interface(text_driver_idx);
		TextServerManager::set_primary_interface(ts);
		if (ts->has_feature(TextServer::FEATURE_USE_SUPPORT_DATA)) {
			ts->load_support_data("res://" + ts->get_support_data_filename());
		}
	}
	else {
		ERR_FAIL_V_MSG(ERR_CANT_CREATE, "TextServer: Unable to create TextServer interface.");
	}

	ClassDB::set_current_api(ClassDB::API_NONE);

	_start_success = true;

	return OK;
}

// The order is the same as in `Main::cleanup()`.
void Main::test_cleanup()
{
	ERR_FAIL_COND(!_start_success);

	Thread::make_main_thread();

	// Printing in the usual way can become problematic during/after cleanup.
	CoreGlobals::print_ready = false;

	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		TextServerManager::get_interface(i)->cleanup();
	}

	ResourceLoader::remove_custom_loaders();
	ResourceSaver::remove_custom_savers();
	PropertyListHelper::clear_base_helpers();

#ifdef TOOLS_ENABLED
	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_EDITOR);
	unregister_editor_types();
#endif

	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_SCENE);

	unregister_platform_apis();
	unregister_driver_types();
	unregister_scene_types();

	finalize_theme_db();

	if (rendering_server) {
		rendering_server->sync();
		rendering_server->global_shader_parameters_clear();
		rendering_server->finish();
		memdelete(rendering_server);
	}

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::finalize();
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::finalize();
#endif // NAVIGATION_3D_DISABLED

	finalize_physics();

	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_SERVERS);
	unregister_server_types();

	EngineDebugger::deinitialize();
	OS::finalize();

#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();
	TranslationServer::finalize();
	TextServerManager::finalize();

	unregister_core_driver_types();
	unregister_core_extensions();
	uninitialize_modules(MODULE_INITIALIZATION_LEVEL_CORE);

	memdelete(engine);

	unregister_core_types();

	String::cleanup();

	OS::finalize_core();

	Thread::release_main_thread();
}
#endif // TESTS_ENABLED

int Main::test_entrypoint(int argc, char* argv[], bool& tests_need_run)
{
	for (int x = 0; x < argc; x++) {
		// Early return to ignore a possible user-provided "--test" argument.
		if ((strlen(argv[x]) == 2) &&
			((strncmp(argv[x], "--", 2) == 0) || (strncmp(argv[x], "++", 2) == 0))) {
			tests_need_run = false;
			return EXIT_SUCCESS;
		}
		if ((strncmp(argv[x], "--test", 6) == 0) && (strlen(argv[x]) == 6)) {
			tests_need_run = true;
#ifdef TESTS_ENABLED
			// TODO: need to come up with different test contexts.
			// Not every test requires high-level functionality like `ClassDB`.
			test_setup();
			int status = test_main(argc, argv);
			test_cleanup();
			return status;
#else
			ERR_PRINT("`--test` was specified on the command line, but this Godot binary was "
					  "compiled without support for unit tests. Aborting.\n"
					  "To be able to run unit tests, use the `tests=yes` SCons option when "
					  "compiling Godot.\n");
			return EXIT_FAILURE;
#endif
		}
	}
	tests_need_run = false;
	return EXIT_SUCCESS;
}

/* Engine initialization
 *
 * Consists of several methods that are called by each platform's specific main(argc, argv).
 * To fully understand engine init, one should therefore start from the platform's main and
 * see how it calls into the Main class' methods.
 *
 * The initialization is typically done in 3 steps (with the setup2 step triggered either
 * automatically by setup, or manually in the platform's main).
 *
 * - setup(execpath, argc, argv, p_second_phase) is the main entry point for all platforms,
 *   responsible for the initialization of all low level singletons and core types, and parsing
 *   command line arguments to configure things accordingly.
 *   If p_second_phase is true, it will chain into setup2() (default behavior). This is
 *   disabled on some platforms (Android, iOS) which trigger the second step in their own time.
 *
 * - setup2(p_main_tid_override) registers high level servers and singletons, displays the
 *   boot splash, then registers higher level types (scene, editor, etc.).
 *
 * - start() is the last step and that's where command line tools can run, or the main loop
 *   can be created eventually and the project settings put into action. That's also where
 *   the editor node is created, if relevant.
 *   start() does it own argument parsing for a subset of the command line arguments described
 *   in help, it's a bit messy and should be globalized with the setup() parsing somehow.
 */

static String game_lib_path;
static String s_initial_launch_cwd;

Error Main::setup(const char* execpath, int argc, char* argv[], bool p_second_phase)
{
	Thread::make_main_thread();
	set_current_thread_safe_for_nodes(true);

	OS::initialize();
	s_initial_launch_cwd = OS::get_cwd();

	CoreGlobals::print_ready = true;

#if !defined(OVERRIDE_PATH_ENABLED) && !defined(TOOLS_ENABLED)
	String old_cwd = OS::get_cwd();
#if defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
	String new_cwd = OS::get_bundle_resource_dir();
	if (new_cwd.is_empty() || !new_cwd.is_absolute_path()) {
		new_cwd = OS::get_executable_path().get_base_dir();
	}
#else
	String new_cwd = OS::get_executable_path().get_base_dir();
#endif
	if (!new_cwd.is_empty()) {
		OS::set_cwd(new_cwd);
	}
#endif

	// Benchmark tracking must be done after `OS::initialize()` as on some
	// platforms, it's used to set up the time utilities.
	OS::benchmark_begin_measure("Startup", "Main::Setup");

	MAIN_PRINT("Main: Initialize CORE");

	register_core_types();
	register_core_driver_types();

	MAIN_PRINT("Main: Initialize Globals");

	InputMap::initialize();

	// initialize internal ProjectSettings::Data struct
	ProjectSettings::initialize();

	register_core_settings(); // here globals are present

	TranslationServer::initialize();
	Performance::initialize();

	MAIN_PRINT("Main: Parse CMDLine");

	/* argument parsing and main creation */
	List<String> args;
	List<String> main_args;
	List<String> user_args;
	bool adding_user_args = false;
	List<String> platform_args = OS::get_cmdline_platform_args();

	// Add command line arguments.
	for (int i = 0; i < argc; i++) {
		args.push_back(String::utf8(argv[i]));
	}

	// Add arguments received from macOS LaunchService (URL schemas, file associations).
	for (const String& arg : platform_args) {
		args.push_back(arg);
	}

	List<String>::Element* I = args.front();

	while (I) {
		I->get() = unescape_cmdline(I->get().strip_edges());
		I = I->next();
	}

	String audio_driver = "";
	String project_path = ".";
	String debug_uri = "";
#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
	bool test_rd_creation = false;
	bool test_rd_support = false;
#endif
	bool skip_breakpoints = false;
	bool ignore_error_breaks = false;
	String main_pack;
	bool quiet_stdout = false;
	int separate_thread_render = -1; // Tri-state: -1 = not set, 0 = false, 1 = true.

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	String remotefs;
	String remotefs_pass;
#endif

	Vector<String> breakpoints;
	bool delta_smoothing_override = false;
	bool load_shell_env = false;

	String rendering_driver = "";
	String rendering_method = "";
	OS::RenderingSource rendering_driver_source = OS::RenderingSource::RENDERING_SOURCE_DEFAULT;
	OS::RenderingSource rendering_method_source = OS::RenderingSource::RENDERING_SOURCE_DEFAULT;
	String default_renderer = "";
	String default_renderer_mobile = "";
	String renderer_hints = "";

	PackedData::initialize();

#ifdef MINIZIP_ENABLED
	ZipArchive::initialize();
	PackedData::add_pack_source(PACK_SOURCE_ZIP);
#endif

	// Exit error code used in the `goto error` conditions.
	// It's returned as the program exit code. ERR_HELP is special cased and handled as success (0).
	Error exit_err = ERR_INVALID_PARAMETER;

	I = args.front();
	while (I) {
		List<String>::Element* N = I->next();

		const String& arg = I->get();

#ifdef MACOS_ENABLED
		// Ignore the process serial number argument passed by macOS Gatekeeper.
		// Otherwise, Godot would try to open a non-existent project on the first start and abort.
		if (arg.begins_with("-psn_")) {
			I = N;
			continue;
		}
#endif

#ifdef TOOLS_ENABLED
		if (arg == "--debug" || arg == "--verbose" || arg == "--disable-crash-handler") {
			forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
			forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(arg);
		}
		if (arg == "--single-window" || arg == "--editor-pseudolocalization") {
			forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
		}
		if (arg == "--audio-driver" || arg == "--display-driver" || arg == "--rendering-method" ||
			arg == "--rendering-driver" || arg == "--xr-mode" || arg == "-l" ||
			arg == "--language") {
			if (N) {
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(N->get());
			}
		}
		// If gpu is specified, both editor and debug instances started from editor will inherit.
		if (arg == "--gpu-index") {
			if (N) {
				const String& next_arg = N->get();
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_TOOL].push_back(next_arg);
				forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(arg);
				forwardable_cli_arguments[CLI_SCOPE_PROJECT].push_back(next_arg);
			}
		}
#endif

		if (adding_user_args) {
			user_args.push_back(arg);
		}
		else if (arg == "-h" || arg == "--help" || arg == "/?") { // display help

			show_help = true;
			exit_err = ERR_HELP; // Hack to force an early exit in `main()` with a success code.
			goto error;

		}
		else if (arg == "--version") {
			__print_line(get_full_version_string());
			exit_err = ERR_HELP; // Hack to force an early exit in `main()` with a success code.
			goto error;

		}
		else if (arg == "--build-game") {
			String build_target = s_initial_launch_cwd.is_empty() ? OS::get_cwd() : s_initial_launch_cwd;
			if (N && !N->get().begins_with("-")) {
				build_target = N->get();
				N = N->next();
			}
			bool ok = GameModule::build_project(build_target);
			exit_err = ok ? ERR_HELP : ERR_COMPILATION_FAILED;
			goto error;
		}
		else if (arg == "-v" || arg == "--verbose") { // verbose output

			OS::_verbose_stdout = true;
		}
		else if (arg == "-q" || arg == "--quiet") { // quieter output

			quiet_stdout = true;

		}
		else if (arg == "--no-header") {
			Engine::_print_header = false;

		}
		else if (arg == "--audio-driver") { // audio driver

			if (N) {
				audio_driver = N->get();

				bool found = false;
				for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
					if (audio_driver == AudioDriverManager::get_driver(i)->get_name()) {
						found = true;
					}
				}

				if (!found) {
					OS::print("Unknown audio driver '%s', aborting.\nValid options are ",
						audio_driver.utf8().get_data());

					for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
						if (i == AudioDriverManager::get_driver_count() - 1) {
							OS::print(" and ");
						}
						else if (i != 0) {
							OS::print(", ");
						}

						OS::print("'%s'", AudioDriverManager::get_driver(i)->get_name());
					}

					OS::print(".\n");

					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing audio driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--audio-output-latency") {
			if (N) {
				audio_output_latency = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing audio output latency argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--text-driver") {
			if (N) {
				text_driver = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing text driver argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--display-driver") { // force video driver

			if (N) {
				display_driver = N->get();

				bool found = false;
				for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
					if (display_driver == DisplayServer::get_create_function_name(i)) {
						found = true;
					}
				}

				if (!found) {
					OS::print("Unknown display driver '%s', aborting.\nValid options are ",
						display_driver.utf8().get_data());

					for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
						if (i == DisplayServer::get_create_function_count() - 1) {
							OS::print(" and ");
						}
						else if (i != 0) {
							OS::print(", ");
						}

						OS::print("'%s'", DisplayServer::get_create_function_name(i));
					}

					OS::print(".\n");

					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing display driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--rendering-method") {
			if (N) {
				rendering_method = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing renderer name argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--rendering-driver") {
			if (N) {
				rendering_driver = N->get();
				rendering_driver_source = OS::RenderingSource::RENDERING_SOURCE_COMMANDLINE;
				N = N->next();
			}
			else {
				OS::print("Missing rendering driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "-f" || arg == "--fullscreen") { // force fullscreen
			init_fullscreen = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_FULLSCREEN;
		}
		else if (arg == "-m" || arg == "--maximized") { // force maximized window
			init_maximized = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_MAXIMIZED;
		}
		else if (arg == "-w" || arg == "--windowed") { // force windowed window

			init_windowed = true;
		}
		else if (arg == "--gpu-index") {
			if (N) {
				Engine::gpu_idx = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing GPU index argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--gpu-validation") {
			Engine::use_validation_layers = true;
#ifdef DEBUG_ENABLED
		}
		else if (arg == "--gpu-abort") {
			Engine::abort_on_gpu_errors = true;
#endif
		}
		else if (arg == "--generate-spirv-debug-info") {
			Engine::generate_spirv_debug_info = true;
#if defined(DEBUG_ENABLED) || defined(DEV_ENABLED)
		}
		else if (arg == "--extra-gpu-memory-tracking") {
			Engine::extra_gpu_memory_tracking = true;
		}
		else if (arg == "--accurate-breadcrumbs") {
			Engine::accurate_breadcrumbs = true;
#endif
		}
		else if (arg == "--tablet-driver") {
			if (N) {
				tablet_driver = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing tablet driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--delta-smoothing") {
			if (N) {
				String string = N->get();
				bool recognized = false;
				if (string == "enable") {
					OS::set_delta_smoothing(true);
					delta_smoothing_override = true;
					recognized = true;
				}
				if (string == "disable") {
					OS::set_delta_smoothing(false);
					delta_smoothing_override = false;
					recognized = true;
				}
				if (!recognized) {
					OS::print("Delta-smoothing argument not recognized, aborting.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing delta-smoothing argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--single-window") { // force single window

			single_window = true;
		}
		else if (arg == "--accessibility") {
			if (N) {
				String string = N->get();
				if (string == "auto") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_AUTO;
					accessibility_mode_set = true;
				}
				else if (string == "always") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_ALWAYS;
					accessibility_mode_set = true;
				}
				else if (string == "disabled") {
					accessibility_mode =
						AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED;
					accessibility_mode_set = true;
				}
				else {
					OS::print("Accessibility mode argument not recognized, aborting.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing accessibility mode argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--accessibility-driver") {
			if (N) {
				String string = N->get();
				accessibility_driver_name = string;
				N = N->next();
			}
			else {
				OS::print("Missing accessibility driver argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "-t" || arg == "--always-on-top") { // force always-on-top window

			init_always_on_top = true;
		}
		else if (arg == "--resolution") { // force resolution

			if (N) {
				String vm = N->get();

				if (!vm.contains_char('x')) { // invalid parameter format

					OS::print("Invalid resolution '%s', it should be e.g. '1280x720'.\n",
						vm.utf8().get_data());
					goto error;
				}

				int w = vm.get_slicec('x', 0).to_int();
				int h = vm.get_slicec('x', 1).to_int();

				if (w <= 0 || h <= 0) {
					OS::print("Invalid resolution '%s', width and height must be above 0.\n",
						vm.utf8().get_data());
					goto error;
				}

				window_size.width = w;
				window_size.height = h;
				force_res = true;

				N = N->next();
			}
			else {
				OS::print("Missing resolution argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--screen") { // set window screen

			if (N) {
				init_screen = N->get().to_int();
				init_use_custom_screen = true;

				N = N->next();
			}
			else {
				OS::print("Missing screen argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--position") { // set window position

			if (N) {
				String vm = N->get();

				if (!vm.contains_char(',')) { // invalid parameter format

					OS::print("Invalid position '%s', it should be e.g. '80,128'.\n",
						vm.utf8().get_data());
					goto error;
				}

				int x = vm.get_slicec(',', 0).to_int();
				int y = vm.get_slicec(',', 1).to_int();

				init_custom_pos = Point2(x, y);
				init_use_custom_pos = true;

				N = N->next();
			}
			else {
				OS::print("Missing position argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--headless") { // enable headless mode (no audio, no rendering).

			audio_driver = NULL_AUDIO_DRIVER;
			display_driver = NULL_DISPLAY_DRIVER;

		}
		else if (arg == "--embedded") { // Enable embedded mode.
#ifdef MACOS_ENABLED
			display_driver = EMBEDDED_DISPLAY_DRIVER;
#else
			OS::print("--embedded is only supported on macOS, aborting.\n");
			goto error;
#endif
		}
		else if (arg == "--log-file") { // write to log file

			if (N) {
				log_file = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing log file path argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--profiling") { // enable profiling

			use_debug_profiler = true;

		}
		else if (arg == "-l" || arg == "--language") { // language

			if (N) {
				locale = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing language argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--remote-fs") { // remote filesystem

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				remotefs = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing remote filesystem address, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-fs` was specified on the command line, but this Godot binary was "
					  "compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--remote-fs-password") { // remote filesystem password

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				remotefs_pass = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing remote filesystem password, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-fs-password` was specified on the command line, but this Godot "
					  "binary was compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif										   // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--render-thread") { // render thread mode

			if (N) {
				if (N->get() == "safe") {
					separate_thread_render = 0;
#ifndef DISABLE_DEPRECATED
				}
				else if (N->get() == "unsafe") {
					OS::print("The --render-thread unsafe option is unsupported "
							  "in Godot 4 and will be removed.\n");
					separate_thread_render = 0;
#endif
				}
				else if (N->get() == "separate") {
					separate_thread_render = 1;
				}
				else {
					OS::print("Unknown render thread mode, aborting.\n");
#ifdef DISABLE_DEPRECATED
					OS::print("Valid options are 'safe' and 'separate'.\n");
#else
					OS::print("Valid options are 'unsafe', 'safe' and 'separate'.\n");
#endif
					goto error;
				}

				N = N->next();
			}
			else {
				OS::print("Missing render thread mode argument, aborting.\n");
				goto error;
			}
#ifdef TOOLS_ENABLED
		}
		else if (arg == "-e" || arg == "--editor") { // starts editor

			editor = true;
		}
		else if (arg == "-p" || arg == "--project-manager") { // starts project manager
			project_manager = true;
		}
		else if (arg == "--recovery-mode") { // Enables recovery mode.
			recovery_mode = true;
		}
		else if (arg == "--debug-server") {
			if (N) {
				debug_server_uri = N->get();
				if (!debug_server_uri.contains("://")) { // wrong address
					OS::print("Invalid debug server uri. It should be of the form "
							  "<protocol>://<bind_address>:<port>.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing remote debug server uri, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--single-threaded-scene") {
			single_threaded_scene = true;
		}
		else if (arg == "--build-solutions") { // Build the scripting solution such C#

			auto_build_solutions = true;
			editor = true;
			cmdline_tool = true;
		}
		else if (arg == "--dump-gdextension-interface") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_gdextension_interface_header = true;
			__print_line("Dumping GDExtension interface header file");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-gdextension-interface-json") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_gdextension_interface = true;
			__print_line("Dumping GDExtension interface json file");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-extension-api") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_extension_api = true;
			__print_line("Dumping Extension API");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--dump-extension-api-with-docs") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			dump_extension_api = true;
			include_docs_in_extension_api_dump = true;
			__print_line("Dumping Extension API including documentation");
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);
		}
		else if (arg == "--validate-extension-api") {
			// Register as an editor instance to use low-end fallback if relevant.
			editor = true;
			cmdline_tool = true;
			validate_extension_api = true;
			// Hack. Not needed but otherwise we end up detecting that this should
			// run the project instead of a cmdline tool.
			// Needs full refactoring to fix properly.
			main_args.push_back(arg);

			if (N) {
				validate_extension_api_file = N->get();

				N = N->next();
			}
			else {
				OS::print(
					"Missing file to load argument after --validate-extension-api, aborting.");
				goto error;
			}
		}
		else if (arg == "--import") {
			editor = true;
			cmdline_tool = true;
			wait_for_import = true;
			quit_after = 1;
		}
		else if (arg == "--export-release" || arg == "--export-debug" || arg == "--export-pack" ||
				   arg == "--export-patch") { // Export project
			// Actually handling is done in start().
			editor = true;
			cmdline_tool = true;
			wait_for_import = true;
			main_args.push_back(arg);
		}
		else if (arg == "--patches") {
			if (N) {
				// Actually handling is done in start().
				main_args.push_back(arg);
				main_args.push_back(N->get());

				N = N->next();
			}
			else {
				OS::print("Missing comma-separated list of patches after --patches, aborting.\n");
				goto error;
			}
#ifndef DISABLE_DEPRECATED
		}
		else if (arg == "--export") { // For users used to 3.x syntax.
			OS::print(
				"The Godot 3 --export option was changed to more explicit --export-release / "
				"--export-debug / --export-pack options.\nSee the --help output for details.\n");
			goto error;
		}
		else if (arg == "--convert-3to4" || arg == "--validate-conversion-3to4") {
			cmdline_tool = true;
			main_args.push_back(arg);
#endif // DISABLE_DEPRECATED
		}
		else if (arg == "--doctool") {
			// Actually handling is done in start().
			cmdline_tool = true;

			// `--doctool` implies `--headless` to avoid spawning an unnecessary window
			// and speed up class reference generation.
			audio_driver = NULL_AUDIO_DRIVER;
			display_driver = NULL_DISPLAY_DRIVER;
			main_args.push_back(arg);
#ifdef MODULE_GDSCRIPT_ENABLED
		}
		else if (arg == "--gdscript-docs") {
			if (N) {
				project_path = N->get();
				// Will be handled in start()
				main_args.push_back(arg);
				main_args.push_back(N->get());
				N = N->next();
				// GDScript docgen requires Autoloads, but loading those also creates a main loop.
				// This forces main loop to quit without adding more GDScript-specific exceptions to
				// setup.
				quit_after = 1;
			}
			else {
				OS::print("Missing relative or absolute path to project for "
						  "--gdscript-docs, aborting.\n");
				goto error;
			}
#endif // MODULE_GDSCRIPT_ENABLED
#endif // TOOLS_ENABLED

		}
		else if (arg == "--path") { // set path of project to start or edit
#if defined(OVERRIDE_PATH_ENABLED)
			if (N) {
				String p = N->get();
				if (OS::set_cwd(p) != OK) {
					OS::print(
						"Invalid project path specified: \"%s\", aborting.\n", p.utf8().get_data());
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing relative or absolute path, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--path` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif								  // defined(OVERRIDE_PATH_ENABLED)
		}
		else if (arg == "--game-lib") {
			if (N) {
				game_lib_path = N->get();
				N = N->next();
			}
			else {
				OS::print("Missing path to dynamic game module for --game-lib, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--quit") { // Auto quit at the end of the first main loop iteration
			quit_after = 1;
#ifdef TOOLS_ENABLED
			wait_for_import = true;
#endif
		}
		else if (arg == "--quit-after") { // Quit after the given number of iterations
			if (N) {

				quit_after = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing number of iterations, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--game-lib") {
			if (N) {
				game_lib_path = N->get();
				main_args.push_back(arg);
				main_args.push_back(game_lib_path);
				N = N->next();
			}
			else {
				OS::print("Missing path to game library after --game-lib, aborting.\n");
				goto error;
			}
		}
		else if (arg.ends_with("project.vltr")) {
#if defined(OVERRIDE_PATH_ENABLED)
			String path;
			String file = arg;
			int sep = MAX(file.rfind_char('/'), file.rfind_char('\\'));
			if (sep == -1) {
				path = ".";
			}
			else {
				path = file.substr(0, sep);
			}
			if (OS::set_cwd(path) == OK) {
				// path already specified, don't override
			}
			else {
				project_path = path;
			}
#ifdef TOOLS_ENABLED
			editor = true;
#endif
#else
			ERR_PRINT("`project.vltr` path was specified on the command line, but this Godot "
					  "binary was compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif														// defined(OVERRIDE_PATH_ENABLED)
		}
		else if (arg == "-b" || arg == "--breakpoints") { // add breakpoints

			if (N) {
				String bplist = N->get();
				breakpoints = bplist.split(",");
				N = N->next();
			}
			else {
				OS::print("Missing list of breakpoints, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--max-fps") { // set maximum rendered FPS

			if (N) {
				max_fps = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing maximum FPS argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--frame-delay") { // force frame delay

			if (N) {
				frame_delay = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing frame delay argument, aborting.\n");
				goto error;
			}

		}
		else if (arg == "--time-scale") { // force time scale

			if (N) {
				Engine::set_time_scale(N->get().to_float());
				N = N->next();
			}
			else {
				OS::print("Missing time scale argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--main-pack") {
// Note: main-pack is always used on web and can't be disabled.
// Note: main-pack can be used on Android so long as it's located within the 'assets' directory
// which is in the executable.
#if defined(OVERRIDE_PATH_ENABLED) || defined(WEB_ENABLED) || defined(ANDROID_ENABLED)
			if (N) {
				main_pack = N->get();
				N = N->next();

#if defined(ANDROID_ENABLED) && !defined(OVERRIDE_PATH_ENABLED)
				// Validate that `main_pack` is located within the 'assets' directory.
				Ref<FileAccess> main_pack_fa = FileAccess::create_for_path(main_pack);
				if (main_pack_fa.is_valid()) {
					if (main_pack_fa->get_access_type() != FileAccess::ACCESS_RESOURCES) {
						ERR_PRINT("--main-pack is attempting to load from outside of the "
								  "executable, but this Godot binary was compiled without support "
								  "for path overrides. Aborting.\n"
								  "To be able to use it, use the `disable_path_overrides=no` SCons "
								  "option when compiling Godot.\n");
						goto error;
					}
				}
				else {
					ERR_PRINT("Invalid path to main pack file, aborting.\n");
					goto error;
				}
#endif // defined(ANDROID_ENABLED) && !defined(OVERRIDE_PATH_ENABLED)
			}
			else {
				OS::print("Missing path to main pack file, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--main-pack` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif // defined(OVERRIDE_PATH_ENABLED) || defined(WEB_ENABLED) || defined(ANDROID_ENABLED)

		}
		else if (arg == "-d" || arg == "--debug") {
			debug_uri = "local://";
			OS::_debug_stdout = true;
#if defined(DEBUG_ENABLED)
		}
		else if (arg == "--debug-collisions") {
			debug_collisions = true;
		}
		else if (arg == "--debug-paths") {
			debug_paths = true;
		}
		else if (arg == "--debug-navigation") {
			debug_navigation = true;
		}
		else if (arg == "--debug-avoidance") {
			debug_avoidance = true;
		}
		else if (arg == "--debug-canvas-item-redraw") {
			debug_canvas_item_redraw = true;
		}
		else if (arg == "--debug-mute-audio") {
			debug_mute_audio = true;
#endif // defined(DEBUG_ENABLED)
#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
		}
		else if (arg == "--test-rd-support") {
			test_rd_support = true;
		}
		else if (arg == "--test-rd-creation") {
			test_rd_creation = true;
#endif // defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
		}
		else if (arg == "--remote-debug") {
#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
			if (N) {
				debug_uri = N->get();
				if (!debug_uri.contains("://")) { // wrong address
					OS::print("Invalid debug host address, it should be of the "
							  "form <protocol>://<host/IP>:<port>.\n");
					goto error;
				}
				N = N->next();
			}
			else {
				OS::print("Missing remote debug host address, aborting.\n");
				goto error;
			}
#else
			ERR_PRINT("`--remote-debug` was specified on the command line, but this Godot binary "
					  "was compiled without debug. Aborting.\n"
					  "To be able to use it, use the `target=template_debug` SCons option when "
					  "compiling Godot.\n");
			goto error;
#endif										// defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)
		}
		else if (arg == "--editor-pid") { // not exposed to user
			if (N) {
				editor_pid = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing editor PID argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--disable-render-loop") {
			disable_render_loop = true;
		}
		else if (arg == "--fixed-fps") {
			if (N) {
				fixed_fps = N->get().to_int();
				N = N->next();
			}
			else {
				OS::print("Missing fixed-fps argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--write-movie") {
			if (N) {
				Engine::set_write_movie_path(N->get());
				N = N->next();
				if (fixed_fps == -1) {
					fixed_fps = 60;
				}
				OS::_writing_movie = true;
			}
			else {
				OS::print("Missing write-movie argument, aborting.\n");
				goto error;
			}
		}
		else if (arg == "--disable-vsync") {
			disable_vsync = true;
		}
		else if (arg == "--print-fps") {
			print_fps = true;
#ifdef TOOLS_ENABLED
		}
		else if (arg == "--editor-pseudolocalization") {
			editor_pseudolocalization = true;
			main_args.push_back(arg);
#endif // TOOLS_ENABLED
		}
		else if (arg == "--gpu-profile") {
			profile_gpu = true;
		}
		else if (arg == "--disable-crash-handler") {
			OS::disable_crash_handler();
		}
		else if (arg == "--skip-breakpoints") {
			skip_breakpoints = true;
		}
		else if (I->get() == "--ignore-error-breaks") {
			ignore_error_breaks = true;
#ifndef XR_DISABLED
		}
		else if (arg == "--xr-mode") {
			if (N) {
				String xr_mode = N->get().to_lower();
				N = N->next();
				if (xr_mode == "default") {
					XRServer::set_xr_mode(XRServer::XRMODE_DEFAULT);
				}
				else if (xr_mode == "off") {
					XRServer::set_xr_mode(XRServer::XRMODE_OFF);
				}
				else if (xr_mode == "on") {
					XRServer::set_xr_mode(XRServer::XRMODE_ON);
				}
				else {
					OS::print("Unknown --xr-mode argument \"%s\", aborting.\n",
						xr_mode.ascii().get_data());
					goto error;
				}
			}
			else {
				OS::print("Missing --xr-mode argument, aborting.\n");
				goto error;
			}
#endif // XR_DISABLED
		}
		else if (arg == "--benchmark") {
			OS::set_use_benchmark(true);
		}
		else if (arg == "--benchmark-file") {
			if (N) {
				OS::set_use_benchmark(true);
				String benchmark_file = N->get();
				OS::set_benchmark_file(benchmark_file);
				N = N->next();
			}
			else {
				OS::print("Missing <path> argument for --benchmark-file <path>.\n");
				goto error;
			}
#if defined(TOOLS_ENABLED) && defined(MODULE_GDSCRIPT_ENABLED) && !defined(GDSCRIPT_NO_LSP)
		}
		else if (arg == "--lsp-port") {
			if (N) {
				int port_override = N->get().to_int();
				if (port_override < 0 || port_override > 65535) {
					OS::print(
						"<port> argument for --lsp-port <port> must be between 0 and 65535.\n");
					goto error;
				}
				GDScriptLanguageServer::port_override = port_override;
				N = N->next();
			}
			else {
				OS::print("Missing <port> argument for --lsp-port <port>.\n");
				goto error;
			}
#endif // TOOLS_ENABLED && MODULE_GDSCRIPT_ENABLED && !GDSCRIPT_NO_LSP
#if defined(TOOLS_ENABLED)
		}
		else if (arg == "--dap-port") {
			if (N) {
				int port_override = N->get().to_int();
				if (port_override < 0 || port_override > 65535) {
					OS::print(
						"<port> argument for --dap-port <port> must be between 0 and 65535.\n");
					goto error;
				}
				(void)port_override;
				N = N->next();
			}
			else {
				OS::print("Missing <port> argument for --dap-port <port>.\n");
				goto error;
			}
#endif // TOOLS_ENABLED
		}
		else if (arg == "--wid") {
			if (N) {
				init_embed_parent_window_id = N->get().to_int();
				if (init_embed_parent_window_id == 0) {
					OS::print(
						"<window_id> argument for --wid <window_id> must be different then 0.\n");
					goto error;
				}

				OS::_embedded_in_editor = true;
				Engine::set_embedded_in_editor(true);

				N = N->next();
			}
			else {
				OS::print("Missing <window_id> argument for --wid <window_id>.\n");
				goto error;
			}

		}
		else if (arg == "--" || arg == "++") {
			adding_user_args = true;
		}
		else {
			main_args.push_back(arg);
		}

		I = N;
	}

#ifdef TOOLS_ENABLED
	if (editor && project_manager) {
		OS::print("Error: Command line arguments implied opening both editor and "
				  "project manager, which is not possible. Aborting.\n");
		goto error;
	}
#endif

#if defined(DEBUG_ENABLED) || defined(TOOLS_ENABLED)
	// Network file system needs to be configured before globals, since globals are based on the
	// 'project.vltr' file which will only be available through the network if this is enabled
	if (!remotefs.is_empty()) {
		int port;
		if (remotefs.contains_char(':')) {
			port = remotefs.get_slicec(':', 1).to_int();
			remotefs = remotefs.get_slicec(':', 0);
		}
		else {
			port = 6010;
		}
		Error err = OS::setup_remote_filesystem(remotefs, port, remotefs_pass, project_path);

		if (err) {
			OS::printerr(
				"Could not connect to remotefs: %s:%i.\n", remotefs.utf8().get_data(), port);
			goto error;
		}
	}
#endif // defined(DEBUG_ENABLED) || defined (TOOLS_ENABLED)

	OS::_in_editor = editor;
	if (ProjectSettings::setup(project_path, main_pack, false, editor) == OK) {
#ifdef TOOLS_ENABLED
		found_project = true;
#endif
		const VoltaireProjectFile& proj = ProjectSettings::get_project();

		if (!force_res && !project_manager && !editor &&
				proj.config.window_width > 0 && proj.config.window_height > 0) {
			window_size.width = (int)proj.config.window_width;
			window_size.height = (int)proj.config.window_height;
		}
		if (!disable_vsync) {
			window_vsync_mode = (proj.header.flags & PROJECT_FLAG_VSYNC)
										? DisplayServerEnums::VSYNC_ENABLED
										: DisplayServerEnums::VSYNC_DISABLED;
		}
		if (!editor && !project_manager) {
			if (proj.header.flags & PROJECT_FLAG_BORDERLESS) {
				window_flags |= DisplayServerEnums::WINDOW_FLAG_BORDERLESS_BIT;
			}
			if (!(proj.header.flags & PROJECT_FLAG_RESIZABLE)) {
				window_flags |= DisplayServerEnums::WINDOW_FLAG_RESIZE_DISABLED_BIT;
			}
		}
		if (proj.config.physics_ticks_per_second > 0) {
			Engine::set_physics_ticks_per_second((int)proj.config.physics_ticks_per_second);
		}
	}
	else {
#ifdef TOOLS_ENABLED
		editor = false;
#else
		String error_msg = "Error: Couldn't load project data at path \"" +
						   (project_path == "." ? OS::get_cwd() : project_path) +
						   "\". Is the .pck file missing?\n\n";
#if !defined(OVERRIDE_PATH_ENABLED) && !defined(TOOLS_ENABLED)
		String exec_path = OS::get_executable_path();
		String exec_basename = exec_path.get_file().get_basename();

		if (FileAccess::exists(old_cwd.path_join(exec_basename + ".pck"))) {
			error_msg += "\"" + exec_basename +
						 ".pck\" was found in the current working directory. To be able to load a "
						 "project from the CWD, use the `disable_path_overrides=no` SCons option "
						 "when compiling Godot.\n";
		}
		else if (FileAccess::exists(old_cwd.path_join("project.vltr"))) {
			error_msg += "\"project.vltr\" was found in the current working directory. To be able "
						 "to load a project from the CWD, use the `disable_path_overrides=no` "
						 "SCons option when compiling Godot.\n";
		}
		else {
			error_msg += "If you've renamed the executable, the associated .pck file should also "
						 "be renamed to match the executable's name (without the extension).\n";
		}
#else
		error_msg += "If you've renamed the executable, the associated .pck file should also be "
					 "renamed to match the executable's name (without the extension).\n";
#endif
		ERR_PRINT(error_msg);

		OS::alert(error_msg);

		goto error;
#endif
	}

	if (game_lib_path.is_empty() && !project_manager && !OS::_in_editor) {
		String res_dir = ProjectSettings::get_resource_path();
		if (res_dir.is_empty()) {
			res_dir = OS::get_cwd();
		}
		const char* candidates[] = {
#if defined(WINDOWS_ENABLED)
			"bin/game.dll", "game.dll", "bin/libgame.dll", "libgame.dll",
#elif defined(MACOS_ENABLED) || defined(APPLE_EMBEDDED_ENABLED)
			"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "game.dylib",
#elif defined(WEB_ENABLED)
			"bin/libgame.wasm", "libgame.wasm", "bin/game.wasm", "game.wasm",
#else
			"bin/libgame.so", "libgame.so",
#endif
		};
		for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
			String cand = res_dir.path_join(candidates[i]);
			if (FileAccess::exists(cand)) {
				game_lib_path = cand;
				break;
			}
		}
	}

#ifdef TOOLS_ENABLED
	if (!project_manager && !editor) {
		// If we didn't find a project, we fall back to the project manager.
		project_manager = !found_project && !cmdline_tool && game_lib_path.is_empty();
	}

	{
		// Synced with
		// https://github.com/baldurk/renderdoc/blob/2b01465c7/renderdoc/driver/vulkan/vk_layer.cpp#L118-L165
		LocalVector<String> layers_to_disable = {
			"DISABLE_RTSS_LAYER",							   // GH-57937.
			"DISABLE_VULKAN_OBS_CAPTURE",					   // GH-103800.
			"DISABLE_VULKAN_OW_OBS_CAPTURE",				   // GH-104154.
			"DISABLE_SAMPLE_LAYER",							   // GH-104154.
			"DISABLE_GAMEPP_LAYER",							   // GH-104154.
			"DISABLE_VK_LAYER_TENCENT_wegame_cross_overlay_1", // GH-104154.
			// "NODEVICE_SELECT", // Kept as it's useful - GH-104592.
			"VK_LAYER_bandicam_helper_DEBUG_1",	  // GH-101480.
			"DISABLE_VK_LAYER_bandicam_helper_1", // GH-101480.
			"DISABLE_VK_LAYER_reshade_1",		  // GH-70849.
			"DISABLE_VK_LAYER_GPUOpen_GRS",		  // GH-104154.
			"DISABLE_LAYER",					  // GH-104154 (fpsmon).
			"DISABLE_MANGOHUD",					  // GH-57403.
			"DISABLE_VKBASALT",
			"DISABLE_FOSSILIZE", // GH-115139.
		};

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED)
		if (editor || project_manager || test_rd_support || test_rd_creation) {
#else
		if (editor || project_manager) {
#endif
			// Disable Vulkan overlays in editor, they cause various issues.
			for (const String& layer_disable : layers_to_disable) {
				OS::set_environment(layer_disable, "1");
			}
		}
		else {
			// Re-allow using Vulkan overlays, disabled while using the editor.
			for (const String& layer_disable : layers_to_disable) {
				OS::unset_environment(layer_disable);
			}
		}
	}
#endif

#if defined(TOOLS_ENABLED) && (defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED))
	if (test_rd_support) {
		// Test Rendering Device creation and exit.

		OS::set_crash_handler_silent();
		if (OS::_test_create_rendering_device(display_driver)) {
			exit_err = ERR_HELP;
		}
		else {
			exit_err = ERR_UNAVAILABLE;
		}
		goto error;
	}
	else if (test_rd_creation) {
		// Test OpenGL context and Rendering Device simultaneous creation and exit.

		OS::set_crash_handler_silent();
		if (OS::_test_create_rendering_device_and_gl(display_driver)) {
			exit_err = ERR_HELP;
		}
		else {
			exit_err = ERR_UNAVAILABLE;
		}
		goto error;
	}
#endif

#ifdef TOOLS_ENABLED
	if (editor) {
		Engine::set_editor_hint(true);
		Engine::set_extension_reloading_enabled(true);

		// Create initialization lock file to detect crashes during startup.
		OS::create_lock_file();

		main_args.push_back("--editor");
		if (!init_windowed && !init_fullscreen) {
			init_maximized = true;
			window_mode = DisplayServerEnums::WINDOW_MODE_MAXIMIZED;
		}
	}

	if (project_manager) {
		Engine::set_project_manager_hint(true);
	}

	if (recovery_mode) {
		if (project_manager || !editor) {
			OS::print("Error: Recovery mode can only be used in the editor. Aborting.\n");
			goto error;
		}

		Engine::set_recovery_mode_hint(true);
	}
#endif

	OS::set_cmdline(execpath, main_args, user_args);

	if (max_fps >= 0) {
		Engine::set_max_fps(max_fps);
	}

	// Initialize user data dir.
	OS::ensure_user_data_dir();

	register_early_core_singletons();
	register_core_extensions(); // core extensions must be registered after globals setup and before
								// display

	if (!editor) {
		ResourceUID::enable_reverse_cache();
	}
	ResourceUID::load_from_cache(true);	   // Load UUIDs from cache.
	ProjectSettings::fix_autoload_paths(); // Handles autoloads saved as UID.

	if (ProjectSettings::has_custom_feature("dedicated_server")) {
		audio_driver = NULL_AUDIO_DRIVER;
		display_driver = NULL_DISPLAY_DRIVER;
	}

#ifdef TOOLS_ENABLED
	if (editor) {
		PackedData::set_disabled(true);
	}
#endif

	// If `--log-file` is used to override the log path, allow creating logs for the project manager
	// or editor and even if file logging is disabled in the Project Settings.
	// `--log-file` can be used with any path (including absolute paths outside the project folder),
	// so check for filesystem access if it's used.
	if (FileAccess::get_create_func(
			!log_file.is_empty() ? FileAccess::ACCESS_FILESYSTEM : FileAccess::ACCESS_USERDATA) &&
		(!log_file.is_empty())) {
		// Don't create logs for the project manager as they would be written to
		// the current working directory, which is inconvenient.
		String base_path;
		int max_files;
		if (!log_file.is_empty()) {
			base_path = log_file;
			// Ensure log file name respects the specified override by disabling log rotation.
			max_files = 1;
		}
		OS::add_logger(memnew(RotatedFileLogger(base_path, max_files)));
	}

	if (main_args.is_empty() && game_lib_path.is_empty()) {
#ifdef TOOLS_ENABLED
		if (!editor && !project_manager && !found_project) {
#endif
			const String error_msg =
				"Error: Can't run project: no main scene defined in the project.\n";
			OS::print("%s", error_msg.utf8().get_data());
			OS::alert(error_msg);
			goto error;
#ifdef TOOLS_ENABLED
		}
#endif
	}

	if (editor || project_manager) {
		Engine::set_editor_hint(true);
		use_custom_res = false;
		InputMap::load_default(); // keys for editor
	}
	else {
		InputMap::load_from_project_settings(); // keys for game
	}

	if (quiet_stdout) {
		CoreGlobals::print_line_enabled = false;
	}

	// Start with RenderingDevice-based backends.
#ifdef RD_ENABLED
	renderer_hints = "forward_plus,mobile";
	default_renderer_mobile = "mobile";
#endif

	// And Compatibility next, or first if Vulkan is disabled.
#ifdef GLES3_ENABLED
	if (!renderer_hints.is_empty()) {
		renderer_hints += ",";
	}
	renderer_hints += "gl_compatibility";
	if (default_renderer_mobile.is_empty()) {
		default_renderer_mobile = "gl_compatibility";
	}
#endif

	// Probe hardware capabilities directly if no rendering driver was explicitly set on CLI.
	if (rendering_driver.is_empty()) {
		String probe_display =
			display_driver.is_empty() ? DisplayServer::get_create_function_name(0) : display_driver;

#if defined(RD_ENABLED) && defined(VULKAN_ENABLED)
		if (OS::_test_create_rendering_device(probe_display)) {
			rendering_driver = "vulkan";
			if (rendering_method.is_empty()) {
				rendering_method = "forward_plus";
			}
		}
#endif

#if defined(GLES3_ENABLED)
		if (rendering_driver.is_empty()) {
			rendering_driver = "opengl3";
			if (rendering_method.is_empty()) {
				rendering_method = "gl_compatibility";
			}
		}
#endif

		if (rendering_driver.is_empty()) {
			OS::print("FATAL: No supported rendering backend detected on this system.\n");
			exit_err = ERR_UNAVAILABLE;
			goto error;
		}
	}

	if (!rendering_method.is_empty()) {
		if (rendering_method != "forward_plus" && rendering_method != "mobile" &&
			rendering_method != "gl_compatibility" && rendering_method != "dummy") {
			OS::print("Unknown rendering method '%s', aborting.\nValid options are ",
				rendering_method.utf8().get_data());

			Vector<String> rendering_method_hints = renderer_hints.split(",");
			rendering_method_hints.push_back("dummy");
			for (int i = 0; i < rendering_method_hints.size(); i++) {
				if (i == rendering_method_hints.size() - 1) {
					OS::print(" and ");
				}
				else if (i != 0) {
					OS::print(", ");
				}
				OS::print("'%s'", rendering_method_hints[i].utf8().get_data());
			}

			OS::print(".\n");
			goto error;
		}
	}
	if (renderer_hints.is_empty()) {
		renderer_hints = "dummy";
	}

	if (!rendering_driver.is_empty()) {
		// As the rendering drivers available may depend on the display driver and renderer
		// selected, we can't do an exhaustive check here, but we can look through all
		// the options in all the display drivers for a match.

		bool found = false;
		for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
			Vector<String> r_drivers = DisplayServer::get_create_function_rendering_drivers(i);

			for (int d = 0; d < r_drivers.size(); d++) {
				if (rendering_driver == r_drivers[d]) {
					found = true;
					break;
				}
			}
		}

		if (!found) {
			OS::print("Unknown rendering driver '%s', aborting.\nValid options are ",
				rendering_driver.utf8().get_data());

			// Deduplicate driver entries, as a rendering driver may be supported by several display
			// servers.
			Vector<String> unique_rendering_drivers;
			for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
				Vector<String> r_drivers = DisplayServer::get_create_function_rendering_drivers(i);

				for (int d = 0; d < r_drivers.size(); d++) {
					if (!unique_rendering_drivers.has(r_drivers[d])) {
						unique_rendering_drivers.append(r_drivers[d]);
					}
				}
			}

			for (int i = 0; i < unique_rendering_drivers.size(); i++) {
				if (i == unique_rendering_drivers.size() - 1) {
					OS::print(" and ");
				}
				else if (i != 0) {
					OS::print(", ");
				}
				OS::print("'%s'", unique_rendering_drivers[i].utf8().get_data());
			}

			OS::print(".\n");

			goto error;
		}

		// Set a default renderer if none selected. Try to choose one that matches the driver.
		if (rendering_method.is_empty()) {
			if (rendering_driver == "dummy") {
				rendering_method = "dummy";
			}
			else if (rendering_driver == "opengl3" || rendering_driver == "opengl3_angle" ||
					   rendering_driver == "opengl3_es") {
				rendering_method = "gl_compatibility";
			}
			else {
				rendering_method = "forward_plus";
			}
		}

		// Now validate whether the selected driver matches with the renderer.
		bool valid_combination = false;
		Vector<String> available_drivers;
		if (rendering_method == "forward_plus" || rendering_method == "mobile") {
#ifdef VULKAN_ENABLED
			available_drivers.push_back("vulkan");
#endif
#ifdef D3D12_ENABLED
			available_drivers.push_back("d3d12");
#endif
#ifdef METAL_ENABLED
			available_drivers.push_back("metal");
#endif
		}
#ifdef GLES3_ENABLED
		if (rendering_method == "gl_compatibility") {
			available_drivers.push_back("opengl3");
			available_drivers.push_back("opengl3_angle");
			available_drivers.push_back("opengl3_es");
		}
#endif
		if (rendering_method == "dummy") {
			available_drivers.push_back("dummy");
		}
		if (available_drivers.is_empty()) {
			OS::print(
				"Unknown renderer name '%s', aborting.\n", rendering_method.utf8().get_data());
			goto error;
		}

		for (int i = 0; i < available_drivers.size(); i++) {
			if (rendering_driver == available_drivers[i]) {
				valid_combination = true;
				break;
			}
		}

		if (!valid_combination) {
			OS::print("Invalid renderer/driver combination '%s' and '%s', "
					  "aborting. %s only supports the following drivers ",
				rendering_method.utf8().get_data(), rendering_driver.utf8().get_data(),
				rendering_method.utf8().get_data());

			for (int d = 0; d < available_drivers.size(); d++) {
				OS::print("'%s', ", available_drivers[d].utf8().get_data());
			}

			OS::print(".\n");

			goto error;
		}
	}

	default_renderer = renderer_hints.get_slicec(',', 0);

	if (rendering_driver.is_empty()) {
		if (rendering_method == "dummy") {
			rendering_driver = "dummy";
		}
	}

	// always convert to lower case for consistency in the code
	rendering_driver = rendering_driver.to_lower();

	OS::set_current_rendering_driver_name(rendering_driver, rendering_driver_source);
	OS::set_current_rendering_method(rendering_method, rendering_method_source);

#ifdef TOOLS_ENABLED
	if (!force_res && project_manager) {
		// Ensure splash screen size matches the project manager window size
		// (see `editor/project_manager.cpp` for defaults).
		window_size.width = ProjectManager::DEFAULT_WINDOW_WIDTH;
		window_size.height = ProjectManager::DEFAULT_WINDOW_HEIGHT;
	}
#endif

#ifdef TOOLS_ENABLED
	if (editor || project_manager) {
		// The editor and project manager always detect and use hiDPI if needed.
		OS::_allow_hidpi = true;
		load_shell_env = true;
	}
#endif
	if (load_shell_env) {
		OS::load_shell_environment();
	}

	if (editor || project_manager) {
		// Editor and project manager cannot run with rendering in a separate thread (they will
		// crash on startup).
		separate_thread_render = 0;
	}
#if !defined(THREADS_ENABLED)
	separate_thread_render = 0;
#endif
	if (separate_thread_render < 0) {
		separate_thread_render = 0;
	}
	OS::_separate_thread_render = (separate_thread_render != 0);

	/* Determine audio and video drivers */

	// Display driver, e.g. X11, Wayland.
	// Make sure that headless is the last one, which it is assumed to be by design.
	DEV_ASSERT(NULL_DISPLAY_DRIVER == DisplayServer::get_create_function_name(
										  DisplayServer::get_create_function_count() - 1));
	if (audio_driver.is_empty()) { // Specified in project.vltr.
		if (project_manager) {
			// The project manager doesn't need to play sound (TTS audio output is not emitted by
			// Godot, but by the system itself). Disable audio output so it doesn't appear in the
			// list of applications outputting sound in the OS. On macOS, this also prevents the
			// project manager from inhibiting suspend.
			audio_driver = "Dummy";
		}
	}

	// Make sure that dummy is the last one, which it is assumed to be by design.
	DEV_ASSERT(
		NULL_AUDIO_DRIVER ==
		AudioDriverManager::get_driver(AudioDriverManager::get_driver_count() - 1)->get_name());
	for (int i = 0; i < AudioDriverManager::get_driver_count(); i++) {
		if (audio_driver == AudioDriverManager::get_driver(i)->get_name()) {
			audio_driver_idx = i;
			break;
		}
	}

	if (audio_driver_idx < 0) {
		// If the requested driver wasn't found, pick the first entry.
		// If all else failed it would be the dummy driver (no sound).
		audio_driver_idx = 0;
	}

	if (Engine::get_write_movie_path() != String()) {
		// Always use dummy driver for audio driver (which is last), also in no threaded mode.
		audio_driver_idx = AudioDriverManager::get_driver_count() - 1;
		AudioDriverManager::get_dummy_driver()->set_use_threads(false);
	}

#if defined(MACOS_ENABLED) || defined(IOS_ENABLED)
	OS::set_environment("MVK_CONFIG_LOG_LEVEL",
		OS::_verbose_stdout ? "3" : "1"); // 1 = Errors only, 3 = Info
#endif

	if (audio_output_latency >= 1) {
		Engine::set_audio_output_latency(audio_output_latency);
	}
	Engine::set_frame_delay(frame_delay);

#if defined(STEAMAPI_ENABLED)
	if (editor || project_manager) {
		SteamTracker::init();
	}
#endif

	OS::benchmark_end_measure("Startup", "Main::Setup");
	if (p_second_phase) {
		exit_err = setup2();
		if (exit_err != OK) {
			goto error;
		}
	}
	return OK;

error:
	text_driver = "";
	display_driver = "";
	audio_driver = "";
	tablet_driver = "";
	Engine::set_write_movie_path(String());
	project_path = "";
	args.clear();
	main_args.clear();

	if (show_help) {
		print_help(execpath);
	}

	if (editor) {
		OS::remove_lock_file();
	}

	Performance::finalize();
	InputMap::finalize();
	TranslationServer::finalize();
#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();

	unregister_core_driver_types();
	unregister_core_extensions();

	unregister_core_types();

	ProjectSettings::finalize();

	OS::_cmdline.clear();
	OS::_user_args.clear();

	OS::benchmark_end_measure("Startup", "Main::Setup");

#if defined(STEAMAPI_ENABLED)
	SteamTracker::shutdown();
#endif

	OS::finalize_core();
	locale = String();

	Thread::release_main_thread();

	return exit_err;
}

Error Main::setup2(bool p_show_boot_logo)
{
	OS::benchmark_begin_measure("Startup", "Main::Setup2");

	Thread::make_main_thread(); // Make whatever thread call this the main thread.
	set_current_thread_safe_for_nodes(true);

	// Don't use rich formatting to prevent ANSI escape codes from being written to log files.
	print_header(false);

#ifdef TOOLS_ENABLED
	int accessibility_mode_editor = 0;
	int tablet_driver_editor = -1;
	if (editor || project_manager || cmdline_tool) {
		OS::benchmark_begin_measure("Startup", "Initialize Early Settings");

		EditorPaths::initialize();
		if (editor || project_manager) {
			EditorSettings::initialize();
		}

		// Editor setting class is not available, load config directly.
		if (!init_use_custom_screen && (editor || project_manager) &&
			EditorPaths::are_paths_valid()) {
			ERR_FAIL_COND_V(!DirAccess::dir_exists_absolute(EditorPaths::get_config_dir()), FAILED);

			String config_file_path = EditorSettings::get_existing_settings_path();
			if (FileAccess::exists(config_file_path)) {
				Error err;
				Ref<FileAccess> f = FileAccess::open(config_file_path, FileAccess::READ, &err);
			}
		}

		if (found_project && EditorPaths::is_self_contained()) {
			if (ProjectSettings::get_resource_path() == OS::get_executable_path().get_base_dir()) {
				ERR_PRINT("You are trying to run a self-contained editor at the same location as a "
						  "project. This is not allowed, since editor files will mix with project "
						  "files.");
				OS::set_exit_code(EXIT_FAILURE);
				return FAILED;
			}
		}

		bool has_command_line_window_override =
			init_use_custom_pos || init_use_custom_screen || init_windowed;
		if (editor && !has_command_line_window_override && restore_editor_window_layout) {
			Ref<ConfigFile> config;
			config.instantiate();
			// Load and amend existing config if it exists.
			Error err = config->load(
				EditorPaths::get_project_settings_dir().path_join("editor_layout.cfg"));
		}

		if (init_screen == EditorSettings::InitialScreen::INITIAL_SCREEN_AUTO) {
			init_screen = DisplayServerEnums::SCREEN_PRIMARY;
		}

		OS::benchmark_end_measure("Startup", "Initialize Early Settings");
	}
#endif

	OS::benchmark_begin_measure("Startup", "Servers");

	TextServerManager::initialize();
	if (TextServerManager::is_initialized()) {
		Ref<TextServer> ts;
		ts.instantiate();
		TextServerManager::add_interface(ts);
	}

	register_server_types();
	{
		OS::benchmark_begin_measure("Servers", "Modules and Extensions");
#ifdef MODULE_TEXT_SERVER_ADV_ENABLED
		initialize_text_server_adv_module(MODULE_INITIALIZATION_LEVEL_SERVERS);
#endif
		OS::benchmark_end_measure("Servers", "Modules and Extensions");
	}

	/* Initialize Input */

	{
		OS::benchmark_begin_measure("Servers", "Input");

		Input::initialize();
		OS::initialize_joypads();

		OS::benchmark_end_measure("Servers", "Input");
	}

	/* Initialize Display Server */

	{
		OS::benchmark_begin_measure("Servers", "Display");

		int display_driver_idx = -1;

		if (display_driver.is_empty() || display_driver == "default") {
			display_driver_idx = 0;
		}
		else {
			for (int i = 0; i < DisplayServer::get_create_function_count(); i++) {
				String name = DisplayServer::get_create_function_name(i);
				if (display_driver == name) {
					display_driver_idx = i;
					break;
				}
			}

			if (display_driver_idx < 0) {
				// If the requested driver wasn't found, pick the first entry.
				// If all else failed it would be the headless server.
				display_driver_idx = 0;
			}
		}

		Vector2i* window_position = nullptr;
		Vector2i position = init_custom_pos;
		if (init_use_custom_pos) {
			window_position = &position;
		}

		DisplayServerEnums::Context context;
		if (editor) {
			context = DisplayServerEnums::CONTEXT_EDITOR;
		}
		else if (project_manager) {
			context = DisplayServerEnums::CONTEXT_PROJECTMAN;
		}
		else {
			context = DisplayServerEnums::CONTEXT_ENGINE;
		}

		if (init_embed_parent_window_id) {
			// Reset flags and other settings to be sure it's borderless and windowed. The position
			// and size should have been initialized correctly from --position and --resolution
			// parameters.
			window_mode = DisplayServerEnums::WINDOW_MODE_WINDOWED;
			window_flags = DisplayServerEnums::WINDOW_FLAG_BORDERLESS_BIT;
		}

#ifdef TOOLS_ENABLED
		if ((project_manager || editor) && init_expand_to_title) {
			window_flags |= DisplayServerEnums::WINDOW_FLAG_EXTEND_TO_TITLE_BIT;
		}
#endif

		if (accessibility_driver_name.is_empty()) {
			accessibility_driver_name = "accesskit";
		}
		if (display_driver == NULL_DISPLAY_DRIVER || display_driver == EMBEDDED_DISPLAY_DRIVER ||
			accessibility_mode ==
				AccessibilityServerEnums::AccessibilityMode::ACCESSIBILITY_DISABLED) {
			accessibility_driver_name = "dummy";
		}
		int accessibility_driver_idx = -1;

		if (accessibility_driver_name.is_empty() || accessibility_driver_name == "default") {
			accessibility_driver_idx = 0;
		}
		else {
			for (int i = 0; i < AccessibilityServer::get_create_function_count(); i++) {
				String name = AccessibilityServer::get_create_function_name(i);
				if (accessibility_driver_name == name) {
					accessibility_driver_idx = i;
					break;
				}
			}

			if (accessibility_driver_idx < 0) {
				// If the requested driver wasn't found, pick the first entry.
				// If all else failed it would be the headless server.
				accessibility_driver_idx = 0;
			}
		}

		Error err;
		AccessibilityServer::create(accessibility_driver_idx, err);
		if (err != OK || !AccessibilityServer::is_initialized()) {
			String last_name =
				AccessibilityServer::get_create_function_name(accessibility_driver_idx);

			for (int i = 0; i < AccessibilityServer::get_create_function_count(); i++) {
				if (i == accessibility_driver_idx) {
					continue; // Don't try the same twice.
				}
				String name = AccessibilityServer::get_create_function_name(i);
				WARN_VERBOSE(vformat(
					"Accessibility driver %s failed, falling back to %s.", last_name, name));

				AccessibilityServer::create(i, err);
				if (err == OK && AccessibilityServer::is_initialized()) {
					break;
				}
			}
		}
		AccessibilityServer::set_mode(accessibility_mode);

		String rendering_driver = OS::get_current_rendering_driver_name();
		DisplayServer::create(display_driver_idx, rendering_driver, window_mode, window_vsync_mode,
			window_flags, window_position, window_size, init_screen, context,
			init_embed_parent_window_id, err);
		if (err != OK || !DisplayServer::is_initialized()) {
			String last_name = DisplayServer::get_create_function_name(display_driver_idx);

			// We can't use this display server, try other ones as fallback.
			// Skip headless (always last registered) because that's not what users
			// would expect if they didn't request it explicitly.
			for (int i = 0; i < DisplayServer::get_create_function_count() - 1; i++) {
				if (i == display_driver_idx) {
					continue; // Don't try the same twice.
				}
				String name = DisplayServer::get_create_function_name(i);
				WARN_PRINT(
					vformat("Display driver %s failed, falling back to %s.", last_name, name));

				DisplayServer::create(i, rendering_driver, window_mode, window_vsync_mode,
					window_flags, window_position, window_size, init_screen, context,
					init_embed_parent_window_id, err);
				if (err == OK && DisplayServer::is_initialized()) {
					break;
				}
			}
		}

		if (err != OK || !DisplayServer::is_initialized()) {
			ERR_PRINT("Unable to create DisplayServer, all display drivers failed.\nUse "
					  "\"--headless\" command line argument to run the engine in headless mode if "
					  "this is desired (e.g. for continuous integration).");

			DisplayServer::finalize();
			AccessibilityServer::finalize();
			unregister_server_types();

			Input::finalize();
			TextServerManager::finalize();

			return err;
		}

#ifdef TOOLS_ENABLED
		if (project_manager) {
			float ui_scale = init_custom_scale;
			switch (init_display_scale) {
			case 0:
				ui_scale = EditorSettings::get_auto_display_scale();
				break;
			case 1:
				ui_scale = 0.75;
				break;
			case 2:
				ui_scale = 1.0;
				break;
			case 3:
				ui_scale = 1.25;
				break;
			case 4:
				ui_scale = 1.5;
				break;
			case 5:
				ui_scale = 1.75;
				break;
			case 6:
				ui_scale = 2.0;
				break;
			default:
				break;
			}
			if (!(force_res || use_custom_res)) {
				DisplayServer::window_set_size(
					Size2(window_size) * ui_scale, DisplayServerEnums::MAIN_WINDOW_ID);
			}
			if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS) &&
				!DisplayServer::has_feature(DisplayServerEnums::FEATURE_SELF_FITTING_WINDOWS)) {
				Size2 real_size = DisplayServer::window_get_size();
				Rect2i scr_rect = DisplayServer::screen_get_usable_rect(init_screen);
				DisplayServer::window_set_position(
					scr_rect.position + (scr_rect.size - real_size) / 2,
					DisplayServerEnums::MAIN_WINDOW_ID);
			}
		}
#endif
		if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_SUBWINDOWS)) {
			DisplayServer::show_window(DisplayServerEnums::MAIN_WINDOW_ID);
		}

		if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_ORIENTATION)) {
			DisplayServer::screen_set_orientation(window_orientation);
		}

		OS::benchmark_end_measure("Servers", "Display");
	}

	// Max FPS needs to be set after the DisplayServer is created.
	if (RD::data) {
		RD::_set_max_fps(Engine::get_max_fps());
	}

#ifdef TOOLS_ENABLED
	// If the editor is running in windowed mode, ensure the window rect fits
	// the screen in case screen count or position has changed.
	if (editor && init_windowed) {
		// We still need to check we are actually in windowed mode, because
		// certain platform might only support one fullscreen window.
		if (DisplayServer::window_get_mode() == DisplayServerEnums::WINDOW_MODE_WINDOWED) {
			Vector2i current_size = DisplayServer::window_get_size();
			Vector2i current_pos = DisplayServer::window_get_position();
			int screen = DisplayServer::window_get_current_screen();
			Rect2i screen_rect = DisplayServer::screen_get_usable_rect(screen);

			Vector2i adjusted_end = screen_rect.get_end().min(current_pos + current_size);
			Vector2i adjusted_pos = screen_rect.get_position().max(adjusted_end - current_size);
			Vector2i adjusted_size =
				DisplayServer::window_get_min_size().max(adjusted_end - adjusted_pos);

			if (current_pos != adjusted_end || current_size != adjusted_size) {
				DisplayServer::window_set_position(adjusted_pos);
				DisplayServer::window_set_size(adjusted_size);
			}
		}
	}
#endif

	if (print_fps) {
		// Print requested V-Sync mode at startup to diagnose the printed FPS not going above the
		// monitor refresh rate.
		switch (window_vsync_mode) {
		case DisplayServerEnums::VSyncMode::VSYNC_DISABLED:
			__print_line("Requested V-Sync mode: Disabled");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_ENABLED:
			__print_line(
				"Requested V-Sync mode: Enabled - FPS will likely be capped to the monitor "
				"refresh rate.");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_ADAPTIVE:
			__print_line("Requested V-Sync mode: Adaptive");
			break;
		case DisplayServerEnums::VSyncMode::VSYNC_MAILBOX:
			__print_line("Requested V-Sync mode: Mailbox");
			break;
		}
	}

	if (OS::_separate_thread_render) {
		WARN_PRINT("The separate rendering thread feature is experimental. Feel free to try it "
				   "since it will eventually become a stable feature.\n"
				   "However, bear in mind that at the moment it can lead to project crashes or "
				   "instability.\n"
				   "So, unless you want to test the engine, set the "
				   "\"rendering/driver/threads/thread_model\" project setting to 'Safe'.");
	}

	/* Initialize Rendering Server */
	{
		OS::benchmark_begin_measure("Servers", "Rendering");

		Renderer::initialize();
		// rendering_server->call_set_use_vsync(OS::_use_vsync);
		Renderer::set_render_loop_enabled(!disable_render_loop);

		OS::benchmark_end_measure("Servers", "Rendering");
	}

#ifdef UNIX_ENABLED
	// Print warning after initializing the renderer but before initializing audio.
	if (OS::get_environment("USER") == "root" &&
		!OS::has_environment("GODOT_SILENCE_ROOT_WARNING")) {
		WARN_PRINT("Started the engine as `root`/superuser. This is a security risk, and "
				   "subsystems like audio may not work correctly.\nSet the environment variable "
				   "`GODOT_SILENCE_ROOT_WARNING` to 1 to silence this warning.");
	}
#endif

	/* Initialize Audio Driver */

	{
		OS::benchmark_begin_measure("Servers", "Audio");

		AudioDriverManager::initialize(audio_driver_idx);

		// Right moment to create and initialize the audio server.
		AudioServer::initialize();
		AudioServer::init();

		OS::benchmark_end_measure("Servers", "Audio");
	}

#ifndef XR_DISABLED
	/* Initialize XR Server */

	{
		OS::benchmark_begin_measure("Servers", "XR");

		XRServer::initialize();

		OS::benchmark_end_measure("Servers", "XR");
	}
#endif // XR_DISABLED

	OS::benchmark_end_measure("Startup", "Servers");

#ifndef WEB_ENABLED
	// Add a blank line for readability.
	Engine::print_header("");
#endif // WEB_ENABLED

	register_core_singletons();

	/* Initialize the main window and boot screen */

	{
		OS::benchmark_begin_measure("Startup", "Setup Window and Boot");

		MAIN_PRINT("Main: Setup Logo");

		if (!init_embed_parent_window_id) {
			if (init_windowed) {
				// do none..
			}
			else if (init_maximized) {
				DisplayServer::window_set_mode(DisplayServerEnums::WINDOW_MODE_MAXIMIZED);
			}
			else if (init_fullscreen) {
				DisplayServer::window_set_mode(DisplayServerEnums::WINDOW_MODE_FULLSCREEN);
			}
			if (init_always_on_top) {
				DisplayServer::window_set_flag(DisplayServerEnums::WINDOW_FLAG_ALWAYS_ON_TOP, true);
			}
		}

		if (p_show_boot_logo) {
			setup_boot_logo();
		}

		MAIN_PRINT("Main: Clear Color");

		DisplayServer::set_early_window_clear_color_override(false);

		MAIN_PRINT("Main: Touch Input");

		OS::benchmark_end_measure("Startup", "Setup Window and Boot");
	}

	MAIN_PRINT("Main: Load Translations and Remaps");

	/* Setup translations and remaps */

	{
		OS::benchmark_begin_measure("Startup", "Translations and Remaps");

		TranslationServer::setup(); // register translations, load them, etc.
		if (!locale.is_empty()) {
			TranslationServer::set_locale(locale);
		}
		TranslationServer::load_project_translations(TranslationServer::get_main_domain());
		ResourceLoader::load_translation_remaps(); // load remaps for resources

		OS::benchmark_end_measure("Startup", "Translations and Remaps");
	}

	MAIN_PRINT("Main: Load TextServer");

	/* Setup Text Server */

	{
		OS::benchmark_begin_measure("Startup", "Text Server");

		/* Enum text drivers */
		String text_driver_options;
		for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
			const String driver_name = TextServerManager::get_interface(i)->get_name();
			if (driver_name == "Dummy") {
				// Dummy text driver cannot draw any text, making the editor unusable if selected.
				continue;
			}
			if (!text_driver_options.is_empty() && !text_driver_options.contains_char(',')) {
				// Not the first option; add a comma before it as a separator for the property hint.
				text_driver_options += ",";
			}
			text_driver_options += driver_name;
		}

		if (!text_driver.is_empty()) {
			/* Load user selected text server. */
			for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
				if (TextServerManager::get_interface(i)->get_short_name() == text_driver ||
					TextServerManager::get_interface(i)->get_name() == text_driver) {
					text_driver_idx = i;
					break;
				}
			}
		}

		if (text_driver_idx < 0) {
			/* If not selected, use one with the most features available. */
			int max_features = 0;
			for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
				uint32_t features = TextServerManager::get_interface(i)->get_features();
				int feature_number = 0;
				while (features) {
					feature_number += features & 1;
					features >>= 1;
				}
				if (feature_number >= max_features) {
					max_features = feature_number;
					text_driver_idx = i;
				}
			}
		}
		if (text_driver_idx >= 0) {
			Ref<TextServer> ts = TextServerManager::get_interface(text_driver_idx);
			TextServerManager::set_primary_interface(ts);
			if (ts->has_feature(TextServer::FEATURE_USE_SUPPORT_DATA)) {
				ts->load_support_data("res://" + ts->get_support_data_filename());
			}
		}
		else {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "TextServer: Unable to create TextServer interface.");
		}

		OS::benchmark_end_measure("Startup", "Text Server");
	}

	MAIN_PRINT("Main: Load Scene Types");

	OS::benchmark_begin_measure("Startup", "Scene");

	// Initialize ThemeDB early so that scene types can register their theme items.
	// Default theme will be initialized later, after modules and ScriptServer are ready.
	initialize_theme_db();

#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	MAIN_PRINT("Main: Load Navigation");
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::initialize();
#endif // NAVIGATION_3D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::initialize();
#endif // NAVIGATION_2D_DISABLED

	register_scene_types();
	register_driver_types();

	register_scene_singletons();

	{
		OS::benchmark_begin_measure("Scene", "Modules and Extensions");
		OS::benchmark_end_measure("Scene", "Modules and Extensions");

		// We need to initialize the movie writer here in case
		// one of the user-provided GDExtensions subclasses MovieWriter.
		if (Engine::get_write_movie_path() != String()) {
			movie_writer = MovieWriter::find_writer_for_file(Engine::get_write_movie_path());
			if (movie_writer == nullptr) {
				ERR_PRINT("Can't find movie writer for file type, aborting: " +
						  Engine::get_write_movie_path());
				Engine::set_write_movie_path(String());
			}
		}
	}

	PackedStringArray extensions;
	extensions.push_back("gd");
	extensions.push_back("gdshader");

	OS::benchmark_end_measure("Startup", "Scene");

#ifdef TOOLS_ENABLED
	{
		OS::benchmark_begin_measure("Editor", "Modules and Extensions");
		OS::benchmark_end_measure("Editor", "Modules and Extensions");
	}
#endif

	MAIN_PRINT("Main: Load Platforms");

	OS::benchmark_begin_measure("Startup", "Platforms");

	register_platform_apis();

	OS::benchmark_end_measure("Startup", "Platforms");

	OS::benchmark_begin_measure("Startup", "Finalize Setup");

	CameraServer::initialize();

	MAIN_PRINT("Main: Load Physics");

#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::initialize();
#endif // PHYSICS_3D_DISABLED
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::initialize();
#endif // PHYSICS_2D_DISABLED

#if TOOLS_ENABLED

	// Setting up the callback to execute a scan for UIDs on disk when a UID
	// does not exist in the UID cache on startup. This prevents invalid UID errors
	// when opening a project without a UID cache file or with an invalid cache.
	if (editor) {
		ResourceUID::scan_for_uid_on_startup = EditorFileSystem::scan_for_uid;
	}

#endif
	ThemeDB::initialize_theme();
	AudioServer::load_default_bus_layout();
#if defined(MODULE_MONO_ENABLED) && defined(TOOLS_ENABLED)
	// Hacky to have it here, but we don't have good facility yet to let modules
	// register command line options to call at the right time. This needs to happen
	// after init'ing the ScriptServer, but also after init'ing the ThemeDB,
	// for the C# docs generation in the bindings.
	List<String> cmdline_args = OS::get_cmdline_args();
	BindingsGenerator::handle_cmdline_args(cmdline_args);
#endif

	if (!project_manager) {
		// If not running the project manager, and now that the engine is
		// able to load resources, load the global shader variables.
		// If running on editor, don't load the textures because the editor
		// may want to import them first. Editor will reload those later.
		Renderer::global_shader_parameters_load_settings(!editor);
	}

	OS::benchmark_end_measure("Startup", "Finalize Setup");

	_start_success = true;

	MAIN_PRINT("Main: Done");

	OS::benchmark_end_measure("Startup", "Main::Setup2");

	return OK;
}

String Main::get_locale_override() { return locale; }

// everything the main loop needs to know about frame timings

// Return value should be EXIT_SUCCESS if we start successfully
// and should move on to `OS::run`, and EXIT_FAILURE otherwise for
// an early exit with that error code.
int Main::start()
{
	OS::benchmark_begin_measure("Startup", "Main::Start");

	ERR_FAIL_COND_V(!_start_success, EXIT_FAILURE);

	bool has_icon = false;
	String positional_arg;
	String game_path;
	String script;
	String main_loop_type;
	bool check_only = false;

#ifdef TOOLS_ENABLED
	String doc_tool_path;
	bool doc_tool_implicit_cwd = false;
	uint32_t gen_flags = {};
	String _export_preset;
	Vector<String> patches;
	bool export_debug = false;
	bool export_pack_only = false;
	bool install_android_build_template = false;
	bool export_patch = false;
#ifdef MODULE_GDSCRIPT_ENABLED
	String gdscript_docs_path;
#endif
#ifndef DISABLE_DEPRECATED
	bool converting_project = false;
	bool validating_converting_project = false;
#endif // DISABLE_DEPRECATED
#endif // TOOLS_ENABLED

	MainTimerSync::init(OS::get_ticks_usec());
	List<String> args = OS::get_cmdline_args();

	for (List<String>::Element* E = args.front(); E; E = E->next()) {
		// First check parameters that do not have an argument to the right.

		// Doctest Unit Testing Handler
		// Designed to override and pass arguments to the unit test handler.
		if (E->get() == "--check-only") {
			check_only = true;
#ifdef TOOLS_ENABLED
		}
		else if (E->get() == "--no-docbase") {
			gen_flags |= 1;
		}
		else if (E->get() == "--gdextension-docs") {
			gen_flags |= 1;
			gen_flags |= 2;
#ifndef DISABLE_DEPRECATED
		}
		else if (E->get() == "--convert-3to4") {
			converting_project = true;
		}
		else if (E->get() == "--validate-conversion-3to4") {
			validating_converting_project = true;
#endif // DISABLE_DEPRECATED
		}
		else if (E->get() == "-e" || E->get() == "--editor") {
			editor = true;
		}
		else if (E->get() == "-p" || E->get() == "--project-manager") {
			project_manager = true;
		}
		else if (E->get() == "--recovery-mode") {
			recovery_mode = true;
		}
		else if (E->get() == "--install-android-build-template") {
			install_android_build_template = true;
#endif // TOOLS_ENABLED
		}
		else if (E->get() == "--scene") {
#if defined(OVERRIDE_PATH_ENABLED)
			E = E->next();
			if (E) {
				game_path = ResourceUID::ensure_path(E->get());
			}
			else {
				ERR_FAIL_V_MSG(EXIT_FAILURE, "Missing scene path, aborting.");
			}
#else
			ERR_PRINT("`--scene` was specified on the command line, but this Godot binary was "
					  "compiled without support for path overrides. Aborting.\n"
					  "To be able to use it, use the `disable_path_overrides=no` SCons option when "
					  "compiling Godot.\n");
			return EXIT_FAILURE;
#endif // defined(OVERRIDE_PATH_ENABLED)
		}
		else if (E->get().length() && E->get()[0] != '-' && positional_arg.is_empty() &&
				   game_path.is_empty()) {
			positional_arg = E->get();

			String scene_path = ResourceUID::ensure_path(E->get());
			if (scene_path.ends_with(".scn") || scene_path.ends_with(".tscn") ||
				scene_path.ends_with(".escn") || scene_path.ends_with(".res") ||
				scene_path.ends_with(".tres")) {
				// Only consider the positional argument to be a scene path if it ends with
				// a file extension associated with Godot scenes. This makes it possible
				// for projects to parse command-line arguments for custom CLI arguments
				// or other file extensions without trouble. This can be used to implement
				// "drag-and-drop onto executable" logic, which can prove helpful
				// for non-game applications.
#if defined(OVERRIDE_PATH_ENABLED)
				game_path = scene_path;
#else
				ERR_PRINT("Scene path was specified on the command line, but this Godot binary was "
						  "compiled without support for path overrides. Aborting.\n"
						  "To be able to use it, use the `disable_path_overrides=no` SCons option "
						  "when compiling Godot.\n");
				return EXIT_FAILURE;
#endif // defined(OVERRIDE_PATH_ENABLED)
			}
		}
		// Then parameters that have an argument to the right.
		else if (E->next()) {
			bool parsed_pair = true;
			if (E->get() == "-s" || E->get() == "--script") {
				script = E->next()->get();
			}
			else if (E->get() == "--main-loop") {
				main_loop_type = E->next()->get();
#ifdef TOOLS_ENABLED
			}
			else if (E->get() == "--doctool") {
				doc_tool_path = E->next()->get();
				if (doc_tool_path.begins_with("-")) {
					// Assuming other command line arg, so default to cwd.
					doc_tool_path = ".";
					doc_tool_implicit_cwd = true;
					parsed_pair = false;
				}
#ifdef MODULE_GDSCRIPT_ENABLED
			}
			else if (E->get() == "--gdscript-docs") {
				gdscript_docs_path = E->next()->get();
#endif
			}
			else if (E->get() == "--export-release") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true; // needs editor
				_export_preset = E->next()->get();
			}
			else if (E->get() == "--export-debug") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true; // needs editor
				_export_preset = E->next()->get();
				export_debug = true;
			}
			else if (E->get() == "--export-pack") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true;
				_export_preset = E->next()->get();
				export_pack_only = true;
			}
			else if (E->get() == "--export-patch") {
				ERR_FAIL_COND_V_MSG(!editor && !found_project, EXIT_FAILURE,
					"Please provide a valid project path when exporting, aborting.");
				editor = true;
				_export_preset = E->next()->get();
				export_pack_only = true;
				export_patch = true;
			}
			else if (E->get() == "--patches") {
				patches = E->next()->get().split(",", false);
#endif
			}
			else {
				// The parameter does not match anything known, don't skip the next argument
				parsed_pair = false;
			}
			if (parsed_pair) {
				E = E->next();
			}
		}
		else if (E->get().begins_with("--export-")) {
			ERR_FAIL_V_MSG(EXIT_FAILURE, "Missing export preset name, aborting.");
		}
#ifdef TOOLS_ENABLED
		// Handle case where no path is given to --doctool.
		else if (E->get() == "--doctool") {
			doc_tool_path = ".";
			doc_tool_implicit_cwd = true;
		}
#endif
	}

#ifdef TOOLS_ENABLED
#ifdef MODULE_GDSCRIPT_ENABLED
	if (!doc_tool_path.is_empty() && gdscript_docs_path.is_empty()) {
#else
	if (!doc_tool_path.is_empty()) {
#endif
		// Needed to instance editor-only classes for their default values
		Engine::set_editor_hint(true);

		// Translate the class reference only when `-l LOCALE` parameter is given.
		if (!locale.is_empty() && locale != "en") {
			load_doc_translations(locale);
		}

		{
			Ref<DirAccess> da = DirAccess::open(doc_tool_path);
			ERR_FAIL_COND_V_MSG(da.is_null(), EXIT_FAILURE,
				"Argument supplied to --doctool must be a valid directory path.");
			// Ensure that doctool is running in the root dir, but only if
			// user did not manually specify a path as argument.
			if (doc_tool_implicit_cwd) {
				ERR_FAIL_COND_V_MSG(!da->dir_exists("doc"), EXIT_FAILURE,
					"--doctool must be run from the Godot repository's root folder, or specify a "
					"path that points there.");
			}
		}

		Error err;
		HashMap<String, String> doc_data_classes;
		HashSet<String> checked_paths;
		__print_line("Loading docs...");

		const bool gdextension_docs = (gen_flags & 2) != 0;

		if (!gdextension_docs) {
			for (int i = 0; i < _doc_data_class_path_count; i++) {
				// Custom modules are always located by absolute path.
				String path = _doc_data_class_paths[i].path;
				if (path.is_relative_path()) {
					path = doc_tool_path.path_join(path);
				}
				String name = _doc_data_class_paths[i].name;
				doc_data_classes[name] = path;
				if (!checked_paths.has(path)) {
					checked_paths.insert(path);

					// Create the module documentation directory if it doesn't exist
					Ref<DirAccess> da = DirAccess::create_for_path(path);
					err = da->make_dir_recursive(path);
					ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
						"Error: Can't create directory: " + path + ": " + itos(err));

					__print_line("Loading docs from: " + path);
					err = DocTools::load_classes(path);
					ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
						"Error loading docs from: " + path + ": " + itos(err));
				}
			}
		}

		// For GDExtension docs, use a path that is compatible with Godot modules.
		String index_path = gdextension_docs ? doc_tool_path.path_join("doc_classes")
											 : doc_tool_path.path_join("doc/classes");
		// Create the main documentation directory if it doesn't exist
		Ref<DirAccess> da = DirAccess::create_for_path(index_path);
		err = da->make_dir_recursive(index_path);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
			"Error: Can't create index directory: " + index_path + ": " + itos(err));

		__print_line("Loading classes from: " + index_path);
		err = DocTools::load_classes(index_path);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE,
			"Error loading classes from: " + index_path + ": " + itos(err));
		checked_paths.insert(index_path);

		__print_line("Merging docs...");

		for (const String& E : checked_paths) {
			__print_line("Erasing old docs at: " + E);
			err = DocTools::erase_classes(E);
			ERR_FAIL_COND_V_MSG(
				err != OK, EXIT_FAILURE, "Error erasing old docs at: " + E + ": " + itos(err));
		}

		__print_line("Generating new docs...");
		err = DocTools::save_classes(index_path, doc_data_classes, !gdextension_docs);
		ERR_FAIL_COND_V_MSG(err != OK, EXIT_FAILURE, "Error saving new docs:" + itos(err));

		__print_line("Deleting docs cache...");
		String doc_cache_path = EditorPaths::get_cache_dir().path_join("editor_doc_cache-4.5.res");
		if (FileAccess::exists(doc_cache_path)) {
			DirAccess::remove_file_or_error(doc_cache_path);
		}

		return EXIT_SUCCESS;
	}

#ifndef DISABLE_DEPRECATED
	if (converting_project || validating_converting_project) {
		return EXIT_FAILURE;
	}
#endif // DISABLE_DEPRECATED

#endif // TOOLS_ENABLED

#if !defined(OVERRIDE_PATH_ENABLED)
	script = String();
	game_path = String();
	main_loop_type = String();
#endif // defined(OVERRIDE_PATH_ENABLED)
	if (game_path.is_empty() && ProjectSettings::is_project_loaded()) {
		const char* ms = ProjectSettings::get_project().config.main_scene;
		if (ms[0] != '\0') {
			game_path = String::utf8(ms);
		}
	}
#ifdef TOOLS_ENABLED
	if (!editor && !project_manager && !found_project && !cmdline_tool && script.is_empty() &&
		game_path.is_empty() && game_lib_path.is_empty()) {
		// If we end up here, it means we didn't manage to detect what we want to run.
		// Let's throw an error gently. The code leading to this is pretty brittle so
		// this might end up triggered by valid usage, in which case we'll have to
		// fine-tune further.
		OS::alert("Couldn't detect whether to run the editor, the project manager "
				  "or a specific project. Aborting.");
		ERR_FAIL_V_MSG(EXIT_FAILURE, "Couldn't detect whether to run the editor, the project "
									 "manager or a specific project. Aborting.");
	}
#endif

	SceneTree::initialize();
	if (!script.is_empty()) {
		SceneTree::finalize();
		return EXIT_FAILURE;
	}

	if (!SceneTree::is_initialized()) {
		ERR_FAIL_V_MSG(EXIT_FAILURE, "Invalid MainLoop type.");
	}

	if (DisplayServer::has_feature(DisplayServerEnums::FEATURE_ICON) && !has_icon &&
		OS::get_bundle_icon_path().is_empty()) {
		Ref<Image> icon = memnew(Image(app_icon_png));
		DisplayServer::set_icon(icon);
	}

#ifdef MACOS_ENABLED
	// TODO: Used to fix full-screen splash drawing on macOS, processing events before main loop is
	// fully initialized cause issues on Wayland, and has no effect on other platforms.
	if (minimum_time_msec) {
		int64_t minimum_time = 1000 * minimum_time_msec;
		uint64_t prev_time = OS::get_ticks_usec();
		while (minimum_time > 0) {
			DisplayServer::process_events();
			OS::delay_usec(100);

			uint64_t next_time = OS::get_ticks_usec();
			minimum_time -= (next_time - prev_time);
			prev_time = next_time;
		}
	}
	else {
		DisplayServer::process_events();
	}
#endif

	OS::benchmark_end_measure("Startup", "Main::Start");
	OS::benchmark_dump();

	if (ProjectSettings::is_project_loaded()) {
		const VoltaireProjectConfig& cfg = ProjectSettings::get_project().config;
		Renderer::set_default_clear_color(
				Color(cfg.clear_color[0], cfg.clear_color[1], cfg.clear_color[2], cfg.clear_color[3]));
	}
	else {
		Renderer::set_default_clear_color(Color(0.2f, 0.4f, 0.8f, 1.0f));
	}
	SceneTree::initialize_tree();

	Window* root = SceneTree::get_root();
	if (root) {
		root->show();
		Size2i win_size = root->get_size();
		if ((win_size.x <= 0 || win_size.y <= 0) && DisplayServer::is_initialized()) {
			win_size = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
		}
		if (win_size.x <= 0 || win_size.y <= 0) {
			win_size = Size2i(1152, 648);
		}
		bool ran_game_module = false;
		if (!editor && !project_manager &&
			(!game_lib_path.is_empty() || found_project)) {
			if (GameModule::try_autoload_for_project(ProjectSettings::get_resource_path(), game_lib_path)) {
				root->activate_standalone_viewport(win_size);
				GameModule::initialize_root(root);
				ran_game_module = true;
			} else if (!game_lib_path.is_empty()) {
				ERR_FAIL_V_MSG(EXIT_FAILURE, "Failed to load --game-lib: " + game_lib_path);
			} else {
				String scene_to_run = game_path.is_empty() ? String("res://main.vscn") : game_path;
				if (SceneTree::load_vscn_scene(scene_to_run, root) > 0) {
					root->activate_standalone_viewport(win_size);
					if (ProjectSettings::is_project_loaded()) {
						const char* pname = ProjectSettings::get_project().config.project_name;
						if (pname[0] != '\0') {
							root->set_title(String::utf8(pname) + " - Voltaire");
						}
					}
					ran_game_module = true;
				}
			}
		}
		if (!ran_game_module) {
#ifdef TOOLS_ENABLED
			if (editor) {
				EditorUI::initialize(
					RID(), win_size, ProjectSettings::get_resource_path(), String(), false);
			}
			else if (found_project && !project_manager) {
				EditorUI::initialize(
					RID(), win_size, ProjectSettings::get_resource_path(), String(), true);
			}
			else {
				ProjectManager::initialize(RID(), win_size);
			}
#else
			ProjectManager::initialize(RID(), win_size);
#endif
		}
	}
	else {
		__print_line("Window root failed to be created");
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}

/* Main iteration
 *
 * This is the iteration of the engine's game loop, advancing the state of physics,
 * rendering and audio.
 * It's called directly by the platform's OS::run method, where the loop is created
 * and monitored.
 *
 * The OS implementation can impact its draw step with the Main::force_redraw() method.
 */

uint64_t Main::last_ticks = 0;
uint32_t Main::frames = 0;
uint32_t Main::hide_print_fps_attempts = 3;
uint32_t Main::frame = 0;
bool Main::force_redraw_requested = false;
int Main::iterating = 0;

bool Main::is_iterating() { return iterating > 0; }

// For performance metrics.
static uint64_t physics_process_max = 0;
static uint64_t process_max = 0;
static uint64_t navigation_process_max = 0;

// Return false means iterating further, returning true means `OS::run`
// will terminate the program. In case of failure, the OS exit code needs
// to be set explicitly here (defaults to EXIT_SUCCESS).
bool Main::iteration()
{
	// Inside RendererCompositorRD::begin_frame or Main::iteration:
	iterating++;

	const uint64_t ticks = OS::get_ticks_usec();
	Engine::_frame_ticks = ticks;
	MainTimerSync::set_cpu_ticks_usec(ticks);
	MainTimerSync::set_fixed_fps(fixed_fps);

	const uint64_t ticks_elapsed = ticks - last_ticks;

	const int physics_ticks_per_second = Engine::get_user_physics_ticks_per_second();
	const double physics_step = 1.0 / physics_ticks_per_second;

	const double time_scale = Engine::get_effective_time_scale();

	MainFrameTime advance = MainTimerSync::advance(physics_step, physics_ticks_per_second);
	double process_step = advance.first.first;
	double scaled_step = process_step * time_scale;

	Engine::_process_step = process_step;
	Engine::_physics_interpolation_fraction = advance.second;

	uint64_t physics_process_ticks = 0;
	uint64_t process_ticks = 0;
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	uint64_t navigation_process_ticks = 0;
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)

	frame += ticks_elapsed;

	last_ticks = ticks;

	const int max_physics_steps = Engine::get_user_max_physics_steps_per_frame();
	if (fixed_fps == -1 && advance.first.second > max_physics_steps) {
		process_step -= (advance.first.second - max_physics_steps) * physics_step;
		advance.first.second = max_physics_steps;
	}

	bool exit = false;

	// process all our active interfaces
#ifndef XR_DISABLED

	XRServer::_process();
#endif // XR_DISABLED

	uint64_t physics_begin = OS::get_ticks_usec();
	Engine::_in_physics = true;

	for (int it = 0; it < advance.first.second; it++) {
		if (Input::is_agile_input_event_flushing()) {
			Input::flush_buffered_events();
		}

		MainLoop::iteration_prepare();
		Engine::_physics_frames++;

#ifndef PHYSICS_3D_DISABLED
		PhysicsServer3D::flush_queries();
#endif
#ifndef PHYSICS_2D_DISABLED
		PhysicsServer2D::flush_queries();
#endif

		if (MainLoop::physics_process(physics_step * time_scale)) {
			exit = true;
			break;
		}

#ifndef NAVIGATION_2D_DISABLED
		uint64_t nav_begin = OS::get_ticks_usec();
		NavigationServer2D::process(physics_step * time_scale);
		navigation_process_ticks += OS::get_ticks_usec() - nav_begin;
#endif
#ifndef NAVIGATION_3D_DISABLED
		uint64_t nav3_begin = OS::get_ticks_usec();
		NavigationServer3D::process(physics_step * time_scale);
		navigation_process_ticks += OS::get_ticks_usec() - nav3_begin;
#endif

#ifndef PHYSICS_3D_DISABLED
		PhysicsServer3D::sync();
		PhysicsServer3D::step(physics_step * time_scale);
		PhysicsServer3D::end_sync();
#endif
#ifndef PHYSICS_2D_DISABLED
		PhysicsServer2D::sync();
		PhysicsServer2D::step(physics_step * time_scale);
		PhysicsServer2D::end_sync();
#endif

		MainLoop::iteration_end();
	}

	Engine::_in_physics = false;
	physics_process_ticks = OS::get_ticks_usec() - physics_begin;
	physics_process_max = MAX(physics_process_ticks, physics_process_max);
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
	navigation_process_max = MAX(navigation_process_ticks, navigation_process_max);
#endif

	if (Input::is_agile_input_event_flushing()) {
		Input::flush_buffered_events();
	}

#ifndef PHYSICS_3D_DISABLED
	PhysicsServer3D::flush_queries();
#endif
#ifndef PHYSICS_2D_DISABLED
	PhysicsServer2D::flush_queries();
#endif

	uint64_t process_begin = OS::get_ticks_usec();

	if (MainLoop::process(process_step * time_scale)) {
		exit = true;
	}
#ifdef TOOLS_ENABLED
	if (exit && EditorUI::is_playing_live()) {
		exit = false;
		SceneTree::clear_quit_request();
		EditorUI::stop_play();
	}
#endif

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::process(process_step * time_scale);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::process(process_step * time_scale);
#endif // NAVIGATION_3D_DISABLED

	Renderer::sync(); // sync if still drawing from previous frames.

	if (ProjectManager::is_initialized()) {
		ProjectManager::poll();
	}
#ifdef TOOLS_ENABLED
	if (EditorUI::is_initialized()) {
		EditorUI::poll(scaled_step);
	}
#endif

	if (DisplayServer::window_can_draw()) {
		Renderer::draw(true, scaled_step);
	}

	const bool has_pending_resources_for_processing =
		RD::data && RD::has_pending_resources_for_processing();

	process_ticks = OS::get_ticks_usec() - process_begin;
	process_max = MAX(process_ticks, process_max);
	uint64_t frame_time = OS::get_ticks_usec() - ticks;

	AudioServer::update();

	frames++;
	Engine::_process_frames++;

	if (frame > 1000000) {
		// Wait a few seconds before printing FPS, as FPS reporting just after the engine has
		// started is inaccurate.
		if (hide_print_fps_attempts == 0) {
			if (editor || project_manager) {
				if (print_fps) {
					__print_line(vformat(
						"Editor FPS: %d (%s mspf)", frames, rtos(1000.0 / frames).pad_decimals(2)));
				}
			}
			else if (print_fps) {
				__print_line(vformat(
					"Project FPS: %d (%s mspf)", frames, rtos(1000.0 / frames).pad_decimals(2)));
			}
		}
		else {
			hide_print_fps_attempts--;
		}

		Engine::_fps = frames;
		Performance::set_process_time(USEC_TO_SEC(process_max));
		Performance::set_physics_process_time(USEC_TO_SEC(physics_process_max));
		Performance::set_navigation_process_time(USEC_TO_SEC(navigation_process_max));
		process_max = 0;
		physics_process_max = 0;
		navigation_process_max = 0;

		frame %= 1000000;
		frames = 0;
	}

	iterating--;

	if (movie_writer) {
		movie_writer->add_frame();
	}

#ifdef TOOLS_ENABLED
	bool quit_after_timeout = false;
#endif
	if ((quit_after > 0) && (Engine::_process_frames >= quit_after)) {
#ifdef TOOLS_ENABLED
		quit_after_timeout = true;
#endif
		exit = true;
	}

#ifdef TOOLS_ENABLED
	if (wait_for_import && EditorFileSystem::is_initialized() &&
		EditorFileSystem::doing_first_scan()) {
		exit = false;
	}
#endif

	if (fixed_fps != -1) {
		return exit;
	}

	bool wake_for_events = SceneTree::is_initialized() && SceneTree::is_accessibility_enabled();

	OS::add_frame_delay(DisplayServer::window_can_draw(), wake_for_events);

#ifdef TOOLS_ENABLED
	if (auto_build_solutions) {
		auto_build_solutions = false;
		// Only relevant when running the editor.
		if (!editor) {
			OS::set_exit_code(EXIT_FAILURE);
			ERR_FAIL_V_MSG(true, "Command line option --build-solutions was passed, but no project "
								 "is being edited. Aborting.");
		}
		OS::set_exit_code(EXIT_FAILURE);
		ERR_FAIL_V_MSG(true, "Command line option --build-solutions is not supported without a "
							 "registered build callback. Aborting.");
	}
#endif

	return exit;
}

void Main::force_redraw() { force_redraw_requested = true; }

/* Engine deinitialization
 *
 * Responsible for freeing all the memory allocated by previous setup steps,
 * so that the engine closes cleanly without leaking memory or crashing.
 * The order matters as some of those steps are linked with each other.
 */
void Main::cleanup(bool p_force)
{
	Thread::make_main_thread();

	OS::benchmark_begin_measure("Shutdown", "Main::Cleanup");
	if (!p_force) {
		ERR_FAIL_COND(!_start_success);
	}

	// Printing in the usual way can become problematic during/after cleanup.
	CoreGlobals::print_ready = false;

	for (int i = 0; i < TextServerManager::get_interface_count(); i++) {
		TextServerManager::get_interface(i)->cleanup();
	}

	if (movie_writer) {
		movie_writer->end();
	}

	ResourceLoader::clear_thread_load_tasks();

	ResourceLoader::remove_custom_loaders();
	ResourceSaver::remove_custom_savers();
	PropertyListHelper::clear_base_helpers();

	// Remove the lock file if the engine exits successfully. Some automated processes such as
	// --export/--import can bypass and/or finish faster than the existing check to remove the lock
	// file.
	if (OS::get_exit_code() == EXIT_SUCCESS) {
		OS::remove_lock_file();
	}

	OS::delete_main_loop();
	GameModule::unload();
	game_lib_path = String();
	s_initial_launch_cwd = String();

#ifndef NAVIGATION_2D_DISABLED
	NavigationServer2D::finalize();
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	NavigationServer3D::finalize();
#endif // NAVIGATION_3D_DISABLED

	CameraServer::finalize();

	OS::_cmdline.clear();
	OS::_user_args.clear();
	OS::_execpath = "";
	OS::_local_clipboard = "";

	ResourceLoader::clear_translation_remaps();

	// Sync pending commands that may have been queued from a different thread during ScriptServer
	// finalization
	Renderer::sync();

#ifdef TOOLS_ENABLED
	if (EditorUI::is_initialized()) {
		EditorUI::finalize();
	}
#endif
	if (ProjectManager::is_initialized()) {
		ProjectManager::finalize();
	}

	if (ThemeDB::is_initialized()) {
		ThemeDB::finalize_theme();
	}

	// clear global shader variables before scene and other graphics stuff are deinitialized.
	Renderer::global_shader_parameters_clear();

	Renderer::finalize();

#ifndef XR_DISABLED
	if (XRServer::is_initialized()) {
		// Now that we're unregistering properly in plugins we need to keep access to xr_server for
		// a little longer We do however unset our primary interface
		XRServer::set_primary_interface(Ref<XRInterface>());
	}
#endif // XR_DISABLED

	ImageLoader::cleanup();

	unregister_platform_apis();
	unregister_driver_types();
	unregister_scene_types();

	finalize_theme_db();
#ifdef TOOLS_ENABLED
	EditorSettings::finalize();
	EditorPaths::finalize();
#endif
	finalize_physics();
	unregister_server_types();

#ifndef XR_DISABLED
	XRServer::finalize();
#endif // XR_DISABLED

	if (AudioServer::is_initialized()) {
		AudioServer::finish();
		AudioServer::finalize();
	}

	OS::finalize();

	finalize_display();

	Input::finalize();

#ifdef MINIZIP_ENABLED
	ZipArchive::finalize();
#endif
	PackedData::finalize();
	Performance::finalize();
	InputMap::finalize();
	TranslationServer::finalize();
	TextServerManager::finalize();

	if (OS::is_restart_on_exit_set()) {
		// attempt to restart with arguments
		List<String> args = OS::get_restart_on_exit_arguments();
		OS::create_instance(args);
		OS::set_restart_on_exit(false, List<String>()); // clear list (uses memory)
	}

#if defined(STEAMAPI_ENABLED)
	SteamTracker::shutdown();
#endif

	unregister_core_driver_types();
	unregister_core_extensions();

	unregister_core_types();

	OS::benchmark_end_measure("Shutdown", "Main::Cleanup");
	OS::benchmark_dump();

	OS::finalize_core();

	Thread::release_main_thread();
}

void Main::setup_boot_logo() {}

#ifdef MAIN_PRINT
#undef MAIN_PRINT
#endif

#include "servers/display/display_server.h"

// Uncomment this define to get more debugging logs for the delta smoothing.
// #define GODOT_DEBUG_DELTA_SMOOTHER
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
#include "core/string/string.h"
#endif



/////////////////////////////////

void MainTimerSync::made_new_estimate() {
	_hits_above_estimated = 0;
	_hits_at_estimated = 0;
	_hits_below_estimated = 0;
	_hits_one_above_estimated = 0;
	_hits_one_below_estimated = 0;

	_estimate_complete = false;

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
	print_line("estimated fps " + itos(_estimated_fps));
#endif
}

void MainTimerSync::update_refresh_rate_estimator(int64_t p_delta) {
	// the calling code should prevent 0 or negative values of delta
	// (preventing divide by zero)

	// note that if the estimate gets locked, and something external changes this
	// (e.g. user changes to non-vsync in the OS), then the results may be less than ideal,
	// but usually it will detect this via the FPS measurement and not attempt smoothing.
	// This should be a rare occurrence anyway, and will be cured next time user restarts game.
	if (_estimate_locked) {
		return;
	}

	// First average the delta over NUM_READINGS
	_estimator_total_delta += p_delta;
	_estimator_delta_readings++;

	const int NUM_READINGS = 60;

	if (_estimator_delta_readings < NUM_READINGS) {
		return;
	}

	// use average
	p_delta = _estimator_total_delta / NUM_READINGS;

	// reset the averager for next time
	_estimator_delta_readings = 0;
	_estimator_total_delta = 0;

	///////////////////////////////

	int fps = Math::round(1000000.0 / p_delta);

	// initial estimation, to speed up converging, special case we will estimate the refresh rate
	// from the first average FPS reading
	if (_estimated_fps == 0) {
		// below 50 might be chugging loading stuff, or else
		// dropping loads of frames, so the estimate will be inaccurate
		if (fps >= 50) {
			_estimated_fps = fps;
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
			print_line("initial guess (average measured) refresh rate: " + itos(fps));
#endif
		} else {
			// can't get started until above 50
			return;
		}
	}

	// we hit our exact estimated refresh rate.
	// increase our confidence in the estimate.
	if (fps == _estimated_fps) {
		// note that each hit is an average of NUM_READINGS frames
		_hits_at_estimated++;

		if (_estimate_complete && _hits_at_estimated == 20) {
			_estimate_locked = true;
#ifdef GODOT_DEBUG_DELTA_SMOOTHER
			print_line("estimate LOCKED at " + itos(_estimated_fps) + " fps");
#endif
			return;
		}

		// if we are getting pretty confident in this estimate, decide it is complete
		// (it can still be increased later, and possibly lowered but only for a short time)
		if ((!_estimate_complete) && (_hits_at_estimated > 2)) {
			// when the estimate is complete we turn on smoothing
			if (_estimated_fps) {
				_estimate_complete = true;
				_vsync_delta = 1000000 / _estimated_fps;

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
				print_line("estimate complete. vsync_delta " + itos(_vsync_delta) + ", fps " + itos(_estimated_fps));
#endif
			}
		}

#ifdef GODOT_DEBUG_DELTA_SMOOTHER
		if ((_hits_at_estimated % (400 / NUM_READINGS)) == 0) {
			String sz = "hits at estimated : " + itos(_hits_at_estimated) + ", above : " + itos(_hits_above_estimated) + "( " + itos(_hits_one_above_estimated) + " ), below : " + itos(_hits_below_estimated) + " (" + itos(_hits_one_below_estimated) + " )";

			print_line(sz);
		}
#endif

		return;
	}

	const int SIGNIFICANCE_UP = 1;
	const int SIGNIFICANCE_DOWN = 2;

	// we are not usually interested in slowing the estimate
	// but we may have overshot, so make it possible to reduce
	if (fps < _estimated_fps) {
		// micro changes
		if (fps == (_estimated_fps - 1)) {
			_hits_one_below_estimated++;

			if ((_hits_one_below_estimated > _hits_at_estimated) && (_hits_one_below_estimated > SIGNIFICANCE_DOWN)) {
				_estimated_fps--;
				made_new_estimate();
			}

			return;
		} else {
			_hits_below_estimated++;

			// don't allow large lowering if we are established at a refresh rate, as it will probably be dropped frames
			bool established = _estimate_complete && (_hits_at_estimated > 10);

			// macro changes
			// note there is a large barrier to macro lowering. That is because it is more likely to be dropped frames
			// than mis-estimation of the refresh rate.
			if (!established) {
				if (((_hits_below_estimated / 8) > _hits_at_estimated) && (_hits_below_estimated > SIGNIFICANCE_DOWN)) {
					// decrease the estimate
					_estimated_fps--;
					made_new_estimate();
				}
			}

			return;
		}
	}

	// Changes increasing the estimate.
	// micro changes
	if (fps == (_estimated_fps + 1)) {
		_hits_one_above_estimated++;

		if ((_hits_one_above_estimated > _hits_at_estimated) && (_hits_one_above_estimated > SIGNIFICANCE_UP)) {
			_estimated_fps++;
			made_new_estimate();
		}
		return;
	} else {
		_hits_above_estimated++;

		// macro changes
		if ((_hits_above_estimated > _hits_at_estimated) && (_hits_above_estimated > SIGNIFICANCE_UP)) {
			// increase the estimate
			int change = fps - _estimated_fps;
			change /= 2;
			change = MAX(1, change);

			_estimated_fps += change;
			made_new_estimate();
		}
		return;
	}
}

bool MainTimerSync::fps_allows_smoothing(int64_t p_delta) {
	_measurement_time += p_delta;
	_measurement_frame_count++;

	if (_measurement_frame_count == _measurement_end_frame) {
		// only switch on or off if the estimate is complete
		if (_estimate_complete) {
			int64_t time_passed = _measurement_time - _measurement_start_time;

			// average delta
			time_passed /= MEASURE_FPS_OVER_NUM_FRAMES;

			// estimate fps
			if (time_passed) {
				double fps = 1000000.0 / time_passed;
				double ratio = fps / (double)_estimated_fps;

				if ((ratio > 0.95) && (ratio < 1.05)) {
					_measurement_allows_smoothing = true;
				} else {
					_measurement_allows_smoothing = false;
				}
			}
		} // estimate complete

		// new start time for next iteration
		_measurement_start_time = _measurement_time;
		_measurement_end_frame += MEASURE_FPS_OVER_NUM_FRAMES;
	}

	return _measurement_allows_smoothing;
}

int64_t MainTimerSync::smooth_delta(int64_t p_delta) {
	// Conditions to disable smoothing.
	// Note that vsync is a request, it cannot be relied on, the OS may override this.
	// If the OS turns vsync on without vsync in the app, smoothing will not be enabled.
	// If the OS turns vsync off with sync enabled in the app, the smoothing must detect this
	// via the error metric and switch off.
	// Also only try smoothing if vsync is enabled (classical vsync, not new types) ..
	// This condition is currently checked before calling smooth_delta().
	if (!OS::is_delta_smoothing_enabled() || Engine::is_editor_hint()) {
		return p_delta;
	}

	// only attempt smoothing if vsync is selected
	DisplayServerEnums::VSyncMode vsync_mode = DisplayServer::window_get_vsync_mode(DisplayServerEnums::MAIN_WINDOW_ID);
	if (vsync_mode != DisplayServerEnums::VSYNC_ENABLED) {
		return p_delta;
	}

	// Very important, ignore long deltas and pass them back unmodified.
	// This is to deal with resuming after suspend for long periods.
	if (p_delta > 1000000) {
		return p_delta;
	}

	// keep a running guesstimate of the FPS, and turn off smoothing if
	// conditions not close to the estimated FPS
	if (!fps_allows_smoothing(p_delta)) {
		return p_delta;
	}

	// we can't cope with negative deltas .. OS bug on some hardware
	// and also very small deltas caused by vsync being off.
	// This could possibly be part of a hiccup, this value isn't fixed in stone...
	if (p_delta < 1000) {
		return p_delta;
	}

	// note still some vsync off will still get through to this point...
	// and we need to cope with it by not converging the estimator / and / or not smoothing
	update_refresh_rate_estimator(p_delta);

	// no smoothing until we know what the refresh rate is
	if (!_estimate_complete) {
		return p_delta;
	}

	// accumulate the time we have available to use
	_leftover_time += p_delta;

	// how many vsyncs units can we fit?
	int64_t units = _leftover_time / _vsync_delta;

	// a delta must include minimum 1 vsync
	// (if it is less than that, it is either random error or we are no longer running at the vsync rate,
	// in which case we should switch off delta smoothing, or re-estimate the refresh rate)
	units = MAX(units, 1);

	_leftover_time -= units * _vsync_delta;

	return units * _vsync_delta;
}

/////////////////////////////////////

// returns the fraction of p_physics_step required for the timer to overshoot
// before advance_core considers changing the physics_steps return from
// the typical values as defined by typical_physics_steps
double MainTimerSync::get_physics_jitter_fix() {
	return Engine::get_physics_jitter_fix();
}

// gets our best bet for the average number of physics steps per render frame
// return value: number of frames back this data is consistent
int MainTimerSync::get_average_physics_steps(double &p_min, double &p_max) {
	p_min = typical_physics_steps[0];
	p_max = p_min + 1;

	for (int i = 1; i < CONTROL_STEPS; ++i) {
		const double typical_lower = typical_physics_steps[i];
		const double current_min = typical_lower / (i + 1);
		if (current_min > p_max) {
			return i; // bail out if further restrictions would void the interval
		} else if (current_min > p_min) {
			p_min = current_min;
		}
		const double current_max = (typical_lower + 1) / (i + 1);
		if (current_max < p_min) {
			return i;
		} else if (current_max < p_max) {
			p_max = current_max;
		}
	}

	return CONTROL_STEPS;
}

// advance physics clock by p_process_step, return appropriate number of steps to simulate
MainFrameTime MainTimerSync::advance_core(double p_physics_step, int p_physics_ticks_per_second, double p_process_step) {
	MainFrameTime ret;

	ret.first.first = p_process_step;

	// simple determination of number of physics iteration
	time_accum += ret.first.first;
	ret.first.second = std::floor(time_accum * p_physics_ticks_per_second);

	int min_typical_steps = typical_physics_steps[0];
	int max_typical_steps = min_typical_steps + 1;

	// given the past recorded steps and typical steps to match, calculate bounds for this
	// step to be typical
	bool update_typical = false;

	for (int i = 0; i < CONTROL_STEPS - 1; ++i) {
		int steps_left_to_match_typical = typical_physics_steps[i + 1] - accumulated_physics_steps[i];
		if (steps_left_to_match_typical > max_typical_steps ||
				steps_left_to_match_typical + 1 < min_typical_steps) {
			update_typical = true;
			break;
		}

		if (steps_left_to_match_typical > min_typical_steps) {
			min_typical_steps = steps_left_to_match_typical;
		}
		if (steps_left_to_match_typical + 1 < max_typical_steps) {
			max_typical_steps = steps_left_to_match_typical + 1;
		}
	}

#ifdef DEBUG_ENABLED
	if (max_typical_steps < 0) {
		WARN_PRINT_ONCE("`max_typical_steps` is negative. This could hint at an engine bug or system timer misconfiguration.");
	}
#endif

	// try to keep it consistent with previous iterations
	if (ret.first.second < min_typical_steps) {
		const int max_possible_steps = std::floor((time_accum)*p_physics_ticks_per_second + get_physics_jitter_fix());
		if (max_possible_steps < min_typical_steps) {
			ret.first.second = max_possible_steps;
			update_typical = true;
		} else {
			ret.first.second = min_typical_steps;
		}
	} else if (ret.first.second > max_typical_steps) {
		const int min_possible_steps = std::floor((time_accum)*p_physics_ticks_per_second - get_physics_jitter_fix());
		if (min_possible_steps > max_typical_steps) {
			ret.first.second = min_possible_steps;
			update_typical = true;
		} else {
			ret.first.second = max_typical_steps;
		}
	}

	if (ret.first.second < 0) {
		ret.first.second = 0;
	}

	time_accum -= ret.first.second * p_physics_step;

	// keep track of accumulated step counts
	for (int i = CONTROL_STEPS - 2; i >= 0; --i) {
		accumulated_physics_steps[i + 1] = accumulated_physics_steps[i] + ret.first.second;
	}
	accumulated_physics_steps[0] = ret.first.second;

	if (update_typical) {
		for (int i = CONTROL_STEPS - 1; i >= 0; --i) {
			if (typical_physics_steps[i] > accumulated_physics_steps[i]) {
				typical_physics_steps[i] = accumulated_physics_steps[i];
			} else if (typical_physics_steps[i] < accumulated_physics_steps[i] - 1) {
				typical_physics_steps[i] = accumulated_physics_steps[i] - 1;
			}
		}
	}

	return ret;
}

// calls advance_core, keeps track of deficit it adds to animaption_step, make sure the deficit sum stays close to zero
MainFrameTime MainTimerSync::advance_checked(double p_physics_step, int p_physics_ticks_per_second, double p_process_step) {
	if (fixed_fps != -1) {
		p_process_step = 1.0 / fixed_fps;
	}

	float min_output_step = p_process_step / 8;
	min_output_step = MAX(min_output_step, 1E-6);

	// compensate for last deficit
	p_process_step += time_deficit;

	MainFrameTime ret = advance_core(p_physics_step, p_physics_ticks_per_second, p_process_step);

	// we will do some clamping on ret.first.first and need to sync those changes to time_accum,
	// that's easiest if we just remember their fixed difference now
	const double process_minus_accum = ret.first.first - time_accum;

	// first, least important clamping: keep ret.first.first consistent with typical_physics_steps.
	// this smoothes out the process steps and culls small but quick variations.
	{
		double min_average_physics_steps, max_average_physics_steps;
		int consistent_steps = get_average_physics_steps(min_average_physics_steps, max_average_physics_steps);
		if (consistent_steps > 3) {
			main_frame_time_clamp_process_step(ret, min_average_physics_steps * p_physics_step, max_average_physics_steps * p_physics_step);
		}
	}

	// second clamping: keep abs(time_deficit) < jitter_fix * frame_slise
	double max_clock_deviation = get_physics_jitter_fix() * p_physics_step;
	main_frame_time_clamp_process_step(ret, p_process_step - max_clock_deviation, p_process_step + max_clock_deviation);

	// last clamping: make sure time_accum is between 0 and p_physics_step for consistency between physics and process
	main_frame_time_clamp_process_step(ret, process_minus_accum, process_minus_accum + p_physics_step);

	// all the operations above may have turned ret.p_process_step negative or zero, keep a minimal value
	if (ret.first.first < min_output_step) {
		ret.first.first = min_output_step;
	}

	// restore time_accum
	time_accum = ret.first.first - process_minus_accum;

	// forcing ret.first.first to be positive may trigger a violation of the
	// promise that time_accum is between 0 and p_physics_step
#ifdef DEBUG_ENABLED
	if (time_accum < -1E-7) {
		WARN_PRINT_ONCE("Intermediate value of `time_accum` is negative. This could hint at an engine bug or system timer misconfiguration.");
	}
#endif

	if (time_accum > p_physics_step) {
		const int extra_physics_steps = std::floor(time_accum * p_physics_ticks_per_second);
		time_accum -= extra_physics_steps * p_physics_step;
		ret.first.second += extra_physics_steps;
	}

#ifdef DEBUG_ENABLED
	if (time_accum < -1E-7) {
		WARN_PRINT_ONCE("Final value of `time_accum` is negative. It should always be between 0 and `p_physics_step`. This hints at an engine bug.");
	}
	if (time_accum > p_physics_step + 1E-7) {
		WARN_PRINT_ONCE("Final value of `time_accum` is larger than `p_physics_step`. It should always be between 0 and `p_physics_step`. This hints at an engine bug.");
	}
#endif

	// track deficit
	time_deficit = p_process_step - ret.first.first;

	// p_physics_step is 1.0 / iterations_per_sec
	// i.e. the time in seconds taken by a physics tick
	ret.second = time_accum / p_physics_step;

	return ret;
}

// determine wall clock step since last iteration
double MainTimerSync::get_cpu_process_step() {
	uint64_t cpu_ticks_elapsed = current_cpu_ticks_usec - last_cpu_ticks_usec;
	last_cpu_ticks_usec = current_cpu_ticks_usec;

	cpu_ticks_elapsed = smooth_delta(cpu_ticks_elapsed);

	return cpu_ticks_elapsed / 1000000.0;
}

// start the clock
void MainTimerSync::init(uint64_t p_cpu_ticks_usec) {
	current_cpu_ticks_usec = last_cpu_ticks_usec = p_cpu_ticks_usec;
}

// set measured wall clock time
void MainTimerSync::set_cpu_ticks_usec(uint64_t p_cpu_ticks_usec) {
	current_cpu_ticks_usec = p_cpu_ticks_usec;
}

void MainTimerSync::set_fixed_fps(int p_fixed_fps) {
	fixed_fps = p_fixed_fps;
}

// advance one physics frame, return timesteps to take
MainFrameTime MainTimerSync::advance(double p_physics_step, int p_physics_ticks_per_second) {
	double cpu_process_step = get_cpu_process_step();

	return advance_checked(p_physics_step, p_physics_ticks_per_second, cpu_process_step);
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

int Performance::_get_orphan_node_count()
{
#ifdef DEBUG_ENABLED
	const int total_node_count = Node::total_node_count.get();
	const int orphan_node_count = total_node_count - _get_node_count();
	return orphan_node_count;
#else
	return 0;
#endif
}

String Performance::get_monitor_name(Monitor p_monitor)
{
	ERR_FAIL_INDEX_V(p_monitor, MONITOR_MAX, String());
	static const char* names[MONITOR_MAX] = {
		PNAME("time/fps"),
		PNAME("time/process"),
		PNAME("time/physics_process"),
		PNAME("time/navigation_process"),
		PNAME("memory/static"),
		PNAME("memory/static_max"),
		PNAME("memory/msg_buf_max"),
		PNAME("object/objects"),
		PNAME("object/resources"),
		PNAME("object/nodes"),
		PNAME("object/orphan_nodes"),
		PNAME("raster/total_objects_drawn"),
		PNAME("raster/total_primitives_drawn"),
		PNAME("raster/total_draw_calls"),
		PNAME("video/video_mem"),
		PNAME("video/texture_mem"),
		PNAME("video/buffer_mem"),
		PNAME("physics_2d/active_objects"),
		PNAME("physics_2d/collision_pairs"),
		PNAME("physics_2d/islands"),
		PNAME("physics_3d/active_objects"),
		PNAME("physics_3d/collision_pairs"),
		PNAME("physics_3d/islands"),
		PNAME("audio/driver/output_latency"),
#if !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
		PNAME("navigation/active_maps"),
		PNAME("navigation/regions"),
		PNAME("navigation/agents"),
		PNAME("navigation/links"),
		PNAME("navigation/polygons"),
		PNAME("navigation/edges"),
		PNAME("navigation/edges_merged"),
		PNAME("navigation/edges_connected"),
		PNAME("navigation/edges_free"),
		PNAME("navigation/obstacles"),
#endif // !defined(NAVIGATION_2D_DISABLED) || !defined(NAVIGATION_3D_DISABLED)
		PNAME("pipeline/compilations_canvas"),
		PNAME("pipeline/compilations_mesh"),
		PNAME("pipeline/compilations_surface"),
		PNAME("pipeline/compilations_draw"),
		PNAME("pipeline/compilations_specialization"),
#ifndef NAVIGATION_2D_DISABLED
		PNAME("navigation_2d/active_maps"),
		PNAME("navigation_2d/regions"),
		PNAME("navigation_2d/agents"),
		PNAME("navigation_2d/links"),
		PNAME("navigation_2d/polygons"),
		PNAME("navigation_2d/edges"),
		PNAME("navigation_2d/edges_merged"),
		PNAME("navigation_2d/edges_connected"),
		PNAME("navigation_2d/edges_free"),
		PNAME("navigation_2d/obstacles"),
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		PNAME("navigation_3d/active_maps"),
		PNAME("navigation_3d/regions"),
		PNAME("navigation_3d/agents"),
		PNAME("navigation_3d/links"),
		PNAME("navigation_3d/polygons"),
		PNAME("navigation_3d/edges"),
		PNAME("navigation_3d/edges_merged"),
		PNAME("navigation_3d/edges_connected"),
		PNAME("navigation_3d/edges_free"),
		PNAME("navigation_3d/obstacles"),
#endif // NAVIGATION_3D_DISABLED
	};
	static_assert(std_size(names) == MONITOR_MAX);

	return names[p_monitor];
}

double Performance::get_monitor(Monitor p_monitor)
{
	int info = 0;

	switch (p_monitor) {
	case TIME_FPS:
		return Engine::get_frames_per_second();
	case TIME_PROCESS:
		return _process_time;
	case TIME_PHYSICS_PROCESS:
		return _physics_process_time;
	case TIME_NAVIGATION_PROCESS:
		return _navigation_process_time;
	case MEMORY_STATIC:
		return Memory::get_mem_usage();
	case MEMORY_STATIC_MAX:
		return Memory::get_mem_max_usage();
	case OBJECT_RESOURCE_COUNT:
		return ResourceCache::get_cached_resource_count();
	case OBJECT_NODE_COUNT:
		return _get_node_count();
	case OBJECT_ORPHAN_NODE_COUNT:
		return _get_orphan_node_count();
	case RENDER_TOTAL_OBJECTS_IN_FRAME:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME);
	case RENDER_TOTAL_PRIMITIVES_IN_FRAME:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME);
	case RENDER_TOTAL_DRAW_CALLS_IN_FRAME:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME);
	case RENDER_VIDEO_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_VIDEO_MEM_USED);
	case RENDER_TEXTURE_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_TEXTURE_MEM_USED);
	case RENDER_BUFFER_MEM_USED:
		return Renderer::get_rendering_info(RSE::RENDERING_INFO_BUFFER_MEM_USED);
	case PIPELINE_COMPILATIONS_CANVAS:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS);
	case PIPELINE_COMPILATIONS_MESH:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_MESH);
	case PIPELINE_COMPILATIONS_SURFACE:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE);
	case PIPELINE_COMPILATIONS_DRAW:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW);
	case PIPELINE_COMPILATIONS_SPECIALIZATION:
		return Renderer::get_rendering_info(
			RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION);
#ifndef PHYSICS_2D_DISABLED
	case PHYSICS_2D_ACTIVE_OBJECTS:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_ACTIVE_OBJECTS);
	case PHYSICS_2D_COLLISION_PAIRS:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_COLLISION_PAIRS);
	case PHYSICS_2D_ISLAND_COUNT:
		return PhysicsServer2D::get_process_info(PS2DE::INFO_ISLAND_COUNT);
#else
	case PHYSICS_2D_ACTIVE_OBJECTS:
		return 0;
	case PHYSICS_2D_COLLISION_PAIRS:
		return 0;
	case PHYSICS_2D_ISLAND_COUNT:
		return 0;
#endif // PHYSICS_2D_DISABLED
#ifndef PHYSICS_3D_DISABLED
	case PHYSICS_3D_ACTIVE_OBJECTS:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_ACTIVE_OBJECTS);
	case PHYSICS_3D_COLLISION_PAIRS:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_COLLISION_PAIRS);
	case PHYSICS_3D_ISLAND_COUNT:
		return PhysicsServer3D::get_process_info(PS3DE::INFO_ISLAND_COUNT);
#else
	case PHYSICS_3D_ACTIVE_OBJECTS:
		return 0;
	case PHYSICS_3D_COLLISION_PAIRS:
		return 0;
	case PHYSICS_3D_ISLAND_COUNT:
		return 0;
#endif // PHYSICS_3D_DISABLED

	case AUDIO_OUTPUT_LATENCY:
		return AudioServer::get_output_latency();

		// Deprecated, use the 2D/3D specific ones instead.
	case NAVIGATION_ACTIVE_MAPS:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_ACTIVE_MAPS);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_ACTIVE_MAPS);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_REGION_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_REGION_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_REGION_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_AGENT_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_AGENT_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_AGENT_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_LINK_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_LINK_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_LINK_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_POLYGON_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_POLYGON_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_POLYGON_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_MERGE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_MERGE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_MERGE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_CONNECTION_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_CONNECTION_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_CONNECTION_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_EDGE_FREE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_FREE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_FREE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

	case NAVIGATION_OBSTACLE_COUNT:
#ifndef NAVIGATION_2D_DISABLED
		info = NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_2D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
		info += NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_3D_DISABLED
		return info;

#ifndef NAVIGATION_2D_DISABLED
	case NAVIGATION_2D_ACTIVE_MAPS:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_ACTIVE_MAPS);
	case NAVIGATION_2D_REGION_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_REGION_COUNT);
	case NAVIGATION_2D_AGENT_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_AGENT_COUNT);
	case NAVIGATION_2D_LINK_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_LINK_COUNT);
	case NAVIGATION_2D_POLYGON_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_POLYGON_COUNT);
	case NAVIGATION_2D_EDGE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_COUNT);
	case NAVIGATION_2D_EDGE_MERGE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_MERGE_COUNT);
	case NAVIGATION_2D_EDGE_CONNECTION_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_CONNECTION_COUNT);
	case NAVIGATION_2D_EDGE_FREE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_EDGE_FREE_COUNT);
	case NAVIGATION_2D_OBSTACLE_COUNT:
		return NavigationServer2D::get_process_info(
			NavigationServer2D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
	case NAVIGATION_3D_ACTIVE_MAPS:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_ACTIVE_MAPS);
	case NAVIGATION_3D_REGION_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_REGION_COUNT);
	case NAVIGATION_3D_AGENT_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_AGENT_COUNT);
	case NAVIGATION_3D_LINK_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_LINK_COUNT);
	case NAVIGATION_3D_POLYGON_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_POLYGON_COUNT);
	case NAVIGATION_3D_EDGE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_COUNT);
	case NAVIGATION_3D_EDGE_MERGE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_MERGE_COUNT);
	case NAVIGATION_3D_EDGE_CONNECTION_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_CONNECTION_COUNT);
	case NAVIGATION_3D_EDGE_FREE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_EDGE_FREE_COUNT);
	case NAVIGATION_3D_OBSTACLE_COUNT:
		return NavigationServer3D::get_process_info(
			NavigationServer3D::INFO_OBSTACLE_COUNT);
#endif // NAVIGATION_3D_DISABLED

	default: {
	}
	}

	return 0;
}

Performance::MonitorType Performance::get_monitor_type(Monitor p_monitor)
{
	ERR_FAIL_INDEX_V(p_monitor, MONITOR_MAX, MONITOR_TYPE_QUANTITY);
	// ugly
	static const MonitorType types[MONITOR_MAX] = {
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
#ifndef _3D_DISABLED
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_QUANTITY,
#endif // _3D_DISABLED

	};
	static_assert((sizeof(types) / sizeof(MonitorType)) == MONITOR_MAX);

	return types[p_monitor];
}

void Performance::set_process_time(double p_pt) { _process_time = p_pt; }

void Performance::set_physics_process_time(double p_pt) { _physics_process_time = p_pt; }

void Performance::set_navigation_process_time(double p_pt) { _navigation_process_time = p_pt; }

uint64_t Performance::get_monitor_modification_time() { return _monitor_modification_time; }

void Performance::initialize()
{
	_process_time = 0.0;
	_physics_process_time = 0.0;
	_navigation_process_time = 0.0;
	_monitor_modification_time = 0;
	_initialized = true;
}

void Performance::finalize()
{
	_process_time = 0.0;
	_physics_process_time = 0.0;
	_navigation_process_time = 0.0;
	_monitor_modification_time = 0;
	_initialized = false;
}

int Performance::_get_node_count() { return 0; }

#if defined(STEAMAPI_ENABLED)

// https://partner.steamgames.com/doc/sdk/api#initialization_and_shutdown

namespace SteamTracker {
static void *steam_library_handle = nullptr;
static SteamAPI_InitFunction steam_init_function = nullptr;
static SteamAPI_InitFlatFunction steam_init_flat_function = nullptr;
static SteamAPI_ShutdownFunction steam_shutdown_function = nullptr;
static bool steam_initialized = false;
static bool steam_active = false;

void init() {
	steam_active = true;
	String path;
	if (OS::has_feature("linuxbsd")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.so");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../lib").path_join("libsteam_api.so");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else if (OS::has_feature("windows")) {
		if (OS::has_feature("64")) {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api64.dll");
		} else {
			path = OS::get_executable_path().get_base_dir().path_join("steam_api.dll");
		}
		if (!FileAccess::exists(path)) {
			return;
		}
	} else if (OS::has_feature("macos")) {
		path = OS::get_executable_path().get_base_dir().path_join("libsteam_api.dylib");
		if (!FileAccess::exists(path)) {
			path = OS::get_executable_path().get_base_dir().path_join("../Frameworks").path_join("libsteam_api.dylib");
			if (!FileAccess::exists(path)) {
				return;
			}
		}
	} else {
		return;
	}

	Error err = OS::open_dynamic_library(path, steam_library_handle);
	if (err != OK) {
		steam_library_handle = nullptr;
		return;
	}
	print_verbose("Loaded SteamAPI library");

	void *symbol_handle = nullptr;
	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_InitFlat", symbol_handle, true); // Try new API, 1.59+.
	if (err != OK) {
		err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Init", symbol_handle); // Try old API.
		if (err != OK) {
			return;
		}
		steam_init_function = (SteamAPI_InitFunction)symbol_handle;
	} else {
		steam_init_flat_function = (SteamAPI_InitFlatFunction)symbol_handle;
	}

	err = OS::get_dynamic_library_symbol_handle(steam_library_handle, "SteamAPI_Shutdown", symbol_handle);
	if (err != OK) {
		return;
	}
	steam_shutdown_function = (SteamAPI_ShutdownFunction)symbol_handle;

	if (steam_init_flat_function) {
		char err_msg[1024] = {};
		steam_initialized = (steam_init_flat_function(&err_msg[0]) == SteamAPIInitResult_OK);
	} else if (steam_init_function) {
		steam_initialized = steam_init_function();
	}
}

void shutdown() {
	if (!steam_active) {
		return;
	}
	if (steam_shutdown_function && steam_initialized) {
		steam_shutdown_function();
	}
	if (steam_library_handle) {
		OS::close_dynamic_library(steam_library_handle);
	}
	steam_library_handle = nullptr;
	steam_init_function = nullptr;
	steam_init_flat_function = nullptr;
	steam_shutdown_function = nullptr;
	steam_initialized = false;
	steam_active = false;
}
} // namespace SteamTracker

#endif // STEAMAPI_ENABLED

#include "servers/display/display_server.h"

void unregister_android_api()
{
#if !defined(ANDROID_ENABLED)
	JavaClassWrapper::finalize();
#endif
}

#if !defined(ANDROID_ENABLED)

String JavaClass::get_java_class_name() const { return ""; }

Ref<JavaClass> JavaClass::get_java_parent_class() const { return Ref<JavaClass>(); }

bool JavaClass::has_java_method(const String&) const { return false; }

JavaClass::JavaClass() {}

JavaClass::~JavaClass() {}

Ref<JavaClass> JavaObject::get_java_class() const { return Ref<JavaClass>(); }

bool JavaObject::has_java_method(const String&) const { return false; }

void JavaClassWrapper::initialize() {}

void JavaClassWrapper::finalize() {}

Ref<JavaClass> JavaClassWrapper::_wrap(const String&, bool) { return Ref<JavaClass>(); }

void register_android_api() {}

#endif

#include "servers/display/display_server.h"

#if defined(IOS_ENABLED)

void register_ios_api() {
	godot_apple_embedded_plugins_initialize();
}

void unregister_ios_api() {
	godot_apple_embedded_plugins_deinitialize();
}

#else

void register_ios_api() {}
void unregister_ios_api() {}

#endif // IOS_ENABLED

#include "servers/display/display_server.h"

#if defined(VISIONOS_ENABLED)

void register_visionos_api() {
	godot_apple_embedded_plugins_initialize();
}

void unregister_visionos_api() {
	godot_apple_embedded_plugins_deinitialize();
}

#else

void register_visionos_api() {}
void unregister_visionos_api() {}

#endif // VISIONOS_ENABLED

#include "servers/display/display_server.h"

void unregister_web_api() {}

void register_web_api() {}

#if !defined(WEB_ENABLED)

bool JavaScriptBridge::pwa_needs_update() { return false; }

Error JavaScriptBridge::pwa_update() { return ERR_UNAVAILABLE; }

void JavaScriptBridge::force_fs_sync() {}

void JavaScriptBridge::download_buffer(
	Vector<uint8_t> p_arr, const String& p_name, const String& p_mime)
{
}

#endif

#define DEFINE_MAIN_GENERATED_REGISTRIES
#include "main/splash.gen.h"

namespace
{
String _detect_voltaire_engine_root()
{
	String env_root = OS::get_environment("VOLTAIRE_ROOT").strip_edges();
	if (!env_root.is_empty() && DirAccess::dir_exists_absolute(env_root)) {
		return env_root.simplify_path();
	}

	auto probe_upwards = [](const String& p_start) -> String {
		if (p_start.is_empty()) {
			return String();
		}
		String cur = p_start.simplify_path();
		for (int depth = 0; depth < 7 && !cur.is_empty(); depth++) {
			if (FileAccess::exists(cur.path_join("build/voltaire.ninja")) ||
				FileAccess::exists(cur.path_join("premake5.lua")) ||
				FileAccess::exists(cur.path_join("scene/main/scene_tree.h"))) {
				return cur;
			}
			String parent = cur.get_base_dir();
			if (parent.is_empty() || parent == cur) {
				break;
			}
			cur = parent;
		}
		return String();
	};

	String found = probe_upwards(OS::get_executable_path().get_base_dir());
	if (!found.is_empty()) {
		return found;
	}
	found = probe_upwards(s_initial_launch_cwd);
	if (!found.is_empty()) {
		return found;
	}
	return probe_upwards(OS::get_cwd());
}

void _collect_game_cpp_sources_dir(const String& p_dir, bool p_recurse, Vector<String>& r_out)
{
	if (!DirAccess::dir_exists_absolute(p_dir)) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	Vector<String> files;
	Vector<String> subdirs;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != "..") {
			if (da->current_is_dir()) {
				if (p_recurse && !item.begins_with(".")) {
					subdirs.push_back(p_dir.path_join(item));
				}
			} else if (item.to_lower().ends_with(".cpp")) {
				files.push_back(p_dir.path_join(item));
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
	files.sort();
	subdirs.sort();
	for (int i = 0; i < files.size(); i++) {
		r_out.push_back(files[i]);
	}
	for (int i = 0; i < subdirs.size(); i++) {
		_collect_game_cpp_sources_dir(subdirs[i], true, r_out);
	}
}

void _split_ninja_shell_flags(const String& p_line, Vector<String>& r_tokens)
{
	String cur;
	bool in_single = false;
	bool in_double = false;
	const int len = p_line.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = p_line[i];
		if (c == '\\' && !in_single && i + 1 < len) {
			const char32_t nxt = p_line[i + 1];
			if (in_double && (nxt == '"' || nxt == '\\' || nxt == '$' || nxt == '`')) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
			if (!in_double) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
		}
		if (c == '\'' && !in_double) {
			in_single = !in_single;
			continue;
		}
		if (c == '"' && !in_single) {
			in_double = !in_double;
			continue;
		}
		if (!in_single && !in_double && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
			if (!cur.is_empty()) {
				r_tokens.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		r_tokens.push_back(cur);
	}
}

uint64_t _fnv1a_mix_str(uint64_t p_hash, const String& p_str)
{
	CharString utf8 = p_str.utf8();
	const uint8_t* ptr = reinterpret_cast<const uint8_t*>(utf8.get_data());
	const int n = utf8.length();
	for (int i = 0; i < n; i++) {
		p_hash ^= uint64_t(ptr[i]);
		p_hash *= 1099511628211ULL;
	}
	p_hash ^= 0xFFu;
	p_hash *= 1099511628211ULL;
	return p_hash;
}

uint64_t _fnv1a_mix_u64(uint64_t p_hash, uint64_t p_val)
{
	for (int b = 0; b < 8; b++) {
		p_hash ^= (p_val >> (b * 8)) & 0xFFULL;
		p_hash *= 1099511628211ULL;
	}
	return p_hash;
}

uint64_t _file_mtime_ns(const String& p_path)
{
#if defined(UNIX_ENABLED)
	CharString utf8 = p_path.utf8();
	struct stat st;
	if (::stat(utf8.get_data(), &st) == 0) {
#if defined(__APPLE__)
		return uint64_t(st.st_mtimespec.tv_sec) * 1000000000ULL + uint64_t(st.st_mtimespec.tv_nsec);
#else
		return uint64_t(st.st_mtim.tv_sec) * 1000000000ULL + uint64_t(st.st_mtim.tv_nsec);
#endif
	}
	return 0;
#else
	return FileAccess::exists(p_path) ? FileAccess::get_modified_time(p_path) * 1000000000ULL : 0;
#endif
}

bool _depfile_inputs_up_to_date(const String& p_dep_path, uint64_t p_obj_mtime_ns)
{
	if (!FileAccess::exists(p_dep_path)) {
		return false;
	}
	String txt = FileAccess::get_file_as_string(p_dep_path);
	int colon = txt.find(":");
	if (colon < 0) {
		return false;
	}
	String rhs = txt.substr(colon + 1).replace("\\\r\n", " ").replace("\\\n", " ");
	Vector<String> deps;
	String cur;
	const int len = rhs.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = rhs[i];
		if (c == '\\' && i + 1 < len && rhs[i + 1] == ' ') {
			cur += " ";
			i++;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!cur.is_empty()) {
				deps.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		deps.push_back(cur);
	}
	if (deps.is_empty()) {
		return false;
	}
	for (int i = 0; i < deps.size(); i++) {
		const String& dep = deps[i];
		if (dep.ends_with(".gch")) {
			continue;
		}
		uint64_t dep_mt = _file_mtime_ns(dep);
		if (dep_mt == 0 || dep_mt > p_obj_mtime_ns) {
			return false;
		}
	}
	return true;
}

bool _host_supports_cpp_builds()
{
#if defined(WEB_ENABLED) || defined(ANDROID_ENABLED) || defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return false;
#else
	return true;
#endif
}

const char* _primary_game_module_relpath()
{
#if defined(WINDOWS_ENABLED)
	return "bin/game.dll";
#elif defined(MACOS_ENABLED)
	return "bin/libgame.dylib";
#elif defined(WEB_ENABLED)
	return "bin/libgame.wasm";
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return "Frameworks/libgame.framework";
#else
	return "bin/libgame.so";
#endif
}

const char* _primary_build_script_name()
{
#if defined(WINDOWS_ENABLED)
	return "build_game.bat";
#else
	return "build_game.sh";
#endif
}

String _voltaire_sdk_cache_base_dir(const String& p_fallback_dir)
{
	const char* env_keys[] = { "TMPDIR", "TEMP", "TMP" };
	for (size_t i = 0; i < sizeof(env_keys) / sizeof(env_keys[0]); i++) {
		String v = OS::get_environment(env_keys[i]).strip_edges();
		if (!v.is_empty() && DirAccess::dir_exists_absolute(v)) {
			return v.simplify_path();
		}
	}
	String cp = OS::get_cache_path().strip_edges();
	if (!cp.is_empty() && DirAccess::dir_exists_absolute(cp)) {
		return cp.simplify_path();
	}
#if defined(UNIX_ENABLED)
	if (DirAccess::dir_exists_absolute("/tmp")) {
		return "/tmp";
	}
#endif
	return p_fallback_dir;
}
} // namespace

namespace GameModule
{
bool build_project(const String& p_project_dir, const String& p_project_name)
{
	if (!_host_supports_cpp_builds()) {
		OS::printerr("GameModule::build_project: On-device C++ compilation is not available on this platform.\n");
		return false;
	}
	String base_cwd = s_initial_launch_cwd.is_empty() ? OS::get_cwd() : s_initial_launch_cwd;
	String target_dir = p_project_dir.strip_edges();
	if (target_dir.is_empty()) {
		target_dir = base_cwd;
	} else if (target_dir.is_relative_path()) {
		target_dir = base_cwd.path_join(target_dir);
	}
	String clean_dir = target_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		OS::printerr("GameModule::build_project: Project directory does not exist: %s\n",
			clean_dir.utf8().get_data());
		return false;
	}

	String vltr_path = clean_dir.path_join("project.vltr");
	if (!FileAccess::exists(vltr_path)) {
		VoltaireProjectFile pf;
		String title = p_project_name.strip_edges();
		if (title.is_empty()) {
			title = clean_dir.get_file();
		}
		vltr_project_init(&pf, title.utf8().get_data(), "res://main.vscn");
		pf.header.flags |= PROJECT_FLAG_USE_3D;
		Ref<FileAccess> vfa = FileAccess::open(vltr_path, FileAccess::WRITE);
		if (vfa.is_valid()) {
			vfa->store_buffer(reinterpret_cast<const uint8_t*>(&pf), sizeof(VoltaireProjectFile));
			vfa->close();
			OS::print("Wrote %s\n", vltr_path.utf8().get_data());
		}
	}

	Vector<String> sources;
	_collect_game_cpp_sources_dir(clean_dir, false, sources);
	_collect_game_cpp_sources_dir(clean_dir.path_join("src"), true, sources);
	if (sources.is_empty()) {
		OS::print("No C++ sources (e.g. game.cpp) found in %s; nothing to compile yet.\n",
			clean_dir.utf8().get_data());
		return true;
	}

	String engine_root = _detect_voltaire_engine_root();
	if (engine_root.is_empty()) {
		OS::printerr("GameModule::build_project: Could not locate Voltaire engine root. Set VOLTAIRE_ROOT.\n");
		return false;
	}

	String raw_cxxflags;
	String ninja_cxx;
	String ninja_path = engine_root.path_join("build/voltaire.ninja");
	if (FileAccess::exists(ninja_path)) {
		Ref<FileAccess> nfa = FileAccess::open(ninja_path, FileAccess::READ);
		if (nfa.is_valid()) {
			while (!nfa->eof_reached()) {
				String ln = nfa->get_line().strip_edges();
				if (raw_cxxflags.is_empty() &&
					(ln.begins_with("cxxflags_voltaire_editor_") ||
						ln.begins_with("cxxflags_voltaire_debug_") ||
						ln.begins_with("cxxflags_voltaire_template_debug_"))) {
					int eq = ln.find("=");
					if (eq >= 0) {
						raw_cxxflags = ln.substr(eq + 1).strip_edges();
					}
				} else if (ninja_cxx.is_empty() && ln.begins_with("command = ") &&
						   (ln.contains("$cxxflags ") || ln.contains("$cxxflags_voltaire_"))) {
					String cmd_rhs = ln.substr(10).strip_edges();
					int sp = cmd_rhs.find(" ");
					if (sp > 0) {
						String cand_cc = cmd_rhs.substr(0, sp).strip_edges();
						if (!cand_cc.begins_with("$")) {
							ninja_cxx = cand_cc;
						}
					}
				}
				if (!raw_cxxflags.is_empty() && !ninja_cxx.is_empty()) {
					break;
				}
			}
		}
	}

	String cxx_bin = OS::get_environment("VOLTAIRE_CXX").strip_edges();
	if (cxx_bin.is_empty() && !ninja_cxx.is_empty()) {
		cxx_bin = ninja_cxx;
	}
	if (cxx_bin.is_empty()) {
		cxx_bin = OS::get_environment("CXX").strip_edges();
	}

	bool use_msvc_cl = false;
#if defined(WINDOWS_ENABLED)
	{
		String low_cc = cxx_bin.to_lower();
		if (low_cc == "cl" || low_cc == "cl.exe" || low_cc.ends_with("/cl.exe") ||
			low_cc.ends_with("\\cl.exe") || (cxx_bin.is_empty() && raw_cxxflags.begins_with("/"))) {
			use_msvc_cl = true;
		}
	}
#endif
	if (cxx_bin.is_empty()) {
		if (use_msvc_cl) {
			cxx_bin = "cl";
		} else {
#if defined(MACOS_ENABLED)
			cxx_bin = "clang++";
#else
			cxx_bin = "g++";
#endif
		}
	}
#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED)
	if (cxx_bin == "g++") {
		List<String> ver_args;
		ver_args.push_back("--version");
		String ver_out;
		int vrc = 0;
		if (OS::execute("g++", ver_args, &ver_out, &vrc, false) != OK || vrc != 0) {
			cxx_bin = "clang++";
		}
	}
#endif
	const bool is_clang = !use_msvc_cl && cxx_bin.to_lower().contains("clang");

	Vector<String> sdk_flags;
	if (!raw_cxxflags.is_empty()) {
		Vector<String> parsed_tokens;
		_split_ninja_shell_flags(raw_cxxflags, parsed_tokens);
		for (int i = 0; i < parsed_tokens.size(); i++) {
			const String& tok = parsed_tokens[i];
			if (use_msvc_cl) {
				if (tok.begins_with("/I") || tok.begins_with("-I") || tok == "/Zi" ||
					tok == "/Z7" || tok.begins_with("/Fd")) {
					continue;
				}
			} else {
				if (tok.begins_with("-I") || tok == "-g" || tok == "-gdwarf-4" || tok == "-g2") {
					continue;
				}
			}
			sdk_flags.push_back(tok);
		}
	} else if (use_msvc_cl) {
		sdk_flags.push_back("/nologo");
		sdk_flags.push_back("/std:c++17");
		sdk_flags.push_back("/O2");
		sdk_flags.push_back("/w");
		sdk_flags.push_back("/EHsc-");
		sdk_flags.push_back("/GR");
		sdk_flags.push_back("/MD");
		sdk_flags.push_back("/DVOLTAIRE_BUILD");
		sdk_flags.push_back("/DNDEBUG");
		sdk_flags.push_back("/DTHREADS_ENABLED");
		sdk_flags.push_back("/DTOOLS_ENABLED");
		sdk_flags.push_back("/DDEBUG_ENABLED");
		sdk_flags.push_back("/DWINDOWS_ENABLED");
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("/DREAL_T_IS_DOUBLE");
#endif
	} else {
		sdk_flags.push_back("-std=gnu++17");
		sdk_flags.push_back("-O2");
		sdk_flags.push_back("-w");
		sdk_flags.push_back("-fno-exceptions");
		sdk_flags.push_back("-DVOLTAIRE_BUILD");
		sdk_flags.push_back("-DNDEBUG");
		sdk_flags.push_back("-DTHREADS_ENABLED");
		sdk_flags.push_back("-DTOOLS_ENABLED");
		sdk_flags.push_back("-DDEBUG_ENABLED");
#if defined(MACOS_ENABLED)
		sdk_flags.push_back("-DMACOS_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-DWINDOWS_ENABLED");
#else
		sdk_flags.push_back("-DLINUXBSD_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#endif
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("-DREAL_T_IS_DOUBLE");
#endif
	}

	if (use_msvc_cl) {
		sdk_flags.push_back("/DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("/I" + engine_root);
		sdk_flags.push_back("/I" + engine_root.path_join("platform/windows"));
	} else {
		sdk_flags.push_back("-g0");
#if !defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-fPIC");
#endif
#if defined(MACOS_ENABLED)
		if (!sdk_flags.has("-arch")) {
#if defined(__aarch64__) || defined(_M_ARM64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("x86_64");
#endif
		}
#endif
		sdk_flags.push_back("-DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("-I" + engine_root);
#if defined(LINUXBSD_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/linuxbsd"));
#elif defined(MACOS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/macos"));
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/windows"));
#endif
	}

	uint64_t h = 14695981039346656037ULL;
	h = _fnv1a_mix_str(h, cxx_bin);
	for (int i = 0; i < sdk_flags.size(); i++) {
		h = _fnv1a_mix_str(h, sdk_flags[i]);
	}
	static const char* const k_sdk_headers[] = {
		"core/voltaire_game.h",
		"core/typedefs.h",
		"core/os/memory.h",
		"core/os/os.h",
		"core/io/file_access.h",
		"core/io/ip.h",
		"core/io/net_socket.h",
		"core/math/vector2.h",
		"core/string/ustring.h",
		"servers/display/display_server.h",
		"servers/rendering/rendering_materials_rd.h",
		"servers/rendering/rendering_backends.h",
		"scene/main/scene_tree.h",
		"scene/main/scene_nodes_3d_gui.h",
	};
	for (size_t i = 0; i < sizeof(k_sdk_headers) / sizeof(k_sdk_headers[0]); i++) {
		String hp = engine_root.path_join(k_sdk_headers[i]);
		uint64_t mt = _file_mtime_ns(hp);
		h = _fnv1a_mix_str(h, k_sdk_headers[i]);
		h = _fnv1a_mix_u64(h, mt);
	}
	String sdk_hash_hex = String::num_uint64(h, 16);

	String out_dir = clean_dir.path_join("bin");
	String obj_dir = out_dir.path_join(".obj_" + sdk_hash_hex);
	DirAccess::make_dir_recursive_absolute(obj_dir);

	String sdk_src_hdr = engine_root.path_join("core/voltaire_game.h");
	String cache_base = _voltaire_sdk_cache_base_dir(out_dir);
	String pch_dir = cache_base.path_join("voltaire_game_sdk_" + sdk_hash_hex);
	String pch_hdr = pch_dir.path_join("core/voltaire_game.h");
	String pch_gch = pch_hdr + (is_clang ? ".pch" : ".gch");
	bool has_pch = !use_msvc_cl && FileAccess::exists(pch_gch);
	if (!use_msvc_cl && !has_pch && FileAccess::exists(sdk_src_hdr)) {
		DirAccess::make_dir_recursive_absolute(pch_dir.path_join("core"));
		String hdr_contents = FileAccess::get_file_as_string(sdk_src_hdr);
		{
			Ref<FileAccess> pfa = FileAccess::open(pch_hdr, FileAccess::WRITE);
			if (pfa.is_valid()) {
				pfa->store_string(hdr_contents);
				pfa->close();
			}
		}
		OS::print("Caching Voltaire Game SDK precompiled header (%s) ...\n",
			sdk_hash_hex.utf8().get_data());
		String tmp_gch = pch_gch + ".tmp_" + itos(OS::get_process_id());
		List<String> pch_args;
		pch_args.push_back("-x");
		pch_args.push_back("c++-header");
		for (int i = 0; i < sdk_flags.size(); i++) {
			pch_args.push_back(sdk_flags[i]);
		}
		pch_args.push_back(pch_hdr);
		pch_args.push_back("-o");
		pch_args.push_back(tmp_gch);
		String pipe_out;
		int rc = 0;
		Error err = OS::execute(cxx_bin, pch_args, &pipe_out, &rc, true);
		if (err == OK && rc == 0 && FileAccess::exists(tmp_gch)) {
#if defined(WINDOWS_ENABLED)
			std::remove(pch_gch.utf8().get_data());
#endif
			if (std::rename(tmp_gch.utf8().get_data(), pch_gch.utf8().get_data()) == 0) {
				has_pch = true;
			} else {
				std::remove(tmp_gch.utf8().get_data());
				has_pch = FileAccess::exists(pch_gch);
			}
		} else {
			std::remove(tmp_gch.utf8().get_data());
			if (!pipe_out.is_empty()) {
				OS::printerr("%s\n", pipe_out.utf8().get_data());
			}
		}
	}

#if defined(WINDOWS_ENABLED)
	String out_so = out_dir.path_join("game.dll");
#elif defined(MACOS_ENABLED)
	String out_so = out_dir.path_join("libgame.dylib");
#else
	String out_so = out_dir.path_join("libgame.so");
#endif
	uint64_t pch_mtime = has_pch ? _file_mtime_ns(pch_gch) : 0;
	const char* obj_ext = use_msvc_cl ? ".obj" : ".o";

	Vector<String> obj_paths;
	Vector<int> dirty_indices;
	uint64_t max_obj_mtime = 0;
	String norm_clean = clean_dir.replace("\\", "/");
	for (int i = 0; i < sources.size(); i++) {
		const String& src = sources[i];
		String norm_src = src.replace("\\", "/");
		String rel = norm_src.begins_with(norm_clean + "/")
						 ? norm_src.substr(norm_clean.length() + 1)
						 : norm_src.get_file();
		String safe_name = rel.replace("/", "__").replace("\\", "__") + obj_ext;
		String obj_path = obj_dir.path_join(safe_name);
		String dep_path = obj_path + ".d";
		obj_paths.push_back(obj_path);

		bool up_to_date = false;
		uint64_t obj_mt = _file_mtime_ns(obj_path);
		if (obj_mt > 0) {
			uint64_t src_mt = _file_mtime_ns(src);
			if (obj_mt >= src_mt && (pch_mtime == 0 || obj_mt >= pch_mtime) &&
				(use_msvc_cl || _depfile_inputs_up_to_date(dep_path, obj_mt))) {
				up_to_date = true;
				if (obj_mt > max_obj_mtime) {
					max_obj_mtime = obj_mt;
				}
			}
		}
		if (!up_to_date) {
			dirty_indices.push_back(i);
		}
	}

	uint64_t out_so_mt = _file_mtime_ns(out_so);
	if (dirty_indices.is_empty() && out_so_mt > 0 && out_so_mt >= max_obj_mtime) {
		OS::print("Up to date: %s\n", out_so.utf8().get_data());
		return true;
	}

	OS::print("Building %s (%d/%d source file(s) changed) ...\n",
		out_so.utf8().get_data(), dirty_indices.size(), sources.size());

	for (int d = 0; d < dirty_indices.size(); d++) {
		int idx = dirty_indices[d];
		const String& src = sources[idx];
		const String& obj_path = obj_paths[idx];
		String dep_path = obj_path + ".d";

		List<String> c_args;
		if (use_msvc_cl) {
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("/I" + clean_dir);
			c_args.push_back("/c");
			c_args.push_back(src);
			c_args.push_back("/Fo" + obj_path);
		} else {
			if (has_pch) {
				if (is_clang) {
					c_args.push_back("-include-pch");
					c_args.push_back(pch_gch);
				} else {
					c_args.push_back("-I" + pch_dir);
					c_args.push_back("-include");
					c_args.push_back("core/voltaire_game.h");
				}
			}
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("-I" + clean_dir);
			c_args.push_back("-MMD");
			c_args.push_back("-MF");
			c_args.push_back(dep_path);
			c_args.push_back("-c");
			c_args.push_back(src);
			c_args.push_back("-o");
			c_args.push_back(obj_path);
		}

		String pipe_out;
		int rc = 0;
		Error err = OS::execute(cxx_bin, c_args, &pipe_out, &rc, true);
		if (!pipe_out.strip_edges().is_empty()) {
			OS::printerr("%s\n", pipe_out.utf8().get_data());
		}
		if (err != OK || rc != 0) {
			std::remove(obj_path.utf8().get_data());
			return false;
		}
	}

	String tmp_so = out_so + ".tmp_" + itos(OS::get_process_id());
	List<String> link_args;
	if (use_msvc_cl) {
		link_args.push_back("/nologo");
		link_args.push_back("/LD");
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
		String implib = OS::get_executable_path().get_base_dir().path_join("voltaire.lib");
		if (FileAccess::exists(implib)) {
			link_args.push_back(implib);
		}
		link_args.push_back("/Fe" + tmp_so);
	} else {
#if defined(MACOS_ENABLED)
		link_args.push_back("-dynamiclib");
		link_args.push_back("-Wl,-undefined,dynamic_lookup");
#if defined(__aarch64__) || defined(_M_ARM64)
		link_args.push_back("-arch");
		link_args.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
		link_args.push_back("-arch");
		link_args.push_back("x86_64");
#endif
#elif defined(WINDOWS_ENABLED)
		link_args.push_back("-shared");
#else
		link_args.push_back("-shared");
		link_args.push_back("-fPIC");
#endif
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
#if defined(WINDOWS_ENABLED)
		String mingw_implib =
			OS::get_executable_path().get_base_dir().path_join("libvoltaire.dll.a");
		if (FileAccess::exists(mingw_implib)) {
			link_args.push_back(mingw_implib);
		}
#endif
		link_args.push_back("-o");
		link_args.push_back(tmp_so);
	}

	String link_out;
	int link_rc = 0;
	Error link_err = OS::execute(cxx_bin, link_args, &link_out, &link_rc, true);
	if (!link_out.strip_edges().is_empty()) {
		OS::printerr("%s\n", link_out.utf8().get_data());
	}
	if (link_err != OK || link_rc != 0 || !FileAccess::exists(tmp_so)) {
		std::remove(tmp_so.utf8().get_data());
		return false;
	}
#if defined(WINDOWS_ENABLED)
	std::remove(out_so.utf8().get_data());
#endif
	if (std::rename(tmp_so.utf8().get_data(), out_so.utf8().get_data()) != 0) {
		std::remove(tmp_so.utf8().get_data());
		OS::printerr("GameModule::build_project: Failed to move %s into place.\n",
			out_so.utf8().get_data());
		return false;
	}

	OS::print("Built %s\n", out_so.utf8().get_data());
	return true;
}
} // namespace GameModule

#ifdef TOOLS_ENABLED

#include "servers/display/display_server.h"

namespace
{
bool _project_3d(
	const Vector3& p_pt, float p_yaw, float p_pitch, const Rect2& p_vp, Point2& r_screen)
{
	const float cy = Math::cos(p_yaw);
	const float sy = Math::sin(p_yaw);
	const float cp = Math::cos(p_pitch);
	const float sp = Math::sin(p_pitch);

	// Orbit around origin at distance 9.0
	float x1 = p_pt.x * cy - p_pt.z * sy;
	float z1 = p_pt.x * sy + p_pt.z * cy;
	float y2 = p_pt.y * cp - z1 * sp;
	float z2 = p_pt.y * sp + z1 * cp + 9.0f;

	if (z2 <= 0.4f) {
		return false;
	}
	const float fov_scale = MIN(p_vp.size.x, p_vp.size.y) * 0.85f;
	r_screen.x = p_vp.position.x + p_vp.size.x * 0.5f + (x1 / z2) * fov_scale;
	r_screen.y = p_vp.position.y + p_vp.size.y * 0.5f - (y2 / z2) * fov_scale;
	return true;
}

bool _ensure_project_build_script(const String& p_project_dir, const String& p_project_name = String())
{
	(void)p_project_name;
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		return false;
	}

	String raw_root = _detect_voltaire_engine_root();
	String sh_root = raw_root.replace("\\", "/").replace("\"", "\\\"");
	String bat_root = raw_root.replace("/", "\\").replace("\"", "");
	bool wrote_any = false;

	String sh_path = clean_dir.path_join("build_game.sh");
	bool write_sh = !FileAccess::exists(sh_path);
	if (!write_sh) {
		String existing = FileAccess::get_file_as_string(sh_path);
		if (existing.contains("on a single low-priority CPU core.") || existing.contains("python3 - ")) {
			write_sh = true;
		}
	}
	if (write_sh) {
		Ref<FileAccess> fa = FileAccess::open(sh_path, FileAccess::WRITE);
		if (fa.is_valid()) {
			String sh_txt =
				"#!/bin/sh\n"
				"# Compiles C++ game module sources in this Voltaire project (Linux, macOS, *BSD & MSYS2).\n"
				"# Delegates to Voltaire's built-in incremental + precompiled-SDK builder (--build-game).\n"
				"set -eu\n\n"
				"SCRIPT_DIR=\"$(CDPATH= cd -- \"$(dirname -- \"$0\")\" && pwd)\"\n"
				"DEFAULT_VOLTAIRE_ROOT=\"" + sh_root + "\"\n"
				"ROOT_DIR=\"${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}\"\n"
				"if [ -z \"${ROOT_DIR}\" ] || [ ! -d \"${ROOT_DIR}\" ]; then\n"
				"    ROOT_DIR=\"$(CDPATH= cd -- \"${SCRIPT_DIR}/../..\" && pwd)\"\n"
				"fi\n\n"
				"for CAND in \"${VOLTAIRE_BIN:-}\" \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire.exe \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/Voltaire.app/Contents/MacOS/* \\\n"
				"    \"${ROOT_DIR}\"/bin/*/debug/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/template_debug/voltaire; do\n"
				"    if [ -n \"${CAND}\" ] && [ -f \"${CAND}\" ] && [ -x \"${CAND}\" ]; then\n"
				"        if grep -aq -- \"--build-game\" \"${CAND}\" 2>/dev/null || strings \"${CAND}\" 2>/dev/null | grep -q -- \"--build-game\"; then\n"
				"            VOLTAIRE_ROOT=\"${ROOT_DIR}\" exec \"${CAND}\" --build-game \"${SCRIPT_DIR}\"\n"
				"        fi\n"
				"    fi\n"
				"done\n\n"
				"mkdir -p \"${SCRIPT_DIR}/bin\"\n"
				"UNAME_S=\"$(uname -s 2>/dev/null || echo Linux)\"\n"
				"case \"${UNAME_S}\" in\n"
				"    Darwin*)\n"
				"        CXX_BIN=\"${CXX:-clang++}\"; PLAT_DEF=\"-DMACOS_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/macos\"; SHARED_FLAGS=\"-dynamiclib -Wl,-undefined,dynamic_lookup -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.dylib\" ;;\n"
				"    MINGW*|MSYS*|CYGWIN*)\n"
				"        CXX_BIN=\"${CXX:-g++}\"; PLAT_DEF=\"-DWINDOWS_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/windows\"; SHARED_FLAGS=\"-shared\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/game.dll\" ;;\n"
				"    *)\n"
				"        if [ -n \"${CXX:-}\" ]; then CXX_BIN=\"${CXX}\"; elif command -v g++ >/dev/null 2>&1; then CXX_BIN=\"g++\"; else CXX_BIN=\"clang++\"; fi\n"
				"        PLAT_DEF=\"-DLINUXBSD_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/linuxbsd\"; SHARED_FLAGS=\"-shared -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.so\" ;;\n"
				"esac\n"
				"set --\n"
				"for SRC in \"${SCRIPT_DIR}\"/*.cpp \"${SCRIPT_DIR}\"/src/*.cpp \"${SCRIPT_DIR}\"/src/*/*.cpp; do\n"
				"    [ -f \"${SRC}\" ] && set -- \"$@\" \"${SRC}\"\n"
				"done\n"
				"[ \"$#\" -eq 0 ] && { echo \"No C++ sources found in ${SCRIPT_DIR}.\"; exit 0; }\n"
				"\"${CXX_BIN}\" -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED \\\n"
				"    -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE ${PLAT_DEF} -I\"${ROOT_DIR}\" ${PLAT_INC} -I\"${SCRIPT_DIR}\" \\\n"
				"    ${SHARED_FLAGS} \"$@\" -o \"${OUT_LIB}\"\n"
				"echo \"Built ${OUT_LIB}\"\n";
			fa->store_string(sh_txt);
			fa->close();
#if defined(UNIX_ENABLED)
			FileAccess::set_unix_permissions(sh_path, 0755);
#endif
			wrote_any = true;
		}
	}

	String bat_path = clean_dir.path_join("build_game.bat");
	if (!FileAccess::exists(bat_path)) {
		Ref<FileAccess> bfa = FileAccess::open(bat_path, FileAccess::WRITE);
		if (bfa.is_valid()) {
			String bat_txt =
				"@echo off\r\n"
				"setlocal EnableExtensions EnableDelayedExpansion\r\n"
				"if \"%~1\"==\"--editor-bg\" (\r\n"
				"    set \"VOLTAIRE_BIN=%~2\"\r\n"
				"    call \"%~f0\" > \"%~3\" 2>&1\r\n"
				"    > \"%~4\" echo !ERRORLEVEL!\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"set \"SCRIPT_DIR=%~dp0\"\r\n"
				"if \"%SCRIPT_DIR:~-1%\"==\"\\\" set \"SCRIPT_DIR=%SCRIPT_DIR:~0,-1%\"\r\n"
				"set \"DEFAULT_VOLTAIRE_ROOT=" + bat_root + "\"\r\n"
				"if defined VOLTAIRE_ROOT (set \"ROOT_DIR=%VOLTAIRE_ROOT%\") else (set \"ROOT_DIR=%DEFAULT_VOLTAIRE_ROOT%\")\r\n"
				"if not exist \"%ROOT_DIR%\\core\\voltaire_game.h\" for %%I in (\"%SCRIPT_DIR%\\..\\..\") do set \"ROOT_DIR=%%~fI\"\r\n"
				"if defined VOLTAIRE_BIN if exist \"%VOLTAIRE_BIN%\" (\r\n"
				"    \"%VOLTAIRE_BIN%\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"for %%A in (x86_64 arm64 x86_32 arm32) do for %%C in (editor debug template_debug) do for %%E in (voltaire.console.exe voltaire.exe) do (\r\n"
				"    if exist \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" (\r\n"
				"        \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"        exit /b !ERRORLEVEL!\r\n"
				"    )\r\n"
				")\r\n"
				"if not exist \"%SCRIPT_DIR%\\bin\" mkdir \"%SCRIPT_DIR%\\bin\"\r\n"
				"set \"SRCS=\"\r\n"
				"for %%F in (\"%SCRIPT_DIR%\\*.cpp\") do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if exist \"%SCRIPT_DIR%\\src\" for /r \"%SCRIPT_DIR%\\src\" %%F in (*.cpp) do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if \"!SRCS!\"==\"\" (echo No C++ sources found in %SCRIPT_DIR%. & exit /b 0)\r\n"
				"where g++ >nul 2>&1 && (g++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where clang++ >nul 2>&1 && (clang++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where cl >nul 2>&1 && (cl /nologo /std:c++17 /O2 /w /EHsc- /GR /MD /DNDEBUG /DTOOLS_ENABLED /DDEBUG_ENABLED /DVOLTAIRE_BUILD /DVOLTAIRE_GAME_MODULE /DWINDOWS_ENABLED /I\"%ROOT_DIR%\" /I\"%ROOT_DIR%\\platform\\windows\" /I\"%SCRIPT_DIR%\" /LD !SRCS! /Fe:\"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"echo Error: Could not find voltaire.exe or a C++ compiler (g++, clang++, or cl.exe).\r\n"
				"exit /b 1\r\n";
			bfa->store_string(bat_txt);
			bfa->close();
			wrote_any = true;
		}
	}
	return wrote_any;
}

bool _project_has_cpp_sources(const String& p_clean_dir)
{
	if (FileAccess::exists(p_clean_dir.path_join("game.cpp"))) {
		return true;
	}
	const String dirs_to_check[2] = { p_clean_dir, p_clean_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs_to_check[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs_to_check[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String item = da->get_next();
		while (!item.is_empty()) {
			if (!da->current_is_dir() && item.to_lower().ends_with(".cpp")) {
				da->list_dir_end();
				return true;
			}
			item = da->get_next();
		}
		da->list_dir_end();
	}
	return false;
}

bool _ensure_project_starter_game_source(const String& p_project_dir, const String& p_project_name = String())
{
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir) ||
		!FileAccess::exists(clean_dir.path_join("project.vltr"))) {
		return false;
	}
	if (_project_has_cpp_sources(clean_dir)) {
		return false;
	}

	String game_cpp_path = clean_dir.path_join("game.cpp");
	Ref<FileAccess> fa = FileAccess::open(game_cpp_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}

	String proj_title = p_project_name.strip_edges();
	if (proj_title.is_empty()) {
		proj_title = UIDraw::read_project_name(clean_dir);
	}
	if (proj_title.is_empty()) {
		proj_title = clean_dir.get_file();
	}
	String escaped_title = proj_title.replace("\\", "\\\\").replace("\"", "\\\"");

	String content =
		"// " + proj_title + " - Voltaire Engine C++ Game Module (2D + 3D Starter)\n"
		"// Compile with: ./build_game.sh (Linux/macOS/BSD) or build_game.bat (Windows)\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Public Game SDK Header (Core, Display, Audio, Physics & SceneTree)\n"
		"// ===========================================================================\n"
		"#include \"core/voltaire_game.h\"\n"
		"\n"
		"// ===========================================================================\n"
		"// Starter Sample: 3D Third-Person Cube + 2D Canvas Node & HUD\n"
		"// ===========================================================================\n"
		"namespace {\n"
		"\n"
		"constexpr float ARENA_W = 1152.0f;\n"
		"constexpr float ARENA_H = 648.0f;\n"
		"constexpr float FLOOR_HALF_EXTENT = 6.5f;\n"
		"constexpr float CUBE_REST_Y = 0.5f;\n"
		"\n"
		"double g_elapsed = 0.0;\n"
		"\n"
		"// 3D scene nodes & third-person controller state\n"
		"Node3D* g_world_3d = nullptr;\n"
		"MeshInstance3D* g_cube_3d = nullptr;\n"
		"Camera3D* g_camera_3d = nullptr;\n"
		"float g_cam_yaw = 0.0f;\n"
		"float g_cube_vel_y = 0.0f;\n"
		"\n"
		"// 2D canvas nodes\n"
		"Node2D* g_player_2d = nullptr;\n"
		"Node2D* g_hud_2d = nullptr;\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 3D Example: Third-person cube movement (WASD), camera orbit (Q/E) & hop (Space)\n"
		"// ---------------------------------------------------------------------------\n"
		"void on_cube_3d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode3D* self = static_cast<Node3D*>(p_node);\n"
		"\tconst float dt = static_cast<float>(CLAMP(p_delta, 0.0, 0.05));\n"
		"\n"
		"\tVector3 move_input;\n"
		"\tbool want_jump = false;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::Q)) {\n"
		"\t\t\tg_cam_yaw += 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::E)) {\n"
		"\t\t\tg_cam_yaw -= 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tconst Vector3 forward(-std::sin(g_cam_yaw), 0.0f, -std::cos(g_cam_yaw));\n"
		"\t\tconst Vector3 right(std::cos(g_cam_yaw), 0.0f, -std::sin(g_cam_yaw));\n"
		"\t\tif (Input::is_key_pressed(Key::W)) {\n"
		"\t\t\tmove_input += forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::S)) {\n"
		"\t\t\tmove_input -= forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::A)) {\n"
		"\t\t\tmove_input -= right;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::D)) {\n"
		"\t\t\tmove_input += right;\n"
		"\t\t}\n"
		"\t\twant_jump = Input::is_key_pressed(Key::SPACE);\n"
		"\t}\n"
		"\n"
		"\tVector3 pos = self->get_position();\n"
		"\tif (move_input.length_squared() > 0.0001f) {\n"
		"\t\tmove_input = move_input.normalized();\n"
		"\t\tpos += move_input * (5.5f * dt);\n"
		"\t\tpos.x = CLAMP(pos.x, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tpos.z = CLAMP(pos.z, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tconst float facing_yaw = std::atan2(-move_input.x, -move_input.z);\n"
		"\t\tself->set_rotation(Vector3(0.0f, facing_yaw, 0.0f));\n"
		"\t}\n"
		"\n"
		"\tif (pos.y <= CUBE_REST_Y + 0.001f && want_jump) {\n"
		"\t\tg_cube_vel_y = 5.8f;\n"
		"\t}\n"
		"\tg_cube_vel_y -= 16.5f * dt;\n"
		"\tpos.y += g_cube_vel_y * dt;\n"
		"\tif (pos.y < CUBE_REST_Y) {\n"
		"\t\tpos.y = CUBE_REST_Y;\n"
		"\t\tg_cube_vel_y = 0.0f;\n"
		"\t}\n"
		"\tself->set_position(pos);\n"
		"\n"
		"\tif (g_camera_3d && g_camera_3d->is_inside_tree()) {\n"
		"\t\tconst Vector3 cam_offset(std::sin(g_cam_yaw) * 6.0f, 3.4f, std::cos(g_cam_yaw) * 6.0f);\n"
		"\t\tconst Vector3 desired_cam = pos + cam_offset;\n"
		"\t\tconst float follow = 1.0f - std::exp(-10.0f * dt);\n"
		"\t\tconst Vector3 cam_pos = g_camera_3d->get_position().lerp(desired_cam, follow);\n"
		"\t\tg_camera_3d->look_at_from_position(cam_pos, pos + Vector3(0.0f, 0.35f, 0.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 2D Example: Custom-drawn Node2D moved with Arrow keys + 2D HUD overlay\n"
		"// ---------------------------------------------------------------------------\n"
		"void draw_player_2d(CanvasItem* p_item) {\n"
		"\tfloat pulse = 24.0f + 3.0f * std::sin(static_cast<float>(g_elapsed * 5.0));\n"
		"\tp_item->draw_circle(Point2(), pulse, Color(0.18f, 0.82f, 0.98f, 0.22f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-16.0f, -16.0f), Size2(32.0f, 32.0f)), Color(0.20f, 0.85f, 0.98f, 1.0f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-6.0f, -6.0f), Size2(12.0f, 12.0f)), Color(0.95f, 0.98f, 1.0f, 1.0f));\n"
		"}\n"
		"\n"
		"void on_player_2d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode2D* self = static_cast<Node2D*>(p_node);\n"
		"\tVector2 dir;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::LEFT)) {\n"
		"\t\t\tdir.x -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::RIGHT)) {\n"
		"\t\t\tdir.x += 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::UP)) {\n"
		"\t\t\tdir.y -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::DOWN)) {\n"
		"\t\t\tdir.y += 1.0f;\n"
		"\t\t}\n"
		"\t}\n"
		"\tif (dir.length_squared() > 0.0f) {\n"
		"\t\tdir = dir.normalized();\n"
		"\t}\n"
		"\tconst float speed = 360.0f;\n"
		"\tPoint2 pos = self->get_position() + dir * (speed * static_cast<float>(p_delta));\n"
		"\tpos.x = CLAMP(pos.x, 28.0f, ARENA_W - 28.0f);\n"
		"\tpos.y = CLAMP(pos.y, 72.0f, ARENA_H - 28.0f);\n"
		"\tself->set_position(pos);\n"
		"\tself->queue_redraw();\n"
		"}\n"
		"\n"
		"void on_game_input(Node* p_node, const InputEvent& p_event, void* p_ud) {\n"
		"\t(void)p_node;\n"
		"\t(void)p_ud;\n"
		"\tif (p_event.type == InputEventType::KEY && p_event.pressed && !p_event.key.echo &&\n"
		"\t\tp_event.key.keycode == Key::ESCAPE) {\n"
		"\t\tSceneTree::quit();\n"
		"\t}\n"
		"}\n"
		"\n"
		"void draw_hud_2d(CanvasItem* p_item) {\n"
		"\tp_item->draw_rect(Rect2(Point2(16.0f, 12.0f), Size2(ARENA_W - 32.0f, 38.0f)),\n"
		"\t\tColor(0.06f, 0.09f, 0.16f, 0.86f));\n"
		"\tRef<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();\n"
		"\tif (font.is_valid()) {\n"
		"\t\tp_item->draw_string(font.ptr(), Point2(28.0f, 36.0f),\n"
		"\t\t\tString::utf8(\"" + escaped_title + "  |  WASD + Space + Q/E: 3D Cube & Cam   Arrows: 2D Node   ESC: Quit\"),\n"
		"\t\t\tHORIZONTAL_ALIGNMENT_LEFT, -1.0f, 15, Color(0.90f, 0.96f, 1.0f, 1.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"} // namespace\n"
		"// --- End Starter Sample ---\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Dynamic Game Module Entrypoints\n"
		"// ===========================================================================\n"
		"\n"
		"extern \"C\" void voltaire_game_init(Window* p_root) {\n"
		"\tg_elapsed = 0.0;\n"
		"\tg_cam_yaw = 0.0f;\n"
		"\tg_cube_vel_y = 0.0f;\n"
		"\tp_root->set_title(\"" + escaped_title + "\");\n"
		"\n"
		"\t// 1. 3D World (Environment, Directional Light, Floor, Player Cube & Third-Person Camera)\n"
		"\tg_world_3d = memnew(Node3D);\n"
		"\tg_world_3d->set_name(\"World3D\");\n"
		"\tp_root->add_child(g_world_3d);\n"
		"\n"
		"\tRef<Environment> env;\n"
		"\tenv.instantiate();\n"
		"\tenv->set_background(Environment::BG_COLOR);\n"
		"\tenv->set_bg_color(Color(0.08f, 0.11f, 0.17f, 1.0f));\n"
		"\tenv->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);\n"
		"\tenv->set_ambient_light_color(Color(0.60f, 0.68f, 0.84f, 1.0f));\n"
		"\tenv->set_ambient_light_energy(0.75f);\n"
		"\tWorldEnvironment* world_env = memnew(WorldEnvironment);\n"
		"\tworld_env->set_name(\"WorldEnvironment\");\n"
		"\tworld_env->set_environment(env);\n"
		"\tg_world_3d->add_child(world_env);\n"
		"\n"
		"\tLight3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));\n"
		"\tsun->set_name(\"SunLight3D\");\n"
		"\tsun->set_color(Color(1.0f, 0.96f, 0.90f, 1.0f));\n"
		"\tsun->set_param(Light3D::PARAM_ENERGY, 1.30f);\n"
		"\tsun->look_at_from_position(Vector3(8.0f, 14.0f, 10.0f), Vector3(0.0f, 0.0f, 0.0f));\n"
		"\tg_world_3d->add_child(sun);\n"
		"\n"
		"\tMeshInstance3D* floor_3d = memnew(MeshInstance3D);\n"
		"\tfloor_3d->set_name(\"Floor3D\");\n"
		"\tfloor_3d->set_position(Vector3(0.0f, -0.2f, 0.0f));\n"
		"\tRef<PrimitiveMesh> floor_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tfloor_mesh->set_size(Vector3(14.0f, 0.4f, 14.0f));\n"
		"\tfloor_3d->set_mesh(floor_mesh);\n"
		"\tRef<StandardMaterial3D> floor_mat;\n"
		"\tfloor_mat.instantiate();\n"
		"\tfloor_mat->set_albedo(Color(0.18f, 0.22f, 0.30f, 1.0f));\n"
		"\tfloor_mat->set_roughness(0.75f);\n"
		"\tfloor_3d->set_material_override(floor_mat);\n"
		"\tg_world_3d->add_child(floor_3d);\n"
		"\n"
		"\tg_cube_3d = memnew(MeshInstance3D);\n"
		"\tg_cube_3d->set_name(\"PlayerCube3D\");\n"
		"\tg_cube_3d->set_position(Vector3(0.0f, CUBE_REST_Y, 0.0f));\n"
		"\tRef<PrimitiveMesh> cube_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tcube_mesh->set_size(Vector3(1.0f, 1.0f, 1.0f));\n"
		"\tg_cube_3d->set_mesh(cube_mesh);\n"
		"\tRef<StandardMaterial3D> cube_mat;\n"
		"\tcube_mat.instantiate();\n"
		"\tcube_mat->set_albedo(Color(0.20f, 0.82f, 0.98f, 1.0f));\n"
		"\tcube_mat->set_roughness(0.32f);\n"
		"\tg_cube_3d->set_material_override(cube_mat);\n"
		"\tg_cube_3d->set_physics_process_callback(&on_cube_3d_physics, nullptr);\n"
		"\tg_world_3d->add_child(g_cube_3d);\n"
		"\n"
		"\tg_camera_3d = memnew(Camera3D);\n"
		"\tg_camera_3d->set_name(\"ThirdPersonCamera3D\");\n"
		"\tg_camera_3d->set_perspective(60.0f, 0.1f, 200.0f);\n"
		"\tg_camera_3d->look_at_from_position(Vector3(0.0f, 3.9f, 6.0f), Vector3(0.0f, 0.85f, 0.0f));\n"
		"\tg_camera_3d->make_current();\n"
		"\tg_world_3d->add_child(g_camera_3d);\n"
		"\n"
		"\t// 2. 2D Canvas Nodes (Interactive 2D Node + Top HUD Overlay)\n"
		"\tg_player_2d = memnew(Node2D);\n"
		"\tg_player_2d->set_name(\"Player2D\");\n"
		"\tg_player_2d->set_position(Point2(140.0f, 540.0f));\n"
		"\tg_player_2d->set_custom_draw_size(Size2(40.0f, 40.0f));\n"
		"\tg_player_2d->draw_callback = &draw_player_2d;\n"
		"\tg_player_2d->set_physics_process_callback(&on_player_2d_physics, nullptr);\n"
		"\tg_player_2d->set_input_callback(&on_game_input, nullptr);\n"
		"\tp_root->add_child(g_player_2d);\n"
		"\n"
		"\tg_hud_2d = memnew(Node2D);\n"
		"\tg_hud_2d->set_name(\"Hud2D\");\n"
		"\tg_hud_2d->set_z_index(10);\n"
		"\tg_hud_2d->draw_callback = &draw_hud_2d;\n"
		"\tp_root->add_child(g_hud_2d);\n"
		"\tg_hud_2d->queue_redraw();\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_process(double p_delta) {\n"
		"\tg_elapsed += p_delta;\n"
		"\tif (g_player_2d && g_player_2d->is_inside_tree()) {\n"
		"\t\tg_player_2d->queue_redraw();\n"
		"\t}\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_physics_process(double p_delta) {\n"
		"\t(void)p_delta;\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_shutdown() {\n"
		"\tg_world_3d = nullptr;\n"
		"\tg_cube_3d = nullptr;\n"
		"\tg_camera_3d = nullptr;\n"
		"\tg_player_2d = nullptr;\n"
		"\tg_hud_2d = nullptr;\n"
		"}\n";

	fa->store_string(content);
	fa->close();
	return true;
}

bool _start_project_build_process(const String& p_project_dir, const String& p_project_name,
	ProcessID* r_pid, String* r_log_path, String* r_error_msg)
{
	if (r_pid) {
		*r_pid = 0;
	}
	if (!_host_supports_cpp_builds()) {
		if (r_error_msg) {
			*r_error_msg = "On-device C++ compilation is not supported on this platform; prebuild the game module on desktop.";
		}
		return false;
	}
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		if (r_error_msg) {
			*r_error_msg = "Invalid project directory.";
		}
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		if (r_error_msg) {
			*r_error_msg = "Project directory does not exist: " + clean_dir;
		}
		return false;
	}

	_ensure_project_build_script(clean_dir, p_project_name);
	String script_name = _primary_build_script_name();
	String script_path = clean_dir.path_join(script_name);
	if (!FileAccess::exists(script_path)) {
		if (r_error_msg) {
			*r_error_msg = "Could not find or generate " + script_name + " in " + clean_dir;
		}
		return false;
	}

	String bin_dir = clean_dir.path_join("bin");
	DirAccess::make_dir_recursive_absolute(bin_dir);
	String log_path = bin_dir.path_join(".voltaire_build.log");
	String exit_path = log_path + ".exit";
	{
		Ref<FileAccess> log_fa = FileAccess::open(log_path, FileAccess::WRITE);
		if (log_fa.is_valid()) {
			log_fa->close();
		}
		if (FileAccess::exists(exit_path)) {
			Ref<DirAccess> da = DirAccess::open(bin_dir);
			if (da.is_valid()) {
				da->remove(exit_path.get_file());
			}
		}
	}

	List<String> args;
	ProcessID pid = 0;
#if defined(WINDOWS_ENABLED)
	String cmd_exe = OS::get_environment("ComSpec").strip_edges();
	if (cmd_exe.is_empty()) {
		cmd_exe = "cmd.exe";
	}
	args.push_back("/C");
	args.push_back(script_path);
	args.push_back("--editor-bg");
	args.push_back(OS::get_executable_path());
	args.push_back(log_path);
	args.push_back(exit_path);
	Error err = OS::create_process(cmd_exe, args, &pid, false);
#else
	args.push_back("-c");
	args.push_back("cd \"$1\" && VOLTAIRE_BIN=\"$5\" /bin/sh \"$2\" > \"$3\" 2>&1; rc=$?; printf '%d\\n' \"$rc\" > \"$4\"; exit \"$rc\"");
	args.push_back("voltaire_build");
	args.push_back(clean_dir);
	args.push_back(script_path);
	args.push_back(log_path);
	args.push_back(exit_path);
	args.push_back(OS::get_executable_path());
	Error err = OS::create_process("/bin/sh", args, &pid);
#endif
	if (err != OK || pid == 0) {
		if (r_error_msg) {
			*r_error_msg = "Failed to spawn build runner for " + script_name + ".";
		}
		return false;
	}

	if (r_pid) {
		*r_pid = pid;
	}
	if (r_log_path) {
		*r_log_path = log_path;
	}
	return true;
}

void _drain_build_log_lines(
	const String& p_log_path, int64_t& r_offset, bool p_flush_partial, Vector<String>& r_lines)
{
	if (p_log_path.is_empty() || !FileAccess::exists(p_log_path)) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(p_log_path, FileAccess::READ);
	if (fa.is_null()) {
		return;
	}
	int64_t total_len = (int64_t)fa->get_length();
	if (total_len <= r_offset) {
		return;
	}
	fa->seek((uint64_t)r_offset);
	int64_t to_read = total_len - r_offset;
	Vector<uint8_t> buf;
	buf.resize((int)to_read);
	int64_t got = (int64_t)fa->get_buffer(buf.ptrw(), (uint64_t)to_read);
	if (got <= 0) {
		return;
	}

	int64_t consumed = 0;
	if (!p_flush_partial) {
		for (int64_t i = got - 1; i >= 0; i--) {
			if (buf[(int)i] == '\n') {
				consumed = i + 1;
				break;
			}
		}
		if (consumed <= 0) {
			return;
		}
	} else {
		consumed = got;
	}

	// Strip ANSI CSI sequences (e.g. GCC_COLORS) and sanitize any non-UTF-8 bytes so
	// compiler output never triggers String::append_utf8 errors or prints raw escape codes.
	Vector<uint8_t> clean;
	clean.reserve((int)consumed);
	const uint8_t* src = buf.ptr();
	int64_t idx = 0;
	while (idx < consumed) {
		uint8_t c = src[idx];
		if (c == 0x1b && idx + 1 < consumed && src[idx + 1] == '[') {
			idx += 2;
			while (idx < consumed && !(src[idx] >= 0x40 && src[idx] <= 0x7e)) {
				idx++;
			}
			if (idx < consumed) {
				idx++;
			}
			continue;
		}
		if (c == 0) {
			idx++;
			continue;
		}
		if (c < 0x80) {
			clean.push_back(c);
			idx++;
		} else if ((c >= 0xc2 && c <= 0xdf) && idx + 1 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			idx += 2;
		} else if ((c >= 0xe0 && c <= 0xef) && idx + 2 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   !(c == 0xe0 && src[idx + 1] < 0xa0) && !(c == 0xed && src[idx + 1] > 0x9f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			idx += 3;
		} else if ((c >= 0xf0 && c <= 0xf4) && idx + 3 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   (src[idx + 3] & 0xc0) == 0x80 &&
				   !(c == 0xf0 && src[idx + 1] < 0x90) && !(c == 0xf4 && src[idx + 1] > 0x8f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			clean.push_back(src[idx + 3]);
			idx += 4;
		} else {
			clean.push_back('?');
			idx++;
		}
	}

	String chunk = clean.is_empty() ? String() : String::utf8((const char*)clean.ptr(), clean.size());
	r_offset += consumed;
	Vector<String> split = chunk.split("\n", false);
	for (int i = 0; i < split.size(); i++) {
		String line = split[i].trim_suffix("\r").strip_edges(false, true);
		if (!line.is_empty()) {
			r_lines.push_back(line);
		}
	}
}

int _read_build_exit_code(const String& p_log_path)
{
	String exit_path = p_log_path + ".exit";
	if (p_log_path.is_empty() || !FileAccess::exists(exit_path)) {
		return -1;
	}
	Error err = OK;
	String txt = FileAccess::get_file_as_string(exit_path, &err).strip_edges();
	if (err != OK || txt.is_empty()) {
		return -1;
	}
	return (int)txt.to_int();
}

static const char* const k_editor_preview_cam_name = "__voltaire_editor_preview_cam__";
static const char* const k_editor_preview_light_name = "__voltaire_editor_preview_light__";
static const char* const k_editor_preview_env_name = "__voltaire_editor_preview_env__";

bool _is_editor_preview_helper_node(const Node* p_node)
{
	if (!p_node) {
		return false;
	}
	String nm = String(p_node->get_name());
	return nm == k_editor_preview_cam_name || nm == k_editor_preview_light_name ||
		   nm == k_editor_preview_env_name;
}

bool _is_project_cpp_build_stale(const String& p_project_dir)
{
	if (!_host_supports_cpp_builds() || p_project_dir.is_empty() ||
		!_project_has_cpp_sources(p_project_dir)) {
		return false;
	}
#if defined(WINDOWS_ENABLED)
	const char* lib_cands[] = { "bin/game.dll", "bin/libgame.dll", "game.dll", "libgame.dll" };
#elif defined(MACOS_ENABLED)
	const char* lib_cands[] = {
		"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "bin/libgame.so"
	};
#else
	const char* lib_cands[] = { "bin/libgame.so", "libgame.so" };
#endif
	uint64_t lib_mtime = 0;
	for (size_t i = 0; i < sizeof(lib_cands) / sizeof(lib_cands[0]); i++) {
		String cand = p_project_dir.path_join(lib_cands[i]);
		if (FileAccess::exists(cand)) {
			lib_mtime = _file_mtime_ns(cand);
			break;
		}
	}
	if (lib_mtime == 0) {
		return true;
	}

	const String dirs_to_check[2] = { p_project_dir, p_project_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs_to_check[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs_to_check[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String item = da->get_next();
		while (!item.is_empty()) {
			if (!da->current_is_dir()) {
				String low = item.to_lower();
				if (low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp")) {
					uint64_t mt = _file_mtime_ns(dirs_to_check[d].path_join(item));
					if (mt > lib_mtime) {
						da->list_dir_end();
						return true;
					}
				}
			}
			item = da->get_next();
		}
		da->list_dir_end();
	}
	return false;
}

String _cpp_node_rel_path(const Node* p_node, const Node* p_root)
{
	if (!p_node || p_node == p_root) {
		return String();
	}
	String res = String(p_node->get_name());
	const Node* cur = p_node->get_parent();
	while (cur && cur != p_root) {
		res = String(cur->get_name()) + "/" + res;
		cur = cur->get_parent();
	}
	return res;
}

bool _extract_node3d_material_color(Node* p_node, Color& r_col)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return false;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		Ref<Material> mat = mi->get_material_override();
		if (mat.is_null() && mi->get_surface_override_material_count() > 0) {
			mat = mi->get_surface_override_material(0);
		}
		if (mat.is_null() && mi->get_mesh().is_valid() && mi->get_mesh()->get_surface_count() > 0) {
			mat = mi->get_mesh()->surface_get_material(0);
		}
		if (StandardMaterial3D* sm = dynamic_cast<StandardMaterial3D*>(mat.ptr())) {
			r_col = sm->get_albedo();
			r_col.a = 1.0f;
			return true;
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (_extract_node3d_material_color(p_node->get_child(i, false), r_col)) {
			return true;
		}
	}
	return false;
}

void _apply_node3d_material_color(Node* p_node, const Color& p_col)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (Light3D* lt = dynamic_cast<Light3D*>(p_node)) {
		lt->set_color(p_col);
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		Ref<StandardMaterial3D> dup;
		dup.instantiate();
		Ref<Material> cur = mi->get_material_override();
		if (StandardMaterial3D* sm = dynamic_cast<StandardMaterial3D*>(cur.ptr())) {
			dup->set_roughness(sm->get_roughness());
			dup->set_metallic(sm->get_metallic());
		}
		dup->set_albedo(p_col);
		mi->set_material_override(dup);
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_apply_node3d_material_color(p_node->get_child(i, false), p_col);
	}
}

void _describe_cpp_node(Node* p_node, String& r_type, Color& r_col)
{
	r_type = "Node";
	r_col = Color(0.58f, 0.66f, 0.78f, 1.0f);
	if (!p_node) {
		return;
	}
	if (Camera3D* cam = dynamic_cast<Camera3D*>(p_node)) {
		(void)cam;
		r_type = "Camera3D";
		r_col = Color(0.96f, 0.82f, 0.26f, 1.0f);
		return;
	}
	if (Light3D* lt = dynamic_cast<Light3D*>(p_node)) {
		RSE::LightType ltype = lt->get_light_type();
		r_type = (ltype == RSE::LIGHT_DIRECTIONAL)
					 ? "DirectionalLight3D"
					 : ((ltype == RSE::LIGHT_OMNI) ? "OmniLight3D" : "SpotLight3D");
		r_col = lt->get_color();
		r_col.a = 1.0f;
		return;
	}
	if (dynamic_cast<WorldEnvironment*>(p_node)) {
		r_type = "WorldEnvironment";
		r_col = Color(0.38f, 0.76f, 0.98f, 1.0f);
		return;
	}
	if (PhysicsBody3D* pb3 = dynamic_cast<PhysicsBody3D*>(p_node)) {
		switch (pb3->get_body_mode()) {
		case PhysicsBody3D::MODE_STATIC:
			r_type = "StaticBody3D";
			r_col = Color(0.28f, 0.72f, 0.58f, 1.0f);
			break;
		case PhysicsBody3D::MODE_ANIMATABLE:
			r_type = "AnimatableBody3D";
			r_col = Color(0.72f, 0.46f, 0.98f, 1.0f);
			break;
		case PhysicsBody3D::MODE_CHARACTER:
			r_type = "CharacterBody3D";
			r_col = Color(0.18f, 0.86f, 0.98f, 1.0f);
			break;
		default:
			r_type = "RigidBody3D";
			r_col = Color(0.96f, 0.58f, 0.22f, 1.0f);
			break;
		}
		_extract_node3d_material_color(pb3, r_col);
		return;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		r_type = "MeshInstance3D";
		r_col = Color(0.92f, 0.48f, 0.52f, 1.0f);
		_extract_node3d_material_color(mi, r_col);
		return;
	}
	if (dynamic_cast<CollisionShape3D*>(p_node)) {
		r_type = "CollisionShape3D";
		r_col = Color(0.26f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node3D* n3 = dynamic_cast<Node3D*>(p_node)) {
		r_type = "Node3D";
		r_col = Color(0.90f, 0.44f, 0.54f, 1.0f);
		_extract_node3d_material_color(n3, r_col);
		return;
	}
	if (Sprite2D* sp = dynamic_cast<Sprite2D*>(p_node)) {
		r_type = "Sprite2D";
		Color sm = sp->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.20f, 0.82f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (PhysicsBody2D* pb2 = dynamic_cast<PhysicsBody2D*>(p_node)) {
		switch (pb2->get_body_mode()) {
		case PhysicsBody2D::MODE_STATIC:
			r_type = "StaticBody2D";
			r_col = Color(0.24f, 0.78f, 0.56f, 1.0f);
			break;
		case PhysicsBody2D::MODE_CHARACTER:
			r_type = "CharacterBody2D";
			r_col = Color(0.18f, 0.86f, 0.98f, 1.0f);
			break;
		default:
			r_type = "RigidBody2D";
			r_col = Color(0.98f, 0.60f, 0.24f, 1.0f);
			break;
		}
		return;
	}
	if (dynamic_cast<CollisionShape2D*>(p_node)) {
		r_type = "CollisionShape2D";
		r_col = Color(0.24f, 0.82f, 0.76f, 1.0f);
		return;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(p_node)) {
		r_type = "Node2D";
		Color sm = n2->get_self_modulate();
		r_col = (sm == Color(1, 1, 1, 1)) ? Color(0.36f, 0.74f, 0.98f, 1.0f) : Color(sm.r, sm.g, sm.b, 1.0f);
		return;
	}
	if (dynamic_cast<Control*>(p_node)) {
		r_type = "Control";
		r_col = Color(0.36f, 0.88f, 0.56f, 1.0f);
		return;
	}
	if (dynamic_cast<Timer*>(p_node)) {
		r_type = "Timer";
		r_col = Color(0.86f, 0.74f, 0.38f, 1.0f);
		return;
	}
}

bool _shape3d_local_aabb(const Ref<Shape3D>& p_shape, AABB& r_aabb)
{
	if (p_shape.is_null()) {
		return false;
	}
	switch (p_shape->get_shape_type()) {
	case Shape3D::SHAPE_BOX: {
		Vector3 sz = p_shape->get_size();
		r_aabb = AABB(-sz * 0.5f, sz);
		return true;
	}
	case Shape3D::SHAPE_SPHERE: {
		float r = MAX(0.05f, p_shape->get_radius());
		r_aabb = AABB(Vector3(-r, -r, -r), Vector3(r * 2.0f, r * 2.0f, r * 2.0f));
		return true;
	}
	case Shape3D::SHAPE_CAPSULE:
	case Shape3D::SHAPE_CYLINDER: {
		float r = MAX(0.05f, p_shape->get_radius());
		float h = MAX(r * 2.0f, p_shape->get_height());
		r_aabb = AABB(Vector3(-r, -h * 0.5f, -r), Vector3(r * 2.0f, h, r * 2.0f));
		return true;
	}
	default:
		break;
	}
	return false;
}

void _gather_node3d_geometry_aabb(Node* p_node, AABB& r_aabb, bool& r_found)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->is_visible_in_tree() && mi->get_mesh().is_valid()) {
			AABB world_box = mi->get_global_transform().xform(mi->get_mesh()->get_aabb());
			if (!r_found) {
				r_aabb = world_box;
				r_found = true;
			} else {
				r_aabb.merge_with(world_box);
			}
		}
	} else if (CollisionShape3D* cs = dynamic_cast<CollisionShape3D*>(p_node)) {
		AABB local_box;
		if (_shape3d_local_aabb(cs->get_shape(), local_box)) {
			AABB world_box = cs->get_global_transform().xform(local_box);
			if (!r_found) {
				r_aabb = world_box;
				r_found = true;
			} else {
				r_aabb.merge_with(world_box);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_gather_node3d_geometry_aabb(p_node->get_child(i, false), r_aabb, r_found);
	}
}

bool _compute_node3d_world_aabb(Node* p_node, AABB& r_aabb)
{
	Node3D* n3 = dynamic_cast<Node3D*>(p_node);
	if (!n3) {
		return false;
	}
	bool found = false;
	_gather_node3d_geometry_aabb(n3, r_aabb, found);
	if (!found) {
		Vector3 p = n3->get_global_position();
		r_aabb = AABB(p - Vector3(0.45f, 0.45f, 0.45f), Vector3(0.9f, 0.9f, 0.9f));
	}
	return true;
}

bool _compute_node2d_world_rect(Node* p_node, const Size2& p_canvas_sz, Rect2& r_rect)
{
	if (!p_node) {
		return false;
	}
	if (Control* ctrl = dynamic_cast<Control*>(p_node)) {
		r_rect = ctrl->get_global_rect();
		if (r_rect.size.x < 8.0f || r_rect.size.y < 8.0f) {
			r_rect.size = Size2(MAX(24.0f, r_rect.size.x), MAX(24.0f, r_rect.size.y));
		}
		return true;
	}
	Node2D* n2 = dynamic_cast<Node2D*>(p_node);
	if (!n2) {
		return false;
	}
	Point2 gp = n2->get_global_position();
	if (Sprite2D* sp = dynamic_cast<Sprite2D*>(n2)) {
		Size2 tsz(40.0f, 40.0f);
		if (sp->get_texture().is_valid()) {
			tsz = sp->get_texture()->get_size();
		}
		Vector2 sc = sp->get_global_scale().abs();
		Size2 wsz(MAX(8.0f, tsz.x * sc.x), MAX(8.0f, tsz.y * sc.y));
		Point2 tl = sp->is_centered() ? (gp - wsz * 0.5f) : gp;
		tl += sp->get_offset() * sc;
		r_rect = Rect2(tl, wsz);
		return true;
	}
	Size2 csz = n2->get_custom_draw_size();
	if (csz.x > 1.0f && csz.y > 1.0f) {
		r_rect = Rect2(gp - csz * 0.5f, csz);
		return true;
	}
	// Check direct Sprite2D or CollisionShape2D children (e.g. DefenderShip -> HeroShipSprite, StaticBody2D -> CollisionShape2D)
	bool has_sub = false;
	Rect2 merged;
	for (int i = 0; i < n2->get_child_count(false); i++) {
		Node* ch = n2->get_child(i, false);
		if (CollisionShape2D* cs2 = dynamic_cast<CollisionShape2D*>(ch)) {
			if (cs2->get_shape().is_valid()) {
				Rect2 sr = cs2->get_shape()->get_rect();
				sr.position += cs2->get_global_position();
				merged = has_sub ? merged.merge(sr) : sr;
				has_sub = true;
			}
		} else if (Sprite2D* sp2 = dynamic_cast<Sprite2D*>(ch)) {
			Rect2 sr;
			if (_compute_node2d_world_rect(sp2, p_canvas_sz, sr)) {
				merged = has_sub ? merged.merge(sr) : sr;
				has_sub = true;
			}
		}
	}
	if (has_sub) {
		r_rect = merged;
		return true;
	}
	// Full-canvas layer nodes (e.g. Backdrop, WorldLayer, HudLayer at origin)
	String nm_low = String(n2->get_name()).to_lower();
	if (gp.length_squared() < 1.0f &&
		(nm_low.contains("backdrop") || nm_low.contains("layer") || nm_low.contains("hud"))) {
		if (nm_low.contains("hud")) {
			r_rect = Rect2(Point2(0.0f, 0.0f), Size2(p_canvas_sz.x, MIN(64.0f, p_canvas_sz.y)));
		} else {
			r_rect = Rect2(Point2(0.0f, 0.0f), p_canvas_sz);
		}
		return true;
	}
	r_rect = Rect2(gp - Vector2(22.0f, 22.0f), Size2(44.0f, 44.0f));
	return true;
}

bool _draw_cam3d_segment(RID p_ci, Camera3D* p_cam, const Size2i& p_cam_vp_size,
	const Rect2& p_dest_rect, const Rect2& p_clip_rect, Vector3 p_a, Vector3 p_b,
	const Color& p_col, float p_width = 1.5f)
{
	if (!p_cam || p_cam_vp_size.x <= 0 || p_cam_vp_size.y <= 0) {
		return false;
	}
	const Transform3D cam_xf = p_cam->get_camera_transform();
	const float z_near = MAX(0.08f, (float)p_cam->get_near() * 1.15f);
	Vector3 la = cam_xf.xform_inv(p_a);
	Vector3 lb = cam_xf.xform_inv(p_b);
	if (la.z > -z_near && lb.z > -z_near) {
		return false;
	}
	if (la.z > -z_near) {
		float t = (-z_near - la.z) / (lb.z - la.z);
		la = la.lerp(lb, CLAMP(t, 0.0f, 1.0f));
		p_a = cam_xf.xform(la);
	} else if (lb.z > -z_near) {
		float t = (-z_near - lb.z) / (la.z - lb.z);
		lb = lb.lerp(la, CLAMP(t, 0.0f, 1.0f));
		p_b = cam_xf.xform(lb);
	}
	Point2 ua = p_cam->unproject_position(p_a);
	Point2 ub = p_cam->unproject_position(p_b);
	const Vector2 scale(
		p_dest_rect.size.x / (float)p_cam_vp_size.x,
		p_dest_rect.size.y / (float)p_cam_vp_size.y);
	Point2 sa = p_dest_rect.position + ua * scale;
	Point2 sb = p_dest_rect.position + ub * scale;
	UIDraw::draw_clipped_line(p_ci, p_clip_rect, sa, sb, p_col, p_width);
	return true;
}

void _draw_cam3d_aabb(RID p_ci, Camera3D* p_cam, const Size2i& p_cam_vp_size,
	const Rect2& p_dest_rect, const Rect2& p_clip_rect, const AABB& p_box,
	const Color& p_col, float p_width = 1.8f)
{
	const Vector3 p = p_box.position;
	const Vector3 s = p_box.size;
	const Vector3 c[8] = {
		p,
		p + Vector3(s.x, 0, 0),
		p + Vector3(s.x, 0, s.z),
		p + Vector3(0, 0, s.z),
		p + Vector3(0, s.y, 0),
		p + Vector3(s.x, s.y, 0),
		p + Vector3(s.x, s.y, s.z),
		p + Vector3(0, s.y, s.z),
	};
	const int edges[12][2] = {
		{0, 1}, {1, 2}, {2, 3}, {3, 0},
		{4, 5}, {5, 6}, {6, 7}, {7, 4},
		{0, 4}, {1, 5}, {2, 6}, {3, 7},
	};
	for (int e = 0; e < 12; e++) {
		_draw_cam3d_segment(p_ci, p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect,
			c[edges[e][0]], c[edges[e][1]], p_col, p_width);
	}
}

bool _node_subtree_has_mesh3d(Node* p_node)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return false;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->get_mesh().is_valid()) {
			return true;
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (_node_subtree_has_mesh3d(p_node->get_child(i, false))) {
			return true;
		}
	}
	return false;
}

void _draw_meshless_collision3d_gizmos(RID p_ci, Node* p_node, Camera3D* p_cam,
	const Size2i& p_cam_vp_size, const Rect2& p_dest_rect, const Rect2& p_clip_rect)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (PhysicsBody3D* pb = dynamic_cast<PhysicsBody3D*>(p_node)) {
		if (!_node_subtree_has_mesh3d(pb)) {
			AABB box;
			if (_compute_node3d_world_aabb(pb, box)) {
				Color col = (pb->get_body_mode() == PhysicsBody3D::MODE_STATIC)
								? Color(0.28f, 0.80f, 0.62f, 0.85f)
								: Color(0.74f, 0.54f, 0.98f, 0.90f);
				_draw_cam3d_aabb(
					p_ci, p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect, box, col, 1.5f);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_draw_meshless_collision3d_gizmos(
			p_ci, p_node->get_child(i, false), p_cam, p_cam_vp_size, p_dest_rect, p_clip_rect);
	}
}

bool _is_cpp_ident_char(char32_t p_ch)
{
	return (p_ch >= 'a' && p_ch <= 'z') || (p_ch >= 'A' && p_ch <= 'Z') ||
		   (p_ch >= '0' && p_ch <= '9') || p_ch == '_';
}

int _cpp_line_at_offset(const String& p_txt, int p_offset)
{
	int ln = 0;
	int lim = CLAMP(p_offset, 0, p_txt.length());
	for (int i = 0; i < lim; i++) {
		if (p_txt[i] == '\n') {
			ln++;
		}
	}
	return ln;
}

int _skip_cpp_comment_only(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx + 1 < n && p_txt[p_idx] == '/') {
		if (p_txt[p_idx + 1] == '/') {
			int i = p_idx + 2;
			while (i < n && p_txt[i] != '\n') {
				i++;
			}
			return i;
		}
		if (p_txt[p_idx + 1] == '*') {
			int i = p_idx + 2;
			while (i + 1 < n && !(p_txt[i] == '*' && p_txt[i + 1] == '/')) {
				i++;
			}
			return (i + 1 < n) ? (i + 2) : n;
		}
	}
	return p_idx;
}

int _skip_cpp_comment_or_literal(const String& p_txt, int p_idx)
{
	const int n = p_txt.length();
	if (p_idx >= n) {
		return p_idx;
	}
	int after_comment = _skip_cpp_comment_only(p_txt, p_idx);
	if (after_comment != p_idx) {
		return after_comment;
	}
	char32_t ch = p_txt[p_idx];
	if (ch == '"' || ch == '\'') {
		int i = p_idx + 1;
		while (i < n) {
			if (p_txt[i] == '\\') {
				i += 2;
				continue;
			}
			if (p_txt[i] == ch) {
				return i + 1;
			}
			i++;
		}
		return n;
	}
	return p_idx;
}

int _find_matching_cpp_delim(
	const String& p_txt, int p_open_idx, char32_t p_open, char32_t p_close)
{
	const int n = p_txt.length();
	if (p_open_idx < 0 || p_open_idx >= n || p_txt[p_open_idx] != p_open) {
		return -1;
	}
	int depth = 1;
	int i = p_open_idx + 1;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (p_txt[i] == p_open) {
			depth++;
		} else if (p_txt[i] == p_close) {
			depth--;
			if (depth == 0) {
				return i;
			}
		}
		i++;
	}
	return -1;
}

void _split_cpp_call_args(
	const String& p_txt, int p_open_paren, int p_close_paren, Vector<Pair<int, int>>& r_args)
{
	r_args.clear();
	if (p_open_paren < 0 || p_close_paren <= p_open_paren) {
		return;
	}
	int seg_start = p_open_paren + 1;
	int depth = 0;
	int i = seg_start;
	while (i < p_close_paren) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = MIN(next_i, p_close_paren);
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth > 0) {
				depth--;
			}
		} else if (c == ',' && depth == 0) {
			int a = seg_start;
			int b = i;
			while (a < b && p_txt[a] <= 32) {
				a++;
			}
			while (b > a && p_txt[b - 1] <= 32) {
				b--;
			}
			r_args.push_back(Pair<int, int>(a, b));
			seg_start = i + 1;
		}
		i++;
	}
	int a = seg_start;
	int b = p_close_paren;
	while (a < b && p_txt[a] <= 32) {
		a++;
	}
	while (b > a && p_txt[b - 1] <= 32) {
		b--;
	}
	if (a < b || !r_args.is_empty()) {
		r_args.push_back(Pair<int, int>(a, b));
	}
}

String _format_cpp_float(float p_val, bool p_is_3d)
{
	if (!Math::is_finite(p_val) || Math::abs(p_val) < 0.00005f) {
		return "0.0f";
	}
	String s = p_is_3d ? vformat("%.2f", p_val) : vformat("%.1f", p_val);
	if (p_is_3d && s.ends_with("0") && !s.ends_with(".0")) {
		s = s.substr(0, s.length() - 1);
	}
	if (!s.contains(".")) {
		s += ".0";
	}
	return s + "f";
}

String _format_cpp_color_comp(float p_val)
{
	float c = CLAMP(Math::is_finite(p_val) ? p_val : 0.0f, 0.0f, 1.0f);
	if (c < 0.0005f) {
		return "0.0f";
	}
	return vformat("%.2ff", c);
}

bool _try_parse_cpp_float_literal(const String& p_expr, float& r_val)
{
	String s = p_expr.strip_edges();
	while (s.length() >= 2 && s.begins_with("(") && s.ends_with(")") &&
		   _find_matching_cpp_delim(s, 0, '(', ')') == s.length() - 1) {
		s = s.substr(1, s.length() - 2).strip_edges();
	}
	if (s.ends_with("f") || s.ends_with("F")) {
		s = s.substr(0, s.length() - 1).strip_edges();
	}
	if (s.is_empty()) {
		return false;
	}
	int i = 0;
	if (s[0] == '+' || s[0] == '-') {
		i++;
		while (i < s.length() && s[i] <= 32) {
			i++;
		}
	}
	bool has_digit = false;
	bool has_dot = false;
	bool has_exp = false;
	for (; i < s.length(); i++) {
		char32_t c = s[i];
		if (c >= '0' && c <= '9') {
			has_digit = true;
		} else if (c == '.' && !has_dot && !has_exp) {
			has_dot = true;
		} else if ((c == 'e' || c == 'E') && has_digit && !has_exp) {
			has_exp = true;
			has_digit = false;
			if (i + 1 < s.length() && (s[i + 1] == '+' || s[i + 1] == '-')) {
				i++;
			}
		} else {
			return false;
		}
	}
	if (!has_digit) {
		return false;
	}
	r_val = (float)s.to_float();
	return true;
}

void _collect_project_cpp_files(
	const String& p_project_dir, const String& p_open_file_path, Vector<String>& r_files)
{
	r_files.clear();
	if (!p_open_file_path.is_empty()) {
		String low = p_open_file_path.to_lower();
		if ((low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp")) &&
			FileAccess::exists(p_open_file_path)) {
			r_files.push_back(p_open_file_path);
		}
	}
	String primary_game = p_project_dir.path_join("game.cpp");
	if (FileAccess::exists(primary_game) && !r_files.has(primary_game)) {
		r_files.push_back(primary_game);
	}
	const String dirs[2] = { p_project_dir, p_project_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir()) {
				String low = it.to_lower();
				if (low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp")) {
					String fp = dirs[d].path_join(it);
					if (!r_files.has(fp)) {
						r_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}
}

void _find_cpp_string_literal_hits(
	const String& p_txt, const String& p_target_unquoted, bool p_prefix_match, Vector<int>& r_hits)
{
	r_hits.clear();
	const int n = p_txt.length();
	int i = 0;
	while (i < n) {
		int after_comment = _skip_cpp_comment_only(p_txt, i);
		if (after_comment != i) {
			i = after_comment;
			continue;
		}
		if (p_txt[i] == '\'') {
			i = _skip_cpp_comment_or_literal(p_txt, i);
			continue;
		}
		if (p_txt[i] == '"') {
			int end_q = _skip_cpp_comment_or_literal(p_txt, i);
			if (end_q > i + 1) {
				String inner = p_txt.substr(i + 1, end_q - i - 2);
				if ((!p_prefix_match && inner == p_target_unquoted) ||
					(p_prefix_match && inner.begins_with(p_target_unquoted))) {
					r_hits.push_back(i);
				}
			}
			i = end_q;
			continue;
		}
		i++;
	}
}

void _find_cpp_ident_hits(const String& p_txt, const String& p_ident, Vector<int>& r_hits)
{
	r_hits.clear();
	if (p_ident.is_empty()) {
		return;
	}
	const int n = p_txt.length();
	const int m = p_ident.length();
	int i = 0;
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(p_txt[i])) {
			int start = i;
			while (i < n && _is_cpp_ident_char(p_txt[i])) {
				i++;
			}
			if (i - start == m && p_txt.substr(start, m) == p_ident) {
				r_hits.push_back(start);
			}
			continue;
		}
		i++;
	}
}

String _extract_trailing_cpp_ident(const String& p_txt, int p_before_idx)
{
	int end = p_before_idx;
	while (end > 0 && p_txt[end - 1] <= 32) {
		end--;
	}
	int start = end;
	while (start > 0 && _is_cpp_ident_char(p_txt[start - 1])) {
		start--;
	}
	return (end > start) ? p_txt.substr(start, end - start) : String();
}

void _analyze_cpp_context_at(const String& p_txt, int p_target_pos, int& r_stmt_start,
	int& r_outer_open_paren, String& r_outer_call_name, String& r_enclosing_fn_name,
	int& r_enclosing_block_open, int& r_enclosing_type_open)
{
	r_stmt_start = 0;
	r_outer_open_paren = -1;
	r_outer_call_name = String();
	r_enclosing_fn_name = String();
	r_enclosing_block_open = -1;
	r_enclosing_type_open = -1;

	const int lim = CLAMP(p_target_pos, 0, p_txt.length());
	Vector<int> brace_stack;
	Vector<String> brace_fn_names;
	Vector<bool> brace_is_type;
	Vector<int> stmt_parens;
	int last_top_paren_open = -1;
	int last_top_paren_close = -1;

	int i = 0;
	while (i < lim) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(') {
			stmt_parens.push_back(i);
		} else if (c == ')') {
			if (!stmt_parens.is_empty()) {
				int popped_open = stmt_parens[stmt_parens.size() - 1];
				stmt_parens.remove_at(stmt_parens.size() - 1);
				if (stmt_parens.is_empty()) {
					last_top_paren_open = popped_open;
					last_top_paren_close = i;
				}
			}
		} else if (c == '{') {
			String fn_name;
			bool is_type_decl = false;
			{
				String prev_tok;
				int ti = r_stmt_start;
				while (ti < i) {
					int nti = _skip_cpp_comment_or_literal(p_txt, ti);
					if (nti != ti) {
						ti = nti;
						continue;
					}
					if (_is_cpp_ident_char(p_txt[ti])) {
						int ts = ti;
						while (ti < i && _is_cpp_ident_char(p_txt[ti])) {
							ti++;
						}
						String tok = p_txt.substr(ts, ti - ts);
						if ((tok == "class" || tok == "struct") && prev_tok != "enum") {
							is_type_decl = true;
							break;
						}
						prev_tok = tok;
						continue;
					}
					ti++;
				}
			}
			if (!is_type_decl && last_top_paren_open >= r_stmt_start &&
				last_top_paren_close > last_top_paren_open) {
				String cand = _extract_trailing_cpp_ident(p_txt, last_top_paren_open);
				if (!cand.is_empty() && cand != "if" && cand != "for" && cand != "while" &&
					cand != "switch" && cand != "catch") {
					fn_name = cand;
				}
			}
			brace_stack.push_back(i);
			brace_fn_names.push_back(fn_name);
			brace_is_type.push_back(is_type_decl);
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == '}') {
			if (!brace_stack.is_empty()) {
				brace_stack.remove_at(brace_stack.size() - 1);
				brace_fn_names.remove_at(brace_fn_names.size() - 1);
				brace_is_type.remove_at(brace_is_type.size() - 1);
			}
			stmt_parens.clear();
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		} else if (c == ';' && stmt_parens.is_empty()) {
			last_top_paren_open = -1;
			last_top_paren_close = -1;
			r_stmt_start = i + 1;
		}
		i++;
	}

	if (!stmt_parens.is_empty()) {
		r_outer_open_paren = stmt_parens[0];
		r_outer_call_name = _extract_trailing_cpp_ident(p_txt, r_outer_open_paren);
	}
	if (!brace_stack.is_empty()) {
		r_enclosing_block_open = brace_stack[brace_stack.size() - 1];
		for (int b = brace_stack.size() - 1; b >= 0; b--) {
			if (r_enclosing_fn_name.is_empty() && !brace_fn_names[b].is_empty()) {
				r_enclosing_fn_name = brace_fn_names[b];
			}
			if (r_enclosing_type_open < 0 && brace_is_type[b]) {
				r_enclosing_type_open = brace_stack[b];
			}
		}
	}
}

int _find_cpp_stmt_semicolon(const String& p_txt, int p_from_idx)
{
	const int n = p_txt.length();
	int depth = 0;
	int i = MAX(0, p_from_idx);
	while (i < n) {
		int next_i = _skip_cpp_comment_or_literal(p_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		char32_t c = p_txt[i];
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			if (depth == 0 && c == '}') {
				return -1;
			}
			if (depth > 0) {
				depth--;
			}
		} else if (c == ';' && depth == 0) {
			return i;
		}
		i++;
	}
	return -1;
}

String _cpp_line_indent_at(const String& p_txt, int p_idx)
{
	int ls = CLAMP(p_idx, 0, p_txt.length());
	while (ls > 0 && p_txt[ls - 1] != '\n') {
		ls--;
	}
	int le = ls;
	while (le < p_txt.length() && (p_txt[le] == ' ' || p_txt[le] == '\t')) {
		le++;
	}
	return p_txt.substr(ls, le - ls);
}

String _extract_tail_field_ident(const String& p_expr)
{
	String s = p_expr.strip_edges();
	int end = s.length();
	int start = end;
	while (start > 0 && _is_cpp_ident_char(s[start - 1])) {
		start--;
	}
	if (start == end) {
		return String();
	}
	for (int i = 0; i < start; i++) {
		char32_t c = s[i];
		if (!_is_cpp_ident_char(c) && c != '.' && c != '-' && c != '>' && c != ' ' && c != '\t') {
			return String();
		}
	}
	return s.substr(start, end - start);
}

bool _try_rewrite_best_vec_ctor_in_range(String& r_txt, int p_start, int p_end, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, bool p_allow_all_symbolic,
	int* r_edit_offset, float* r_best_score = nullptr)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);
	const int dim = p_is_3d ? 3 : 2;
	const float tol = p_is_3d ? 0.38f : 2.8f;

	int best_open = -1;
	int best_close = -1;
	Vector<Pair<int, int>> best_args;
	float best_score = 1e18f;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			String tok = r_txt.substr(id_start, i - id_start);
			bool is_vec_ctor =
				p_is_3d ? (tok == "Vector3") : (tok == "Point2" || tok == "Vector2");
			if (!is_vec_ctor) {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);

			int lit_cnt = 0;
			float err_sq = 0.0f;
			bool mismatch = false;
			if (args.is_empty()) {
				lit_cnt = dim;
				for (int k = 0; k < dim; k++) {
					float d = Math::abs(p_old_pos[k]);
					if (d > tol) {
						mismatch = true;
						break;
					}
					err_sq += d * d;
				}
			} else if (args.size() == dim) {
				for (int k = 0; k < dim; k++) {
					String expr = r_txt.substr(args[k].first, args[k].second - args[k].first);
					float lv = 0.0f;
					if (_try_parse_cpp_float_literal(expr, lv)) {
						float d = Math::abs(lv - p_old_pos[k]);
						if (d > tol) {
							mismatch = true;
							break;
						}
						lit_cnt++;
						err_sq += d * d;
					}
				}
			} else {
				mismatch = true;
			}

			if (!mismatch && (lit_cnt > 0 || p_allow_all_symbolic)) {
				float score = err_sq + (float)(dim - lit_cnt) * 0.25f;
				if (score < best_score) {
					best_score = score;
					best_open = p;
					best_close = close_p;
					best_args = args;
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		return false;
	}
	if (r_best_score) {
		*r_best_score = best_score;
	}
	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}

	if (best_args.is_empty()) {
		String inside = _format_cpp_float(p_new_pos.x, p_is_3d) + ", " +
						_format_cpp_float(p_new_pos.y, p_is_3d);
		if (p_is_3d) {
			inside += ", " + _format_cpp_float(p_new_pos.z, true);
		}
		r_txt = r_txt.substr(0, best_open + 1) + inside + r_txt.substr(best_close);
		return true;
	}

	const float eps = p_is_3d ? 0.0005f : 0.01f;
	for (int k = dim - 1; k >= 0; k--) {
		float lv = 0.0f;
		String cur_expr = r_txt.substr(best_args[k].first, best_args[k].second - best_args[k].first);
		bool is_lit = _try_parse_cpp_float_literal(cur_expr, lv);
		bool axis_changed = Math::abs(p_new_pos[k] - p_old_pos[k]) > eps ||
							(is_lit && Math::abs(p_new_pos[k] - lv) > eps);
		if (axis_changed) {
			String rep = _format_cpp_float(p_new_pos[k], p_is_3d);
			r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
		}
	}
	return true;
}

bool _try_rewrite_color_ctor_in_range(String& r_txt, int p_start, int p_end,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	const int n = r_txt.length();
	const int lo = CLAMP(p_start, 0, n);
	const int hi = CLAMP(p_end, lo, n);

	int best_open = -1;
	Vector<Pair<int, int>> best_args;
	float best_err = 1e18f;
	int first_open = -1;
	Vector<Pair<int, int>> first_args;

	int i = lo;
	while (i < hi) {
		int next_i = _skip_cpp_comment_or_literal(r_txt, i);
		if (next_i != i) {
			i = next_i;
			continue;
		}
		if (_is_cpp_ident_char(r_txt[i])) {
			int id_start = i;
			while (i < hi && _is_cpp_ident_char(r_txt[i])) {
				i++;
			}
			if (r_txt.substr(id_start, i - id_start) != "Color") {
				continue;
			}
			int p = i;
			while (p < hi && r_txt[p] <= 32) {
				p++;
			}
			if (p >= hi || r_txt[p] != '(') {
				continue;
			}
			int close_p = _find_matching_cpp_delim(r_txt, p, '(', ')');
			if (close_p < 0 || close_p > hi) {
				continue;
			}
			Vector<Pair<int, int>> args;
			_split_cpp_call_args(r_txt, p, close_p, args);
			if (args.size() == 3 || args.size() == 4) {
				if (first_open < 0) {
					first_open = p;
					first_args = args;
				}
				float cr = 0.0f, cg = 0.0f, cb = 0.0f;
				if (_try_parse_cpp_float_literal(
						r_txt.substr(args[0].first, args[0].second - args[0].first), cr) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[1].first, args[1].second - args[1].first), cg) &&
					_try_parse_cpp_float_literal(
						r_txt.substr(args[2].first, args[2].second - args[2].first), cb)) {
					float dr = Math::abs(cr - p_old_col.r);
					float dg = Math::abs(cg - p_old_col.g);
					float db = Math::abs(cb - p_old_col.b);
					if (dr <= 0.22f && dg <= 0.22f && db <= 0.22f) {
						float err = dr * dr + dg * dg + db * db;
						if (err < best_err) {
							best_err = err;
							best_open = p;
							best_args = args;
						}
					}
				}
			}
			i = close_p + 1;
			continue;
		}
		i++;
	}

	if (best_open < 0) {
		if (p_require_old_match || first_open < 0) {
			return false;
		}
		best_open = first_open;
		best_args = first_args;
	}

	if (r_edit_offset) {
		*r_edit_offset = best_open;
	}
	const float comps[3] = { p_new_col.r, p_new_col.g, p_new_col.b };
	for (int k = 2; k >= 0; k--) {
		String rep = _format_cpp_color_comp(comps[k]);
		r_txt = r_txt.substr(0, best_args[k].first) + rep + r_txt.substr(best_args[k].second);
	}
	return true;
}

bool _write_updated_cpp_file(const String& p_path, const String& p_txt)
{
	Ref<FileAccess> fa = FileAccess::open(p_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}
	fa->store_string(p_txt);
	fa->close();
	return true;
}

bool _rewrite_indirect_cpp_vec_var(String& r_txt, const String& p_tail_ident, bool p_is_3d,
	const Vector3& p_old_pos, const Vector3& p_new_pos, int* r_edit_offset)
{
	if (p_tail_ident.is_empty()) {
		return false;
	}
	Vector<int> id_hits;
	_find_cpp_ident_hits(r_txt, p_tail_ident, id_hits);
	bool any_updated = false;
	for (int h = id_hits.size() - 1; h >= 0; h--) {
		int p = id_hits[h] + p_tail_ident.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		if (p >= r_txt.length() || r_txt[p] != '=' ||
			(p + 1 < r_txt.length() && r_txt[p + 1] == '=')) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p + 1);
		if (semi < 0) {
			continue;
		}
		int edit_off = -1;
		if (_try_rewrite_best_vec_ctor_in_range(
				r_txt, p + 1, semi, p_is_3d, p_old_pos, p_new_pos, true, &edit_off)) {
			if (r_edit_offset) {
				*r_edit_offset = edit_off;
			}
			any_updated = true;
		}
	}
	return any_updated;
}

bool _sync_cpp_node_position_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_old_local, const Vector3& p_new_local,
	const Vector3& p_old_global, const Vector3& p_new_global, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	String base_unindexed;
	String base_prefix;
	int us_pos = p_node_name.rfind("_");
	if (us_pos >= 3) {
		bool suffix_digits = (us_pos + 1 < p_node_name.length());
		for (int k = us_pos + 1; k < p_node_name.length(); k++) {
			if (p_node_name[k] < '0' || p_node_name[k] > '9') {
				suffix_digits = false;
				break;
			}
		}
		if (suffix_digits) {
			base_unindexed = p_node_name.substr(0, us_pos);
			base_prefix = p_node_name.substr(0, us_pos + 1);
		}
	}

	const String new_local_ctor =
		p_is_3d ? vformat("Vector3(%s, %s, %s)", _format_cpp_float(p_new_local.x, true),
					  _format_cpp_float(p_new_local.y, true), _format_cpp_float(p_new_local.z, true))
				: vformat("Point2(%s, %s)", _format_cpp_float(p_new_local.x, false),
					  _format_cpp_float(p_new_local.y, false));

	for (int pass = 0; pass < 3; pass++) {
		if (pass == 1 && base_unindexed.is_empty()) {
			continue;
		}
		if (pass == 2 && base_prefix.is_empty()) {
			break;
		}
		const String target_lit =
			(pass == 0) ? p_node_name : ((pass == 1) ? base_unindexed : base_prefix);
		const bool is_pref = (pass == 2);
		for (int f = 0; f < cpp_files.size(); f++) {
			Error err = OK;
			String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
			if (err != OK || txt.is_empty()) {
				continue;
			}
			Vector<int> lit_hits;
			_find_cpp_string_literal_hits(txt, target_lit, is_pref, lit_hits);
			if (lit_hits.is_empty()) {
				continue;
			}

			for (int h = 0; h < lit_hits.size(); h++) {
				int hit_pos = lit_hits[h];
				int stmt_start = 0;
				int outer_open_paren = -1;
				String outer_call;
				String enclosing_fn;
				int enclosing_block_open = -1;
				int enclosing_type_open = -1;
				_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
					enclosing_fn, enclosing_block_open, enclosing_type_open);
				if (outer_open_paren < 0) {
					continue;
				}
				int outer_close_paren =
					_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
				if (outer_close_paren < 0) {
					continue;
				}
				int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

				// Pattern A: set_name("NodeName")
				if (outer_call == "set_name") {
					String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
					String recv;
					String op;
					if (lhs.ends_with("->set_name")) {
						recv = lhs.substr(0, lhs.length() - 10).strip_edges();
						op = "->";
					} else if (lhs.ends_with(".set_name")) {
						recv = lhs.substr(0, lhs.length() - 9).strip_edges();
						op = ".";
					}

					if (!recv.is_empty() && stmt_semi > 0) {
						int block_end = (enclosing_block_open >= 0)
											? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
											: txt.length();
						if (block_end < 0) {
							block_end = txt.length();
						}
						int scan_end = MIN(block_end, stmt_semi + 2600);
						const char* setters[3] = {
							"set_position", "set_global_position", "look_at_from_position"
						};
						bool found_any_setter = false;
						for (int s = 0; s < 3; s++) {
							String prefix = recv + op + setters[s];
							int search_from = stmt_semi + 1;
							while (search_from < scan_end) {
								int pos_idx = txt.find(prefix, search_from);
								if (pos_idx < 0 || pos_idx >= scan_end) {
									break;
								}
								if (pos_idx > 0 && _is_cpp_ident_char(txt[pos_idx - 1])) {
									search_from = pos_idx + prefix.length();
									continue;
								}
								int p = pos_idx + prefix.length();
								while (p < scan_end && txt[p] <= 32) {
									p++;
								}
								if (p >= scan_end || txt[p] != '(') {
									search_from = p;
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0) {
									break;
								}
								found_any_setter = true;
								Vector<Pair<int, int>> sargs;
								_split_cpp_call_args(txt, p, cp, sargs);
								if (!sargs.is_empty()) {
									const bool is_glob = (s == 1);
									const Vector3& told = is_glob ? p_old_global : p_old_local;
									const Vector3& tnew = is_glob ? p_new_global : p_new_local;
									int edit_off = -1;
									if (_try_rewrite_best_vec_ctor_in_range(txt, sargs[0].first,
											sargs[0].second, p_is_3d, told, tnew, true, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
									String arg0 = txt.substr(
										sargs[0].first, sargs[0].second - sargs[0].first);
									String tail = _extract_tail_field_ident(arg0);
									if (!tail.is_empty() &&
										_rewrite_indirect_cpp_vec_var(
											txt, tail, p_is_3d, told, tnew, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
								search_from = cp + 1;
							}
						}
						if (!found_any_setter && pass == 0) {
							String indent = _cpp_line_indent_at(txt, stmt_start);
							String ins = "\n" + indent + recv + op + "set_position(" + new_local_ctor + ");";
							txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
								return true;
							}
						}
					} else if (recv.is_empty() && enclosing_type_open >= 0 && stmt_semi > 0) {
						// Unqualified set_name("...") inside a C++ Node subclass body (e.g. DefenderShip)
						int type_close =
							_find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
						if (type_close > enclosing_type_open) {
							Vector<int> sp_hits;
							_find_cpp_ident_hits(txt, "set_position", sp_hits);
							bool updated_in_type = false;
							int last_edit_off = stmt_semi;
							for (int k = sp_hits.size() - 1; k >= 0; k--) {
								int pos_idx = sp_hits[k];
								if (pos_idx < enclosing_type_open || pos_idx >= type_close) {
									continue;
								}
								int p = pos_idx + 12;
								while (p < type_close && txt[p] <= 32) {
									p++;
								}
								if (p >= type_close || txt[p] != '(') {
									continue;
								}
								int cp = _find_matching_cpp_delim(txt, p, '(', ')');
								if (cp < 0 || cp > type_close) {
									continue;
								}
								int edit_off = -1;
								if (_try_rewrite_best_vec_ctor_in_range(txt, p + 1, cp, p_is_3d,
										p_old_local, p_new_local, true, &edit_off)) {
									updated_in_type = true;
									last_edit_off = edit_off;
								}
							}
							if (!updated_in_type && pass == 0) {
								String indent = _cpp_line_indent_at(txt, stmt_start);
								String ins = "\n" + indent + "set_position(" + new_local_ctor + ");";
								txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
								updated_in_type = true;
								last_edit_off = stmt_semi + 2;
							}
							if (updated_in_type && _write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, last_edit_off);
								return true;
							}
						}
					}
				} else if (!outer_call.is_empty()) {
					// Pattern B: Builder/helper call taking "NodeName" alongside Vector3/Point2
					Vector<Pair<int, int>> cargs;
					_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
					int vec_arg_cnt = 0;
					for (int a = 0; a < cargs.size(); a++) {
						String as = txt.substr(cargs[a].first, cargs[a].second - cargs[a].first);
						if ((p_is_3d && as.begins_with("Vector3")) ||
							(!p_is_3d && (as.begins_with("Point2") || as.begins_with("Vector2")))) {
							vec_arg_cnt++;
						}
					}
					bool allow_sym = (vec_arg_cnt == 1 && outer_call != "add_box_mesh");
					int edit_off = -1;
					if (_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_local, p_new_local, allow_sym, &edit_off) ||
						_try_rewrite_best_vec_ctor_in_range(txt, hit_pos, outer_close_paren, p_is_3d,
							p_old_global, p_new_global, allow_sym, &edit_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
							return true;
						}
					}
					if (p_is_3d && outer_call == "add_box_mesh" && cargs.size() == 4 &&
						p_old_local.length() <= 0.38f) {
						txt = txt.substr(0, outer_close_paren) + ", " + new_local_ctor +
							  txt.substr(outer_close_paren);
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, outer_close_paren);
							return true;
						}
					}
				}

				// Pattern C: Factory helper function creating multiple instances (e.g. add_collectible_orb, add_rigid_crate, add_checkpoint)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					int best_call_idx = -1;
					float best_call_score = 1e18f;
					int best_call_open = -1;
					int best_call_close = -1;
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue; // Skip the helper function definition itself
						}
						String probe = txt;
						float sc = 1e18f;
						int dummy_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(
								probe, p + 1, cp, p_is_3d, p_old_local, p_new_local, false, &dummy_off, &sc)) {
							if (sc < best_call_score) {
								best_call_score = sc;
								best_call_idx = c;
								best_call_open = p;
								best_call_close = cp;
							}
						}
					}
					if (best_call_idx >= 0) {
						int edit_off = -1;
						if (_try_rewrite_best_vec_ctor_in_range(txt, best_call_open + 1,
								best_call_close, p_is_3d, p_old_local, p_new_local, false, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

bool _try_update_material_ident_color(String& r_txt, const String& p_mat_tail,
	const Color& p_old_col, const Color& p_new_col, bool p_require_old_match, int* r_edit_offset)
{
	if (p_mat_tail.is_empty()) {
		return false;
	}
	Vector<int> hits;
	_find_cpp_ident_hits(r_txt, p_mat_tail, hits);
	for (int h = 0; h < hits.size(); h++) {
		int p = hits[h] + p_mat_tail.length();
		while (p < r_txt.length() && r_txt[p] <= 32) {
			p++;
		}
		bool is_assign =
			(p < r_txt.length() && r_txt[p] == '=' && (p + 1 >= r_txt.length() || r_txt[p + 1] != '='));
		bool is_albedo = r_txt.substr(p, 13).begins_with("->set_albedo(") ||
						 r_txt.substr(p, 12).begins_with(".set_albedo(");
		if (!is_assign && !is_albedo) {
			continue;
		}
		int semi = _find_cpp_stmt_semicolon(r_txt, p);
		if (semi < 0) {
			continue;
		}
		if (_try_rewrite_color_ctor_in_range(
				r_txt, p, semi, p_old_col, p_new_col, p_require_old_match, r_edit_offset)) {
			return true;
		}
	}
	return false;
}

bool _sync_cpp_node_color_in_project(const String& p_project_dir, const String& p_open_file_path,
	const String& p_node_name, bool p_is_3d, const Vector3& p_node_local_pos,
	const Color& p_old_col, const Color& p_new_col, String* r_mod_file, int* r_mod_line)
{
	if (p_project_dir.is_empty() || p_node_name.is_empty() || p_node_name.begins_with("@")) {
		return false;
	}
	Vector<String> cpp_files;
	_collect_project_cpp_files(p_project_dir, p_open_file_path, cpp_files);
	if (cpp_files.is_empty()) {
		return false;
	}

	const String new_col_ctor = vformat("Color(%s, %s, %s, 1.0f)",
		_format_cpp_color_comp(p_new_col.r), _format_cpp_color_comp(p_new_col.g),
		_format_cpp_color_comp(p_new_col.b));

	for (int f = 0; f < cpp_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<int> lit_hits;
		_find_cpp_string_literal_hits(txt, p_node_name, false, lit_hits);
		if (lit_hits.is_empty()) {
			int us = p_node_name.rfind("_");
			if (us >= 3 && us + 1 < p_node_name.length()) {
				bool digs = true;
				for (int k = us + 1; k < p_node_name.length(); k++) {
					if (p_node_name[k] < '0' || p_node_name[k] > '9') {
						digs = false;
						break;
					}
				}
				if (digs) {
					_find_cpp_string_literal_hits(txt, p_node_name.substr(0, us), false, lit_hits);
				}
			}
		}
		if (lit_hits.is_empty()) {
			continue;
		}

		for (int h = 0; h < lit_hits.size(); h++) {
			int hit_pos = lit_hits[h];
			int stmt_start = 0;
			int outer_open_paren = -1;
			String outer_call;
			String enclosing_fn;
			int enclosing_block_open = -1;
			int enclosing_type_open = -1;
			_analyze_cpp_context_at(txt, hit_pos, stmt_start, outer_open_paren, outer_call,
				enclosing_fn, enclosing_block_open, enclosing_type_open);
			if (outer_open_paren < 0) {
				continue;
			}
			int outer_close_paren =
				_find_matching_cpp_delim(txt, outer_open_paren, '(', ')');
			if (outer_close_paren < 0) {
				continue;
			}
			int stmt_semi = _find_cpp_stmt_semicolon(txt, outer_close_paren + 1);

			if (outer_call != "set_name" && !outer_call.is_empty()) {
				int edit_off = -1;
				if (_try_rewrite_color_ctor_in_range(txt, outer_open_paren, outer_close_paren,
						p_old_col, p_new_col, false, &edit_off)) {
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
						return true;
					}
				}
				Vector<Pair<int, int>> cargs;
				_split_cpp_call_args(txt, outer_open_paren, outer_close_paren, cargs);
				for (int req = 1; req >= 0; req--) {
					for (int a = 0; a < cargs.size(); a++) {
						if (cargs[a].first <= hit_pos) {
							continue;
						}
						String tail = _extract_tail_field_ident(
							txt.substr(cargs[a].first, cargs[a].second - cargs[a].first));
						if (!tail.is_empty() &&
							_try_update_material_ident_color(
								txt, tail, p_old_col, p_new_col, req == 1, &edit_off)) {
							if (_write_updated_cpp_file(cpp_files[f], txt)) {
								if (r_mod_file) *r_mod_file = cpp_files[f];
								if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
								return true;
							}
						}
					}
				}
			} else if (outer_call == "set_name" && stmt_semi > 0) {
				String lhs = txt.substr(stmt_start, outer_open_paren - stmt_start).strip_edges();
				String recv;
				String op;
				if (lhs.ends_with("->set_name")) {
					recv = lhs.substr(0, lhs.length() - 10).strip_edges();
					op = "->";
				} else if (lhs.ends_with(".set_name")) {
					recv = lhs.substr(0, lhs.length() - 9).strip_edges();
					op = ".";
				}

				if (!recv.is_empty()) {
					int block_end = (enclosing_block_open >= 0)
										? _find_matching_cpp_delim(txt, enclosing_block_open, '{', '}')
										: txt.length();
					if (block_end < 0) {
						block_end = txt.length();
					}
					int scan_end = MIN(block_end, stmt_semi + 1500);
					const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
					for (int s = 0; s < 3; s++) {
						String pref = recv + op + csetters[s];
						int idx = txt.find(pref, stmt_semi + 1);
						if (idx >= 0 && idx < scan_end) {
							int semi = _find_cpp_stmt_semicolon(txt, idx);
							int edit_off = -1;
							if (semi > idx &&
								_try_rewrite_color_ctor_in_range(
									txt, idx, semi, p_old_col, p_new_col, false, &edit_off)) {
								if (_write_updated_cpp_file(cpp_files[f], txt)) {
									if (r_mod_file) *r_mod_file = cpp_files[f];
									if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
									return true;
								}
							}
						}
					}
					String mat_ov_pref = recv + op + "set_material_override";
					int mov_idx = txt.find(mat_ov_pref, stmt_semi + 1);
					if (mov_idx >= 0 && mov_idx < scan_end) {
						int p = mov_idx + mat_ov_pref.length();
						while (p < scan_end && txt[p] <= 32) {
							p++;
						}
						if (p < scan_end && txt[p] == '(') {
							int cp = _find_matching_cpp_delim(txt, p, '(', ')');
							if (cp > p) {
								String tail = _extract_tail_field_ident(txt.substr(p + 1, cp - p - 1));
								int edit_off = -1;
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
					// Check nearby sub-block material Color(...) matching old_col (e.g. RunnerCharacter3D -> player_body_mat)
					int nearby_off = -1;
					if (p_is_3d &&
						_try_rewrite_color_ctor_in_range(
							txt, stmt_semi + 1, MIN(block_end, stmt_semi + 950), p_old_col,
							p_new_col, true, &nearby_off)) {
						if (_write_updated_cpp_file(cpp_files[f], txt)) {
							if (r_mod_file) *r_mod_file = cpp_files[f];
							if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, nearby_off);
							return true;
						}
					}
				} else if (enclosing_type_open >= 0) {
					int type_close = _find_matching_cpp_delim(txt, enclosing_type_open, '{', '}');
					if (type_close > enclosing_type_open) {
						const char* csetters[3] = { "set_color", "set_self_modulate", "set_modulate" };
						for (int s = 0; s < 3; s++) {
							Vector<int> chits;
							_find_cpp_ident_hits(txt, csetters[s], chits);
							for (int k = 0; k < chits.size(); k++) {
								if (chits[k] >= enclosing_type_open && chits[k] < type_close) {
									int semi = _find_cpp_stmt_semicolon(txt, chits[k]);
									int edit_off = -1;
									if (semi > chits[k] &&
										_try_rewrite_color_ctor_in_range(
											txt, chits[k], semi, p_old_col, p_new_col, false, &edit_off)) {
										if (_write_updated_cpp_file(cpp_files[f], txt)) {
											if (r_mod_file) *r_mod_file = cpp_files[f];
											if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
											return true;
										}
									}
								}
							}
						}
					}
				}

				// Factory function callsite material match (e.g. add_rigid_crate / add_collectible_orb)
				if (!enclosing_fn.is_empty() && enclosing_fn != "voltaire_game_init") {
					Vector<int> fn_hits;
					_find_cpp_ident_hits(txt, enclosing_fn, fn_hits);
					for (int c = 0; c < fn_hits.size(); c++) {
						int p = fn_hits[c] + enclosing_fn.length();
						while (p < txt.length() && txt[p] <= 32) {
							p++;
						}
						if (p >= txt.length() || txt[p] != '(') {
							continue;
						}
						int cp = _find_matching_cpp_delim(txt, p, '(', ')');
						if (cp < 0) {
							continue;
						}
						int after = cp + 1;
						while (after < txt.length() && txt[after] <= 32) {
							after++;
						}
						if (after < txt.length() && txt[after] == '{') {
							continue;
						}
						String probe = txt;
						if (_try_rewrite_best_vec_ctor_in_range(probe, p + 1, cp, p_is_3d,
								p_node_local_pos, p_node_local_pos, false, nullptr)) {
							Vector<Pair<int, int>> fargs;
							_split_cpp_call_args(txt, p, cp, fargs);
							int edit_off = -1;
							for (int a = 0; a < fargs.size(); a++) {
								String tail = _extract_tail_field_ident(
									txt.substr(fargs[a].first, fargs[a].second - fargs[a].first));
								if (!tail.is_empty() &&
									_try_update_material_ident_color(
										txt, tail, p_old_col, p_new_col, false, &edit_off)) {
									if (_write_updated_cpp_file(cpp_files[f], txt)) {
										if (r_mod_file) *r_mod_file = cpp_files[f];
										if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, edit_off);
										return true;
									}
								}
							}
						}
					}
				}
				if (!p_is_3d) {
					// 2D CanvasItem without existing color call: insert set_self_modulate(Color(...))
					String indent = _cpp_line_indent_at(txt, stmt_start);
					String prefix = recv.is_empty() ? String() : (recv + op);
					String ins = "\n" + indent + prefix + "set_self_modulate(" + new_col_ctor + ");";
					txt = txt.substr(0, stmt_semi + 1) + ins + txt.substr(stmt_semi + 1);
					if (_write_updated_cpp_file(cpp_files[f], txt)) {
						if (r_mod_file) *r_mod_file = cpp_files[f];
						if (r_mod_line) *r_mod_line = _cpp_line_at_offset(txt, stmt_semi + 2);
						return true;
					}
				}
			}
		}
	}
	return false;
}
} // namespace

static void _apply_editor_cpp_sync_ui_feedback(
	const String& p_node_nm, const String& p_mod_file, int p_mod_line)
{
	if (!EditorUI::data || p_mod_file.is_empty()) {
		return;
	}
	EditorUI::Data* d = EditorUI::data;
	if (d->open_file_path == p_mod_file || d->open_file_path.is_empty()) {
		int prev_scroll = d->script_scroll_line;
		bool was_script_view = (d->view_mode == EditorUI::VIEW_SCRIPT);
		EditorUI::open_text_file(p_mod_file);
		d->caret_line = CLAMP(p_mod_line, 0, MAX(0, (int)d->script_lines.size() - 1));
		d->script_scroll_line = was_script_view
									? CLAMP(prev_scroll, 0, MAX(0, (int)d->script_lines.size() - 1))
									: MAX(0, d->caret_line - 6);
	}
	String prefix = "Auto-updated '" + p_node_nm + "' in res://";
	String msg = vformat("%s%s:%d", prefix, p_mod_file.get_file(), p_mod_line + 1);
	if (!d->logs.is_empty() && d->logs[d->logs.size() - 1].begins_with(prefix)) {
		d->logs.write[d->logs.size() - 1] = msg;
		std::get<8>(d->ui) = true;
	} else {
		EditorUI::add_log(msg);
	}
}

void EditorUI::sync_cpp_selected_node_position(Node* p_node, bool p_is_3d,
	const Vector3& p_old_local, const Vector3& p_new_local, const Vector3& p_old_global,
	const Vector3& p_new_global)
{
	if (!data || !p_node || data->project_path.is_empty()) {
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	String raw_nm = String(p_node->get_name());
	String mod_file;
	int mod_line = 0;
	if (_sync_cpp_node_position_in_project(data->project_path, data->open_file_path, raw_nm,
			p_is_3d, p_old_local, p_new_local, p_old_global, p_new_global, &mod_file, &mod_line)) {
		_apply_editor_cpp_sync_ui_feedback(raw_nm, mod_file, mod_line);
	}
}

void EditorUI::sync_cpp_selected_node_color(
	Node* p_node, const Color& p_old_col, const Color& p_new_col)
{
	if (!data || !p_node || data->project_path.is_empty()) {
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	String raw_nm = String(p_node->get_name());
	bool is_3d = (dynamic_cast<Node3D*>(p_node) != nullptr);
	Vector3 loc_pos;
	if (Node3D* n3 = dynamic_cast<Node3D*>(p_node)) {
		loc_pos = n3->get_position();
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(p_node)) {
		loc_pos = Vector3(n2->get_position().x, n2->get_position().y, 0.0f);
	}
	String mod_file;
	int mod_line = 0;
	if (_sync_cpp_node_color_in_project(data->project_path, data->open_file_path, raw_nm, is_3d,
			loc_pos, p_old_col, p_new_col, &mod_file, &mod_line)) {
		_apply_editor_cpp_sync_ui_feedback(raw_nm, mod_file, mod_line);
	}
}

bool EditorUI::_can_modify_selected_node()
{
	if (!data) {
		return false;
	}
	if (data->cpp_preview_active) {
		return data->selected_cpp_idx >= 0 &&
			   data->selected_cpp_idx < (int)data->cpp_nodes.size() &&
			   std::get<0>(data->cpp_nodes[data->selected_cpp_idx]) != nullptr;
	}
	return data->selected_entity_idx >= 0 &&
		   data->selected_entity_idx < (int)data->entities.size();
}

bool EditorUI::_can_delete_selected_node()
{
	if (!data || data->cpp_preview_active) {
		return false;
	}
	// Keep index 0 (Root) so scene always has a root node
	return data->selected_entity_idx > 0 &&
		   data->selected_entity_idx < (int)data->entities.size();
}

bool EditorUI::_can_build_game()
{
	return _host_supports_cpp_builds() && data && !data->playing && data->build_pid == 0 &&
		   !data->project_path.is_empty();
}

void EditorUI::add_log(const String& p_msg)
{
	if (!data) {
		return;
	}
	data->logs.push_back(p_msg);
	if (data->logs.size() > 64) {
		data->logs.remove_at(0);
	}
	std::get<8>(data->ui) = true;
}

void EditorUI::scan_project_files()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	data->files.clear();
	Ref<DirAccess> da = DirAccess::open(data->project_path);
	if (da.is_null()) {
		return;
	}

	LocalVector<FileEntry> dirs;
	LocalVector<FileEntry> regular;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != ".." && !item.begins_with(".")) {
			FileEntry fe;
			fe.first.first = item;
			fe.first.second = data->project_path.path_join(item);
			fe.second.first = da->current_is_dir();
			if (fe.second.first) {
				dirs.push_back(fe);
			}
			else {
				regular.push_back(fe);
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();

	for (uint32_t i = 0; i < dirs.size(); i++) {
		data->files.push_back(dirs[i]);
	}
	for (uint32_t i = 0; i < regular.size(); i++) {
		data->files.push_back(regular[i]);
	}
}

static String _resolve_editor_scene_file(const String& p_project_path, const VoltaireProjectFile& p_proj)
{
	String cfg_scene = String::utf8(p_proj.config.main_scene).strip_edges();
	if (cfg_scene.begins_with("res://")) {
		cfg_scene = cfg_scene.substr(6);
	}
	if (!cfg_scene.is_empty() && cfg_scene.ends_with(".vscn")) {
		String candidate = p_project_path.path_join(cfg_scene);
		if (FileAccess::exists(candidate)) {
			return candidate;
		}
	}
	return p_project_path.path_join("main.vscn");
}

static Ref<Texture2D> _load_editor_entity_texture(const String& p_project_path, const String& p_tex_res)
{
	if (p_tex_res.is_empty()) {
		return Ref<Texture2D>();
	}
	String rel = p_tex_res.begins_with("res://") ? p_tex_res.substr(6) : p_tex_res;
	String full = p_project_path.path_join(rel);
	if (!FileAccess::exists(full)) {
		full = ProjectSettings::globalize_path(p_tex_res);
	}
	if (!FileAccess::exists(full)) {
		return Ref<Texture2D>();
	}
	Ref<Image> img;
	img.instantiate();
	if (ImageLoader::load_image(full, img) != OK || img.is_null() || img->is_empty()) {
		return Ref<Texture2D>();
	}
	return ImageTexture::create_from_image(img);
}

void EditorUI::load_scene()
{
	if (!data) {
		return;
	}
	data->entities.clear();

	String scene_path = _resolve_editor_scene_file(data->project_path, data->project_data);
	if (FileAccess::exists(scene_path)) {
		Ref<FileAccess> fa = FileAccess::open(scene_path, FileAccess::READ);
		if (fa.is_valid()) {
			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with("#") || line.begins_with(";")) {
					continue;
				}
				Vector<String> parts = line.split("|");
				if (parts.size() >= 9) {
					SceneEntity ent = make_scene_entity();
					std::get<0>(ent) = parts[0];
					std::get<1>(ent) = parts[1];
					std::get<2>(ent) = Vector2(parts[2].to_float(), parts[3].to_float());
					std::get<3>(ent) =
						Size2(MAX(8.0f, parts[4].to_float()), MAX(8.0f, parts[5].to_float()));
					std::get<4>(ent) =
						Color(parts[6].to_float(), parts[7].to_float(), parts[8].to_float(), 1.0f);
					std::get<6>(ent) = Vector2(130.0f + 25.0f * (data->entities.size() % 3),
						95.0f + 20.0f * (data->entities.size() % 2));
					if (parts.size() >= 10 && !parts[9].strip_edges().is_empty()) {
						std::get<9>(ent) = parts[9].strip_edges();
						std::get<10>(ent) = _load_editor_entity_texture(data->project_path, std::get<9>(ent));
					}
					if (parts.size() >= 11 && !parts[10].strip_edges().is_empty()) {
						std::get<11>(ent) = parts[10].strip_edges();
					}
					data->entities.push_back(ent);
				}
			}
		}
	}

	if (data->entities.is_empty()) {
		SceneEntity root = make_scene_entity();
		std::get<0>(root) = "MainScene";
		std::get<1>(root) = "Node2D";
		std::get<2>(root) = Vector2(0.0f, 0.0f);
		std::get<3>(root) = Size2(48.0f, 48.0f);
		std::get<4>(root) = Color(0.55f, 0.65f, 0.78f, 1.0f);
		data->entities.push_back(root);

		SceneEntity player = make_scene_entity();
		std::get<0>(player) = "Player";
		std::get<1>(player) = "Sprite2D";
		std::get<2>(player) = Vector2(220.0f, 180.0f);
		std::get<3>(player) = Size2(96.0f, 96.0f);
		std::get<4>(player) = Color(0.0f, 0.75f, 0.95f, 1.0f);
		std::get<6>(player) = Vector2(170.0f, 125.0f);
		data->entities.push_back(player);

		SceneEntity platform = make_scene_entity();
		std::get<0>(platform) = "GroundPlatform";
		std::get<1>(platform) = "StaticBody2D";
		std::get<2>(platform) = Vector2(160.0f, 380.0f);
		std::get<3>(platform) = Size2(360.0f, 44.0f);
		std::get<4>(platform) = Color(0.22f, 0.78f, 0.55f, 1.0f);
		std::get<6>(platform) = Vector2(-95.0f, 65.0f);
		data->entities.push_back(platform);
	}

	data->selected_entity_idx = data->entities.size() > 1 ? 1 : 0;
	data->next_entity_serial = (int)data->entities.size();
	data->scene_dirty = false;
	data->zoom_2d_auto = true;
}

void EditorUI::save_scene()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	String scene_path = _resolve_editor_scene_file(data->project_path, data->project_data);
	Ref<FileAccess> fa = FileAccess::open(scene_path, FileAccess::WRITE);
	if (fa.is_null()) {
		add_log("ERROR: Could not write scene to " + scene_path);
		return;
	}
	fa->store_line("# Voltaire Scene v1");
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		const SceneEntity& e = data->entities[i];
		String base = vformat("%s|%s|%.1f|%.1f|%.1f|%.1f|%.3f|%.3f|%.3f",
			std::get<0>(e).replace("|", "_"), std::get<1>(e).replace("|", "_"),
			std::get<2>(e).x, std::get<2>(e).y, std::get<3>(e).x, std::get<3>(e).y,
			std::get<4>(e).r, std::get<4>(e).g, std::get<4>(e).b);
		if (!std::get<9>(e).is_empty() || !std::get<11>(e).is_empty()) {
			base += "|" + std::get<9>(e).replace("|", "_") + "|" + std::get<11>(e).replace("|", "_");
		}
		fa->store_line(base);
	}
	fa->close();
	data->scene_dirty = false;
	scan_project_files();
	add_log("Saved scene: res://" + scene_path.get_file() + " (" + itos(data->entities.size()) + " nodes)");
}

void EditorUI::open_text_file(const String& p_path)
{
	if (!data || p_path.is_empty() || !FileAccess::exists(p_path)) {
		return;
	}
	String lower_name = p_path.get_file().to_lower();
	if (lower_name.ends_with(".vltr")) {
		_open_project_settings();
		return;
	}
	if (lower_name.ends_with(".so") || lower_name.ends_with(".dll") ||
		lower_name.ends_with(".dylib") || lower_name.ends_with(".o") ||
		lower_name.ends_with(".a") || lower_name.ends_with(".spv") ||
		lower_name.ends_with(".pck") || lower_name.ends_with(".png") ||
		lower_name.ends_with(".jpg") || lower_name.ends_with(".jpeg") ||
		lower_name.ends_with(".webp") || lower_name.ends_with(".bmp") ||
		lower_name.ends_with(".tga") || lower_name.ends_with(".wav") ||
		lower_name.ends_with(".ogg") || lower_name.ends_with(".mp3") ||
		lower_name.ends_with(".ttf") || lower_name.ends_with(".otf")) {
		add_log("Binary file (not editable as text): res://" + p_path.get_file());
		return;
	}

	Error err = OK;
	Vector<uint8_t> raw = FileAccess::get_file_as_bytes(p_path, &err);
	if (err != OK) {
		add_log("Could not open file: " + p_path.get_file());
		return;
	}
	const uint8_t* ptr = raw.ptr();
	const int n = raw.size();
	for (int i = 0; i < n; i++) {
		if (ptr[i] == 0) {
			add_log("Binary file (not editable as text): res://" + p_path.get_file());
			return;
		}
	}

	data->script_lines.clear();
	if (n > 0) {
		String text = String::utf8((const char*)ptr, n);
		Vector<String> lines = text.split("\n", true);
		// Drop a trailing empty line after final '\n' to match line-based editor display.
		int count = lines.size();
		if (count > 1 && lines[count - 1].is_empty() && ptr[n - 1] == '\n') {
			count--;
		}
		for (int i = 0; i < count; i++) {
			data->script_lines.push_back(lines[i].trim_suffix("\r").replace("\t", "    "));
		}
	}
	if (data->script_lines.is_empty()) {
		data->script_lines.push_back("");
	}
	data->open_file_path = p_path;
	data->open_file_name = p_path.get_file();
	data->caret_line = 0;
	data->script_scroll_line = 0;
	data->script_dirty = false;
	std::get<8>(data->ui) = true;
}

void EditorUI::save_open_text_file()
{
	if (!data || data->open_file_path.is_empty()) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(data->open_file_path, FileAccess::WRITE);
	if (fa.is_null()) {
		add_log("ERROR: Failed to save " + data->open_file_name);
		return;
	}
	for (int i = 0; i < data->script_lines.size(); i++) {
		fa->store_line(data->script_lines[i]);
	}
	fa->close();
	data->script_dirty = false;
	add_log("Saved file: res://" + data->open_file_name);
}

void EditorUI::initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
	const String& p_project_name, bool p_start_playing)
{
	if (data) {
		return;
	}
	data = memnew(Data);
	data->project_path = p_project_path.simplify_path();
	if (data->project_path.begins_with("res://")) {
		Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		if (da.is_valid()) {
			data->project_path = da->get_current_dir();
		}
	}
	data->project_name =
		p_project_name.is_empty() ? UIDraw::read_project_name(data->project_path) : p_project_name;
	if (data->project_name.is_empty()) {
		data->project_name = "Voltaire Project";
	}
	if (!data->project_path.is_empty()) {
		ProjectSettings::setup(data->project_path, String(), false, false);
	}

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&EditorUI::handle_input_event);

	std::get<2>(data->inspector_name_field) = "Node";

	// Top toolbar buttons: [0]=< Project List, [1]=2D, [2]=3D, [3]=Script,
	// [4]=Project, [5]=+ Add Node, [6]=Save, [7]=Build, [8]=Play
	ui_buttons_add(data->top_buttons, "< Project List", &EditorUI::_back_to_project_list);
	ui_buttons_add(data->top_buttons, "2D", &EditorUI::_switch_view_2d, nullptr, false, true);
	ui_buttons_add(data->top_buttons, "3D", &EditorUI::_switch_view_3d);
	ui_buttons_add(data->top_buttons, "Script", &EditorUI::_switch_view_script);
	ui_buttons_add(data->top_buttons, "Project", &EditorUI::_open_project_settings);
	ui_buttons_add(data->top_buttons, "+ Add Node", &EditorUI::_add_node);
	ui_buttons_add(data->top_buttons, "Save", &EditorUI::_save_all);
	ui_buttons_add(data->top_buttons, "Build", &EditorUI::_build_game, &EditorUI::_can_build_game);
	ui_buttons_add(data->top_buttons, "Play", &EditorUI::_toggle_play, nullptr, true);

	// Dock & viewport utility buttons: [0]=+ Node, [1]=+ Script, [2]=Refresh, [3]=Reset View,
	// [4]=Clear Output, [5]=Focus Node, [6]=Cam Mode, [7]=Reload C++
	ui_buttons_add(data->dock_buttons, "+ Node", &EditorUI::_add_node);
	ui_buttons_add(data->dock_buttons, "+ Script", &EditorUI::_new_script_file);
	ui_buttons_add(data->dock_buttons, "Refresh", &EditorUI::_refresh_files);
	ui_buttons_add(data->dock_buttons, "Reset View", &EditorUI::_reset_camera_view);
	ui_buttons_add(data->dock_buttons, "Clear", &EditorUI::_clear_output);
	ui_buttons_add(data->dock_buttons, "Focus", &EditorUI::_focus_selected_node, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->dock_buttons, "Cam: Free", &EditorUI::_toggle_preview_camera_mode);
	ui_buttons_add(data->dock_buttons, "Reload", &EditorUI::_reload_cpp_preview);

	// Inspector buttons: [0..7]=pos/size nudges, [8]=Duplicate, [9]=Delete Node,
	// [10..11]=pos Z nudges, [12]=Focus Node, [13]=Find in C++
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_pos_x_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_pos_x_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_pos_y_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_pos_y_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_size_w_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_size_w_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"-10", &EditorUI::_nudge_size_h_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"+10", &EditorUI::_nudge_size_h_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"Duplicate", &EditorUI::_duplicate_selected_node, &EditorUI::_can_delete_selected_node);
	ui_buttons_add(data->inspector_buttons, 
		"Delete Node", &EditorUI::_delete_selected_node, &EditorUI::_can_delete_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"-0.5", &EditorUI::_nudge_pos_z_neg, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"+0.5", &EditorUI::_nudge_pos_z_pos, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"Focus Node", &EditorUI::_focus_selected_node, &EditorUI::_can_modify_selected_node);
	ui_buttons_add(data->inspector_buttons,
		"Find in C++", &EditorUI::_find_selected_in_cpp, &EditorUI::_can_modify_selected_node);
		// Project Settings modal buttons:
	// [0..1]=Width -/+, [2..3]=Height -/+, [4..5]=Physics Ticks -/+,
	// [6]=VSync, [7]=Resizable, [8]=Borderless, [9]=Use 3D, [10]=Cancel, [11]=Save & Close
	ui_buttons_add(data->ps_buttons, "-80", &EditorUI::_ps_width_dec);
	ui_buttons_add(data->ps_buttons, "+80", &EditorUI::_ps_width_inc);
	ui_buttons_add(data->ps_buttons, "-45", &EditorUI::_ps_height_dec);
	ui_buttons_add(data->ps_buttons, "+45", &EditorUI::_ps_height_inc);
	ui_buttons_add(data->ps_buttons, "-10", &EditorUI::_ps_ticks_dec);
	ui_buttons_add(data->ps_buttons, "+10", &EditorUI::_ps_ticks_inc);
	ui_buttons_add(data->ps_buttons, "VSync: ON", &EditorUI::_ps_toggle_vsync);
	ui_buttons_add(data->ps_buttons, "Resizable: ON", &EditorUI::_ps_toggle_resizable);
	ui_buttons_add(data->ps_buttons, "Borderless: OFF", &EditorUI::_ps_toggle_borderless);
	ui_buttons_add(data->ps_buttons, "3D Mode: OFF", &EditorUI::_ps_toggle_use_3d);
	ui_buttons_add(data->ps_buttons, "Cancel", &EditorUI::_close_project_settings);
	ui_buttons_add(data->ps_buttons, "Save & Close", &EditorUI::_save_project_settings, nullptr, true);

	std::get<2>(data->ps_name_field) = "Project Name";
	std::get<2>(data->ps_main_scene_field) = "res://main.vscn";

	vltr_project_init(&data->project_data, data->project_name.utf8().get_data(), "res://main.vscn");
	String proj_path = data->project_path.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_path, FileAccess::READ);
	if (fa.is_valid() && fa->get_length() >= (int64_t)sizeof(VoltaireProjectFile)) {
		VoltaireProjectFile loaded;
		fa->get_buffer((uint8_t*)&loaded, sizeof(VoltaireProjectFile));
		if (vltr_project_valid(&loaded)) {
			data->project_data = loaded;
			if (loaded.config.project_name[0] != '\0') {
				data->project_name = String::utf8(loaded.config.project_name);
			}
			if ((loaded.header.flags & PROJECT_FLAG_USE_3D) != 0) {
				data->view_mode = VIEW_3D;
			}
		}
	}

	// Inspector color swatches
	data->swatches.push_back({{Color(0.0f, 0.75f, 0.95f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.95f, 0.40f, 0.42f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.95f, 0.75f, 0.22f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.22f, 0.80f, 0.55f, 1.0f), Rect2()}, false});
	data->swatches.push_back({{Color(0.68f, 0.48f, 0.96f, 1.0f), Rect2()}, false});

	// Runtime preview toolbar buttons: [0]=Reset Sim, [1]=Open in Editor, [2]=Stop
	ui_buttons_add(data->runtime_buttons, "Reset Sim", &EditorUI::_reset_simulation);
	ui_buttons_add(data->runtime_buttons, "Open in Editor", &EditorUI::_stop_and_edit);
	ui_buttons_add(data->runtime_buttons, "Stop", &EditorUI::_toggle_play, nullptr, true);

	bool generated_build_helper = _ensure_project_build_script(data->project_path, data->project_name);
	bool generated_starter_cpp = false;
	if (!FileAccess::exists(_resolve_editor_scene_file(data->project_path, data->project_data))) {
		generated_starter_cpp = _ensure_project_starter_game_source(data->project_path, data->project_name);
	}
	load_scene();
	scan_project_files();

	// Preload the project's primary script or C++ module source so the Script tab shows real code immediately
	for (uint32_t i = 0; i < data->files.size(); i++) {
		if (!data->files[i].second.first) {
			String fn = data->files[i].first.first.to_lower();
			if (fn.ends_with(".vscript") || fn.ends_with(".cpp") || fn.ends_with(".gd")) {
				open_text_file(data->files[i].first.second);
				break;
			}
		}
	}

	add_log(vformat("Opened project '%s' (%s)", data->project_name, data->project_path));
	if (generated_build_helper) {
		add_log(String("Generated helper script: res://") + _primary_build_script_name());
	}
	if (generated_starter_cpp) {
		add_log(vformat("Generated starter module: res://game.cpp (compile with %s)",
			_primary_build_script_name()));
	}

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + (p_start_playing ? " (Running - ESC/F8 to Stop) - Voltaire" : " - Voltaire Editor"),
			DisplayServerEnums::MAIN_WINDOW_ID);
	}

	_initialized = true;
	if (p_start_playing) {
		data->launched_directly_to_play = true;
		start_play();
	} else {
		bool loaded_preview = refresh_cpp_preview(true);
		if (_host_supports_cpp_builds() && _is_project_cpp_build_stale(data->project_path)) {
			if (!loaded_preview) {
				add_log("Compiling C++ game module for live editor viewport preview...");
			} else {
				add_log(vformat("C++ source is newer than %s -- rebuilding preview...",
					_primary_game_module_relpath()));
			}
			_build_game();
		}
	}
	std::get<8>(data->ui) = false;
	if (!data->live_scenetree_active) {
		process_and_draw();
	}
}

void EditorUI::teardown_cpp_preview()
{
	if (!data) {
		return;
	}
	if (!data->cpp_preview_active && data->cpp_nodes.is_empty()) {
		SceneTree::set_editor_preview(false);
		return;
	}
	data->cpp_nodes.clear();
	data->editor_cam_3d = nullptr;
	data->game_cam_3d = nullptr;
	data->editor_fallback_light = nullptr;
	data->editor_fallback_env = nullptr;
	data->dragging_cpp_node_2d = false;
	data->cpp_preview_active = false;
	data->preview_vp_size = Size2i();

	if (std::get<0>(data->ui).is_valid()) {
		Renderer::viewport_set_parent_viewport(std::get<0>(data->ui), RID());
	}
	// Destroy runtime children BEFORE unloading libgame.so so C++ Node subclass destructors stay mapped!
	SceneTree::clear_runtime_children();
	GameModule::unload();
	SceneTree::clear_quit_request();
	SceneTree::set_editor_preview(false);

	if (Window* root = SceneTree::get_root()) {
		Renderer::viewport_set_disable_2d(root->get_viewport_rid(), false);
		Renderer::viewport_attach_to_screen(
			root->get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
		Renderer::viewport_set_active(root->get_viewport_rid(), false);
	}
}

static bool _node_has_visible_cpp_children(Node* p_node)
{
	if (!p_node) {
		return false;
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		Node* ch = p_node->get_child(i, false);
		if (!ch || _is_editor_preview_helper_node(ch)) {
			continue;
		}
		String nm = String(ch->get_name());
		if (!nm.begins_with("@")) {
			return true;
		}
		if (_node_has_visible_cpp_children(ch)) {
			return true;
		}
	}
	return false;
}

static void _collect_cpp_tree_entries(Node* p_node, Node* p_root, int p_depth,
	const HashSet<String>& p_expanded, LocalVector<EditorUI::CppNodeEntry>& r_out)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	String raw_name = String(p_node->get_name());
	const bool is_auto_unnamed = raw_name.begins_with("@");
	if (is_auto_unnamed && p_depth > 0) {
		// Fold auto-unnamed sub-parts (e.g. @CollisionShape3D@4) into their named parent
		for (int i = 0; i < p_node->get_child_count(false); i++) {
			_collect_cpp_tree_entries(p_node->get_child(i, false), p_root, p_depth, p_expanded, r_out);
		}
		return;
	}

	String type_lbl;
	Color badge_col;
	_describe_cpp_node(p_node, type_lbl, badge_col);
	String disp_name = is_auto_unnamed ? type_lbl : raw_name;
	const bool has_kids = _node_has_visible_cpp_children(p_node);
	String rel_path = _cpp_node_rel_path(p_node, p_root);

	r_out.push_back(EditorUI::CppNodeEntry(
		p_node, disp_name, type_lbl, p_depth, badge_col, Rect2(), Rect2(), false, has_kids));

	if (has_kids && p_expanded.has(rel_path)) {
		for (int i = 0; i < p_node->get_child_count(false); i++) {
			_collect_cpp_tree_entries(
				p_node->get_child(i, false), p_root, p_depth + 1, p_expanded, r_out);
		}
	}
}

void EditorUI::rebuild_cpp_node_list()
{
	if (!data) {
		return;
	}
	data->cpp_nodes.clear();
	Window* root = SceneTree::get_root();
	if (!root || !data->cpp_preview_active) {
		return;
	}
	for (int i = 0; i < root->get_child_count(false); i++) {
		_collect_cpp_tree_entries(
			root->get_child(i, false), root, 0, data->expanded_cpp_paths, data->cpp_nodes);
	}
	int matched_idx = -1;
	if (!data->selected_cpp_path.is_empty()) {
		for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
			if (_cpp_node_rel_path(std::get<0>(data->cpp_nodes[i]), root) == data->selected_cpp_path) {
				matched_idx = (int)i;
				break;
			}
		}
	}
	if (matched_idx >= 0) {
		data->selected_cpp_idx = matched_idx;
	} else if (!data->cpp_nodes.is_empty()) {
		data->selected_cpp_idx = CLAMP(data->selected_cpp_idx, 0, (int)data->cpp_nodes.size() - 1);
		data->selected_cpp_path =
			_cpp_node_rel_path(std::get<0>(data->cpp_nodes[data->selected_cpp_idx]), root);
	} else {
		data->selected_cpp_idx = 0;
	}
}

static void _scan_cpp_scene_capabilities(Node* p_node, Node* p_root,
	bool& r_has_3d, bool& r_has_2d, bool& r_has_light3d, bool& r_has_env3d,
	Camera3D*& r_game_cam, HashSet<String>& r_default_expanded, bool p_seed_expanded)
{
	if (!p_node || _is_editor_preview_helper_node(p_node)) {
		return;
	}
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(p_node)) {
		ci->queue_redraw();
		if (p_node != p_root) {
			r_has_2d = true;
		}
	}
	if (Camera3D* cam = dynamic_cast<Camera3D*>(p_node)) {
		r_has_3d = true;
		if (!r_game_cam || cam->is_current()) {
			r_game_cam = cam;
		}
	}
	if (dynamic_cast<Light3D*>(p_node)) {
		r_has_3d = true;
		r_has_light3d = true;
	}
	if (dynamic_cast<WorldEnvironment*>(p_node)) {
		r_has_3d = true;
		r_has_env3d = true;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		if (mi->get_mesh().is_valid()) {
			r_has_3d = true;
		}
	}
	if (p_seed_expanded && p_node != p_root) {
		// Expand container nodes by default; keep composite PhysicsBody2D/3D collapsed for a clean hierarchy
		if (!dynamic_cast<PhysicsBody3D*>(p_node) && !dynamic_cast<PhysicsBody2D*>(p_node)) {
			String rel = _cpp_node_rel_path(p_node, p_root);
			if (!rel.is_empty()) {
				r_default_expanded.insert(rel);
			}
		}
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		_scan_cpp_scene_capabilities(p_node->get_child(i, false), p_root, r_has_3d, r_has_2d,
			r_has_light3d, r_has_env3d, r_game_cam, r_default_expanded, p_seed_expanded);
	}
}

void EditorUI::sync_preview_camera_and_viewport(const Rect2& p_vp_rect)
{
	if (!data || !data->cpp_preview_active) {
		return;
	}
	Window* root = SceneTree::get_root();
	if (!root) {
		return;
	}

	Size2i target_sz;
	bool disable_2d = false;
	if (data->view_mode == VIEW_3D) {
		target_sz = Size2i(
			MAX(64, (int)Math::round(p_vp_rect.size.x - 2.0f)),
			MAX(64, (int)Math::round(p_vp_rect.size.y - 2.0f)));
		disable_2d = !data->use_game_cam_3d;
	} else {
		target_sz = Size2i(
			MAX(320, (int)data->project_data.config.window_width),
			MAX(240, (int)data->project_data.config.window_height));
		disable_2d = false;
	}

	if (target_sz != data->preview_vp_size) {
		data->preview_vp_size = target_sz;
		root->activate_offscreen_preview(target_sz, std::get<0>(data->ui));
	}
	Renderer::viewport_set_disable_2d(root->get_viewport_rid(), disable_2d);
	Renderer::viewport_set_update_mode(root->get_viewport_rid(), RSE::VIEWPORT_UPDATE_ONCE);

	if (data->editor_cam_3d && data->editor_cam_3d->is_inside_tree()) {
		const bool want_game_cam = (data->view_mode == VIEW_2D) || data->use_game_cam_3d;
		if (want_game_cam && data->game_cam_3d && data->game_cam_3d->is_inside_tree()) {
			if (!data->game_cam_3d->is_current()) {
				data->game_cam_3d->make_current();
			}
		} else {
			if (data->view_mode == VIEW_3D) {
				data->use_game_cam_3d = false;
			}
			const float dist = CLAMP(data->orbit_distance, 0.8f, 300.0f);
			const float cp = Math::cos(data->orbit_pitch);
			Vector3 offset(
				Math::sin(data->orbit_yaw) * cp * dist,
				Math::sin(data->orbit_pitch) * dist,
				Math::cos(data->orbit_yaw) * cp * dist);
			Vector3 cam_pos = data->orbit_target_3d + offset;
			data->editor_cam_3d->look_at_from_position(cam_pos, data->orbit_target_3d);
			if (!data->editor_cam_3d->is_current()) {
				data->editor_cam_3d->make_current();
			}
		}
	}
}

bool EditorUI::refresh_cpp_preview(bool p_reset_camera)
{
	if (!data || data->playing || data->project_path.is_empty()) {
		return false;
	}
	Window* root = SceneTree::get_root();
	if (!root) {
		return false;
	}

	const bool first_seed = data->expanded_cpp_paths.is_empty();
	teardown_cpp_preview();

	if (!GameModule::try_autoload_for_project(data->project_path)) {
		return false;
	}

	const float* cc = data->project_data.config.clear_color;
	Renderer::set_default_clear_color(Color(cc[0], cc[1], cc[2], cc[3]));

	SceneTree::set_editor_preview(true);
	Size2i init_sz(
		MAX(320, (int)data->project_data.config.window_width),
		MAX(240, (int)data->project_data.config.window_height));
	data->preview_vp_size = init_sz;
	root->activate_offscreen_preview(init_sz, std::get<0>(data->ui));

	GameModule::initialize_root(root);
	SceneTree::clear_quit_request();

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}

	data->cpp_preview_active = true;
	data->cpp_has_3d_content = false;
	data->cpp_has_2d_content = false;
	data->game_cam_3d = nullptr;
	bool has_light3d = false;
	bool has_env3d = false;
	for (int i = 0; i < root->get_child_count(false); i++) {
		_scan_cpp_scene_capabilities(root->get_child(i, false), root, data->cpp_has_3d_content,
			data->cpp_has_2d_content, has_light3d, has_env3d, data->game_cam_3d,
			data->expanded_cpp_paths, first_seed);
	}

	if (!has_env3d) {
		Ref<Environment> fenv;
		fenv.instantiate();
		fenv->set_background(Environment::BG_COLOR);
		fenv->set_bg_color(Color(cc[0], cc[1], cc[2], 1.0f));
		fenv->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
		fenv->set_ambient_light_color(Color(0.62f, 0.70f, 0.84f, 1.0f));
		fenv->set_ambient_light_energy(0.75f);
		data->editor_fallback_env = memnew(WorldEnvironment);
		data->editor_fallback_env->set_name(k_editor_preview_env_name);
		data->editor_fallback_env->set_environment(fenv);
		root->add_child(data->editor_fallback_env);
	}
	if (!has_light3d) {
		data->editor_fallback_light = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
		data->editor_fallback_light->set_name(k_editor_preview_light_name);
		data->editor_fallback_light->set_color(Color(1.0f, 0.97f, 0.92f, 1.0f));
		data->editor_fallback_light->set_param(Light3D::PARAM_ENERGY, 1.25f);
		data->editor_fallback_light->look_at_from_position(
			Vector3(10.0f, 18.0f, 12.0f), Vector3(0.0f, 0.0f, 0.0f));
		root->add_child(data->editor_fallback_light);
	}

	data->editor_cam_3d = memnew(Camera3D);
	data->editor_cam_3d->set_name(k_editor_preview_cam_name);
	float fov = 66.0f;
	float znear = 0.1f;
	float zfar = 450.0f;
	if (data->game_cam_3d) {
		fov = CLAMP((float)data->game_cam_3d->get_fov(), 30.0f, 110.0f);
		znear = MAX(0.05f, (float)data->game_cam_3d->get_near());
		zfar = MAX(200.0f, (float)data->game_cam_3d->get_far());
	}
	data->editor_cam_3d->set_perspective(fov, znear, zfar);
	root->add_child(data->editor_cam_3d);

	if (p_reset_camera) {
		if (data->cpp_has_3d_content && (data->project_data.header.flags & PROJECT_FLAG_USE_3D) != 0) {
			data->view_mode = VIEW_3D;
		} else if (data->cpp_has_3d_content && !data->cpp_has_2d_content) {
			data->view_mode = VIEW_3D;
		}
		if (data->game_cam_3d) {
			Transform3D gxf = data->game_cam_3d->get_global_transform();
			Vector3 gpos = gxf.origin;
			Vector3 gback = gxf.basis.get_column(2).normalized();
			float dist = 11.5f;
			data->orbit_target_3d = gpos - gback * dist;
			data->orbit_distance = dist;
			data->orbit_pitch = CLAMP(std::asin(CLAMP(gback.y, -0.98f, 0.98f)), -1.35f, 1.35f);
			data->orbit_yaw = std::atan2(gback.x, gback.z);
		} else {
			data->orbit_target_3d = Vector3(0.0f, 2.0f, 0.0f);
			data->orbit_distance = 16.0f;
			data->orbit_yaw = 0.62f;
			data->orbit_pitch = 0.38f;
		}
		data->default_orbit_target_3d = data->orbit_target_3d;
		data->default_orbit_distance = data->orbit_distance;
		data->default_orbit_yaw = data->orbit_yaw;
		data->default_orbit_pitch = data->orbit_pitch;
	}

	rebuild_cpp_node_list();
	if (p_reset_camera && data->cpp_nodes.size() > 1) {
		// Default-select the first meaningful child node rather than the outer world container
		data->selected_cpp_idx = 1;
		data->selected_cpp_path =
			_cpp_node_rel_path(std::get<0>(data->cpp_nodes[1]), root);
	}
	data->preview_settle_frames = 3;
	std::get<8>(data->ui) = true;
	return true;
}

static void _draw_fallback_editor_entity_node(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x > 0.0f && sz.y > 0.0f) {
		p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

void EditorUI::start_play()
{
	if (!data) {
		return;
	}
	if (data->playing) {
		stop_play();
		return;
	}
	if (data->build_pid != 0) {
		data->play_after_build = true;
		add_log("Build in progress -- will launch Play automatically once build finishes.");
		return;
	}

	if (!data->project_path.is_empty()) {
		ProjectSettings::setup(data->project_path, String(), false, false);
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	if (data->scene_dirty) {
		save_scene();
	}
	if (!data->launched_directly_to_play && _is_project_cpp_build_stale(data->project_path)) {
		data->play_after_build = true;
		_build_game();
		if (data->build_pid != 0) {
			add_log("Rebuilding updated C++ source before launching Play...");
			return;
		}
		data->play_after_build = false;
	}

	teardown_cpp_preview();
	SceneTree::set_editor_preview(false);

	const float* cc = data->project_data.config.clear_color;
	Renderer::set_default_clear_color(Color(cc[0], cc[1], cc[2], cc[3]));

	Window* root = SceneTree::get_root();
	if (root) {
		if (std::get<0>(data->ui).is_valid()) {
			Renderer::viewport_attach_to_screen(
				std::get<0>(data->ui), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
			Renderer::viewport_set_active(std::get<0>(data->ui), false);
		}

		Size2i run_size = std::get<3>(data->ui);
		if (DisplayServer::is_initialized()) {
			Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
			if (ds_sz.x > 0 && ds_sz.y > 0) {
				run_size = ds_sz;
			}
		}

		SceneTree::clear_quit_request();
		SceneTree::clear_runtime_children();
		root->activate_standalone_viewport(run_size);

		bool loaded_native = GameModule::try_autoload_for_project(data->project_path);
		if (loaded_native) {
			GameModule::initialize_root(root);
			add_log("Running native C++ GameModule (ESC or F8 to stop).");
		} else {
			if (_project_has_cpp_sources(data->project_path)) {
				add_log(vformat("Note: C++ source found without %s. Run %s to compile native module.",
					_primary_game_module_relpath(), _primary_build_script_name()));
			}
			String scene_file = _resolve_editor_scene_file(data->project_path, data->project_data);
			int spawned = SceneTree::load_vscn_scene(scene_file, root);
			if (spawned <= 0) {
				// Instantiate unsaved default editor entities into live SceneTree nodes
				Node2D* container = memnew(Node2D);
				container->set_name("MainScene");
				root->add_child(container);
				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					Point2 center = std::get<2>(e) + std::get<3>(e) * 0.5f;
					String tname = std::get<1>(e);
					if (tname == "StaticBody2D" || tname == "RigidBody2D") {
						PhysicsBody2D* b = memnew(PhysicsBody2D(
							tname == "RigidBody2D" ? PhysicsBody2D::MODE_RIGID : PhysicsBody2D::MODE_STATIC));
						b->set_name(std::get<0>(e));
						b->set_position(center);
						CollisionShape2D* cs = memnew(CollisionShape2D);
						Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
						sh->set_size(std::get<3>(e));
						cs->set_shape(sh);
						b->add_child(cs);
						b->set_custom_draw_size(std::get<3>(e));
						b->set_self_modulate(std::get<4>(e));
						b->draw_callback = &_draw_fallback_editor_entity_node;
						container->add_child(b);
						b->queue_redraw();
					} else {
						Node2D* n = memnew(Node2D);
						n->set_name(std::get<0>(e));
						n->set_position(center);
						n->set_custom_draw_size(std::get<3>(e));
						n->set_self_modulate(std::get<4>(e));
						n->draw_callback = &_draw_fallback_editor_entity_node;
						n->set_script_source(vformat("velocity %.1f %.1f\nbounce_bounds 32 32 %d %d\n",
							std::get<6>(e).x, std::get<6>(e).y,
							MAX(128, run_size.x - 32), MAX(128, run_size.y - 32)));
						container->add_child(n);
						n->queue_redraw();
					}
				}
			}
			add_log("Running live SceneTree scene (ESC or F8 to stop).");
		}

		data->playing = true;
		data->live_scenetree_active = true;
		data->play_time = 0.0;
		if (DisplayServer::is_initialized()) {
			DisplayServer::window_set_title(
				data->project_name + " (Running - ESC/F8 to Stop) - Voltaire",
				DisplayServerEnums::MAIN_WINDOW_ID);
		}
		return;
	}
}

void EditorUI::stop_play()
{
	if (!data) {
		return;
	}
	if (data->live_scenetree_active) {
		SceneTree::clear_runtime_children();
		GameModule::unload();
		SceneTree::clear_quit_request();
		if (Window* root = SceneTree::get_root()) {
			Renderer::viewport_attach_to_screen(
				root->get_viewport_rid(), Rect2(), DisplayServerEnums::INVALID_WINDOW_ID);
			Renderer::viewport_set_active(root->get_viewport_rid(), false);
		}
		data->live_scenetree_active = false;
	}
	data->playing = false;

	if (data->launched_directly_to_play) {
		data->pending_return_to_pm = true;
		return;
	}

	if (std::get<0>(data->ui).is_valid()) {
		ui_ctx_sync_window_size(data->ui);
		Renderer::viewport_set_size(std::get<0>(data->ui), std::get<3>(data->ui).x, std::get<3>(data->ui).y);
		Renderer::viewport_set_active(std::get<0>(data->ui), true);
		Renderer::viewport_attach_to_screen(std::get<0>(data->ui),
			Rect2(0, 0, std::get<3>(data->ui).x, std::get<3>(data->ui).y),
			DisplayServerEnums::MAIN_WINDOW_ID);
	}
	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}
	refresh_cpp_preview(false);
	add_log("Stopped live game session.");
	std::get<8>(data->ui) = true;
	process_and_draw();
}

void EditorUI::handle_input_event(const InputEvent& p_event)
{
	if (!data || p_event.is_null()) {
		return;
	}
	if (data->playing && data->live_scenetree_active) {
		ui_ctx_forward_input(data->ui, p_event, &EditorUI::handle_input_event);
	}

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		Point2 prev_mouse = std::get<4>(data->ui);
		std::get<4>(data->ui) = p_event.mouse_motion.position;
		Vector2 delta = std::get<4>(data->ui) - prev_mouse;

		if (data->playing) {
			if (ui_buttons_update_hover(data->runtime_buttons, std::get<4>(data->ui))) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->show_project_settings) {
			if (std::get<6>(data->ps_name_field)) {
				if (ui_tf_handle_mouse_motion(data->ps_name_field, p_event, std::get<5>(data->ui), 13)) {
					std::get<8>(data->ui) = true;
				}
				return;
			}
			if (std::get<6>(data->ps_main_scene_field)) {
				if (ui_tf_handle_mouse_motion(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13)) {
					std::get<8>(data->ui) = true;
				}
				return;
			}
			if (ui_buttons_update_hover(data->ps_buttons, std::get<4>(data->ui))) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (std::get<6>(data->inspector_name_field)) {
			if (ui_tf_handle_mouse_motion(data->inspector_name_field, p_event, std::get<5>(data->ui), 13)) {
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
			if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
				Point2 new_gp = ((std::get<4>(data->ui) - vp_origin - data->drag_cpp_offset_2d) / z).round();
				n2->set_global_position(new_gp);
				n2->queue_redraw();
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->dragging_node_2d && !data->cpp_preview_active && _can_modify_selected_node()) {
			const float z = MAX(0.15f, data->zoom_2d);
			Vector2 vp_origin =
				data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			SceneEntity& ent = data->entities[data->selected_entity_idx];
			std::get<2>(ent) =
				((std::get<4>(data->ui) - vp_origin - data->drag_node_offset) / z).round();
			data->scene_dirty = true;
			std::get<8>(data->ui) = true;
			return;
		}

		if (data->panning_viewport) {
			if (data->view_mode == VIEW_2D) {
				data->pan_2d += delta;
				std::get<8>(data->ui) = true;
			}
			else if (data->view_mode == VIEW_3D) {
				if (data->use_game_cam_3d && data->game_cam_3d) {
					Transform3D gxf = data->game_cam_3d->get_global_transform();
					Vector3 gback = gxf.basis.get_column(2).normalized();
					data->orbit_distance = 11.5f;
					data->orbit_target_3d = gxf.origin - gback * data->orbit_distance;
					data->orbit_pitch = CLAMP(std::asin(CLAMP(gback.y, -0.98f, 0.98f)), -1.35f, 1.35f);
					data->orbit_yaw = std::atan2(gback.x, gback.z);
					data->use_game_cam_3d = false;
				}
				if (data->panning_3d_target || p_event.is_shift_pressed()) {
					float pan_scale = MAX(0.003f, data->orbit_distance * 0.0018f);
					float cy = Math::cos(data->orbit_yaw);
					float sy = Math::sin(data->orbit_yaw);
					float cp = Math::cos(data->orbit_pitch);
					float sp = Math::sin(data->orbit_pitch);
					Vector3 cam_right(cy, 0.0f, -sy);
					Vector3 cam_up(-sy * sp, cp, -cy * sp);
					data->orbit_target_3d -= cam_right * (delta.x * pan_scale);
					data->orbit_target_3d += cam_up * (delta.y * pan_scale);
				} else {
					data->orbit_yaw -= delta.x * 0.0085f;
					data->orbit_pitch = CLAMP(data->orbit_pitch + delta.y * 0.0085f, -1.42f, 1.42f);
				}
				std::get<8>(data->ui) = true;
			}
			return;
		}

		bool changed = false;
		changed |= ui_buttons_update_hover(data->top_buttons, std::get<4>(data->ui));
		changed |= ui_buttons_update_hover(data->dock_buttons, std::get<4>(data->ui));
		changed |= ui_buttons_update_hover(data->inspector_buttons, std::get<4>(data->ui));

		for (uint32_t i = 0; i < data->swatches.size(); i++) {
			bool h = data->swatches[i].first.second.has_point(std::get<4>(data->ui));
			if (data->swatches[i].second != h) {
				data->swatches[i].second = h;
				changed = true;
			}
		}
		if (data->cpp_preview_active) {
			for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
				bool h = std::get<5>(data->cpp_nodes[i]).has_point(std::get<4>(data->ui));
				if (std::get<7>(data->cpp_nodes[i]) != h) {
					std::get<7>(data->cpp_nodes[i]) = h;
					changed = true;
				}
			}
		} else {
			for (uint32_t i = 0; i < data->entities.size(); i++) {
				bool h = std::get<7>(data->entities[i]).has_point(std::get<4>(data->ui));
				if (std::get<8>(data->entities[i]) != h) {
					std::get<8>(data->entities[i]) = h;
					changed = true;
				}
			}
		}
		for (uint32_t i = 0; i < data->files.size(); i++) {
			bool h = data->files[i].second.second.first.has_point(std::get<4>(data->ui));
			if (data->files[i].second.second.second != h) {
				data->files[i].second.second.second = h;
				changed = true;
			}
		}
		if (changed) {
			std::get<8>(data->ui) = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		std::get<4>(data->ui) = p_event.mouse_button.position;

		if (data->show_project_settings) {
			if (btn != MouseButton::LEFT) {
				return;
			}
			if (is_pressed) {
				if (ui_buttons_press(data->ps_buttons, std::get<4>(data->ui))) {
					std::get<8>(data->ui) = true;
					return;
				}
				if (ui_tf_has_point(data->ps_name_field, std::get<4>(data->ui))) {
					data->focus_field = FOCUS_PS_NAME;
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, std::get<5>(data->ui), 13);
					std::get<8>(data->ui) = true;
					return;
				}
				if (ui_tf_has_point(data->ps_main_scene_field, std::get<4>(data->ui))) {
					data->focus_field = FOCUS_PS_MAIN_SCENE;
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13);
					std::get<8>(data->ui) = true;
					return;
				}
				data->focus_field = FOCUS_NONE;
				std::get<8>(data->ui) = true;
			}
			else {
				if (std::get<6>(data->ps_name_field)) {
					ui_tf_handle_mouse_button(data->ps_name_field, p_event, std::get<5>(data->ui), 13);
				}
				if (std::get<6>(data->ps_main_scene_field)) {
					ui_tf_handle_mouse_button(data->ps_main_scene_field, p_event, std::get<5>(data->ui), 13);
				}
				void (*to_call)() = ui_buttons_release(data->ps_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Scroll wheel in SCENE dock, FILESYSTEM dock, 2D/3D Viewport zoom, or Script view
		if (is_pressed && !data->playing && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
			const int step_dir = (btn == MouseButton::WHEEL_UP) ? -1 : 1;
			if (data->scene_dock_rect.has_point(std::get<4>(data->ui))) {
				int total_rows = data->cpp_preview_active ? (int)data->cpp_nodes.size() : (int)data->entities.size();
				int max_sc = MAX(0, total_rows - 4);
				data->scene_scroll_idx = CLAMP(data->scene_scroll_idx + step_dir * 2, 0, max_sc);
				std::get<8>(data->ui) = true;
				return;
			}
			if (data->fs_dock_rect.has_point(std::get<4>(data->ui))) {
				int max_sc = MAX(0, (int)data->files.size() - 4);
				data->fs_scroll_idx = CLAMP(data->fs_scroll_idx + step_dir * 2, 0, max_sc);
				std::get<8>(data->ui) = true;
				return;
			}
			if (data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				if (data->view_mode == VIEW_2D) {
					data->zoom_2d_auto = false;
					data->zoom_2d = CLAMP(data->zoom_2d * (btn == MouseButton::WHEEL_UP ? 1.12f : 0.89f), 0.2f, 3.0f);
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					if (data->use_game_cam_3d && data->game_cam_3d) {
						Transform3D gxf = data->game_cam_3d->get_global_transform();
						Vector3 gback = gxf.basis.get_column(2).normalized();
						data->orbit_distance = 11.5f;
						data->orbit_target_3d = gxf.origin - gback * data->orbit_distance;
						data->orbit_pitch = CLAMP(std::asin(CLAMP(gback.y, -0.98f, 0.98f)), -1.35f, 1.35f);
						data->orbit_yaw = std::atan2(gback.x, gback.z);
						data->use_game_cam_3d = false;
					}
					data->orbit_distance = CLAMP(
						data->orbit_distance * (btn == MouseButton::WHEEL_UP ? 0.86f : 1.16f), 1.0f, 240.0f);
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_SCRIPT) {
					int max_sc = MAX(0, (int)data->script_lines.size() - 5);
					data->script_scroll_line = CLAMP(data->script_scroll_line + step_dir * 3, 0, max_sc);
					std::get<8>(data->ui) = true;
					return;
				}
			}
		}

		// Right or middle mouse drag pans 2D / orbits or pans 3D
		if (btn == MouseButton::RIGHT || btn == MouseButton::MIDDLE) {
			if (!data->playing && is_pressed &&
				data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				data->panning_viewport = true;
				data->panning_3d_target = (btn == MouseButton::MIDDLE) || p_event.is_shift_pressed();
			}
			else if (!is_pressed) {
				data->panning_viewport = false;
				data->panning_3d_target = false;
			}
			return;
		}

		if (btn != MouseButton::LEFT) {
			return;
		}

		if (data->playing) {
			if (is_pressed) {
				bool hit_btn = ui_buttons_press(data->runtime_buttons, std::get<4>(data->ui));
				// Clicking in the runtime arena gives moving entities an interactive bounce impulse
				if (!hit_btn && data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
					for (uint32_t i = 1; i < data->entities.size(); i++) {
						std::get<6>(data->entities[i]) =
							Vector2(-std::get<6>(data->entities[i]).y * 1.05f,
								std::get<6>(data->entities[i]).x * 1.05f);
					}
				}
				std::get<8>(data->ui) = true;
			}
			else {
				void (*to_call)() = ui_buttons_release(data->runtime_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_call) {
					to_call();
				}
			}
			return;
		}

		// Editor Mode Left Click
		if (is_pressed) {
			bool hit_btn = false;
			hit_btn |= ui_buttons_press(data->top_buttons, std::get<4>(data->ui));
			hit_btn |= ui_buttons_press(data->dock_buttons, std::get<4>(data->ui));
			hit_btn |= ui_buttons_press(data->inspector_buttons, std::get<4>(data->ui));
			if (hit_btn) {
				std::get<8>(data->ui) = true;
				return;
			}

			// Inspector node name box focus
			if (!data->cpp_preview_active &&
				ui_tf_has_point(data->inspector_name_field, std::get<4>(data->ui)) &&
				_can_modify_selected_node()) {
				const String& nm = std::get<0>(data->entities[data->selected_entity_idx]);
				if (data->focus_field != FOCUS_NODE_NAME || std::get<1>(data->inspector_name_field) != nm) {
					ui_tf_set_text(data->inspector_name_field, nm);
				}
				data->focus_field = FOCUS_NODE_NAME;
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, std::get<5>(data->ui), 13);
				std::get<8>(data->ui) = true;
				return;
			}

			// Color swatches
			if (_can_modify_selected_node()) {
				for (uint32_t i = 0; i < data->swatches.size(); i++) {
					if (data->swatches[i].first.second.has_point(std::get<4>(data->ui))) {
						const Color chosen = data->swatches[i].first.first;
						if (data->cpp_preview_active) {
							CppNodeEntry& cent = data->cpp_nodes[data->selected_cpp_idx];
							Node* cn = std::get<0>(cent);
							Color old_col = std::get<4>(cent);
							std::get<4>(cent) = chosen;
							if (dynamic_cast<Node3D*>(cn)) {
								_apply_node3d_material_color(cn, chosen);
							} else if (CanvasItem* citem = dynamic_cast<CanvasItem*>(cn)) {
								citem->set_self_modulate(chosen);
								citem->queue_redraw();
							}
							sync_cpp_selected_node_color(cn, old_col, chosen);
						} else {
							std::get<4>(data->entities[data->selected_entity_idx]) = chosen;
							data->scene_dirty = true;
						}
						std::get<8>(data->ui) = true;
						return;
					}
				}
			}

			// Scene Tree rows
			if (data->cpp_preview_active) {
				Window* root = SceneTree::get_root();
				for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
					CppNodeEntry& cent = data->cpp_nodes[i];
					if (std::get<8>(cent) && std::get<6>(cent).has_point(std::get<4>(data->ui))) {
						String rel = _cpp_node_rel_path(std::get<0>(cent), root);
						if (data->expanded_cpp_paths.has(rel)) {
							data->expanded_cpp_paths.erase(rel);
						} else {
							data->expanded_cpp_paths.insert(rel);
						}
						rebuild_cpp_node_list();
						std::get<8>(data->ui) = true;
						return;
					}
					if (std::get<5>(cent).has_point(std::get<4>(data->ui))) {
						bool was_sel = ((int)i == data->selected_cpp_idx);
						data->selected_cpp_idx = (int)i;
						data->selected_cpp_path = _cpp_node_rel_path(std::get<0>(cent), root);
						data->focus_field = FOCUS_NONE;
						if (was_sel || p_event.mouse_button.double_click) {
							_focus_selected_node();
						}
						std::get<8>(data->ui) = true;
						return;
					}
				}
			} else {
				for (uint32_t i = 0; i < data->entities.size(); i++) {
					if (std::get<7>(data->entities[i]).has_point(std::get<4>(data->ui))) {
						data->selected_entity_idx = (int)i;
						data->focus_field = FOCUS_NONE;
						std::get<8>(data->ui) = true;
						return;
					}
				}
			}

			// FileSystem rows
			for (uint32_t i = 0; i < data->files.size(); i++) {
				if (data->files[i].second.second.first.has_point(std::get<4>(data->ui))) {
					data->selected_file_idx = (int)i;
					if (!data->files[i].second.first) {
						String fname = data->files[i].first.first;
						if (fname.to_lower().ends_with(".vltr")) {
							_open_project_settings();
							add_log("Opened Project Settings (res://" + fname + ")");
						} else {
							String prev_open = data->open_file_path;
							open_text_file(data->files[i].first.second);
							if (data->open_file_path == data->files[i].first.second) {
								_switch_view_script();
								if (prev_open != data->open_file_path) {
									add_log("Opened res://" + fname);
								}
							}
						}
					}
					else {
						add_log("Folder: res://" + data->files[i].first.first + "/");
					}
					std::get<8>(data->ui) = true;
					return;
				}
			}

			// Center Viewport click
			if (data->center_viewport_rect.has_point(std::get<4>(data->ui))) {
				if (data->view_mode == VIEW_SCRIPT) {
					data->focus_field = FOCUS_SCRIPT_EDITOR;
					int clicked_row = data->script_scroll_line +
									  (int)((std::get<4>(data->ui).y -
												(data->center_viewport_rect.position.y + 38.0f)) /
											22.0f);
					if (!data->script_lines.is_empty()) {
						data->caret_line =
							CLAMP(clicked_row, 0, (int)data->script_lines.size() - 1);
					}
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_2D) {
					data->focus_field = FOCUS_NONE;
					const float z = MAX(0.15f, data->zoom_2d);
					Vector2 vp_origin =
						data->center_viewport_rect.position + Vector2(20.0f, 36.0f) + data->pan_2d;
					if (data->cpp_preview_active) {
						const Size2 canvas_sz(
							MAX(320.0f, (float)data->project_data.config.window_width),
							MAX(240.0f, (float)data->project_data.config.window_height));
						Window* root = SceneTree::get_root();
						int best_idx = -1;
						float best_area = 1e18f;
						for (int i = (int)data->cpp_nodes.size() - 1; i >= 0; i--) {
							Node* cn = std::get<0>(data->cpp_nodes[i]);
							Rect2 local_r;
							if (!_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
								continue;
							}
							float area = local_r.size.x * local_r.size.y;
							if (area >= canvas_sz.x * canvas_sz.y * 0.85f) {
								continue; // Skip full-screen backdrop container on click-pick
							}
							Rect2 screen_r(vp_origin + local_r.position * z, local_r.size * z);
							if (screen_r.has_point(std::get<4>(data->ui)) && area < best_area) {
								best_area = area;
								best_idx = i;
							}
						}
						if (best_idx >= 0) {
							data->selected_cpp_idx = best_idx;
							Node* sel_n = std::get<0>(data->cpp_nodes[best_idx]);
							data->selected_cpp_path = _cpp_node_rel_path(sel_n, root);
							if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
								data->dragging_cpp_node_2d = true;
								data->drag_cpp_start_local_2d = n2->get_position();
								data->drag_cpp_start_global_2d = n2->get_global_position();
								data->drag_cpp_offset_2d =
									std::get<4>(data->ui) - (vp_origin + n2->get_global_position() * z);
							}
							std::get<8>(data->ui) = true;
							return;
						}
					} else {
						// Hit-test entities front-to-back (reverse order)
						for (int i = (int)data->entities.size() - 1; i >= 1; i--) {
							Rect2 world_r(vp_origin + std::get<2>(data->entities[i]) * z,
								std::get<3>(data->entities[i]) * z);
							if (world_r.has_point(std::get<4>(data->ui))) {
								data->selected_entity_idx = i;
								data->dragging_node_2d = true;
								data->drag_node_offset = std::get<4>(data->ui) - world_r.position;
								if (!std::get<11>(data->entities[i]).is_empty()) {
									String rel = std::get<11>(data->entities[i]);
									if (rel.begins_with("res://")) {
										rel = rel.substr(6);
									}
									open_text_file(data->project_path.path_join(rel));
								}
								std::get<8>(data->ui) = true;
								return;
							}
						}
					}
					// Empty space in 2D viewport pans
					data->panning_viewport = true;
					std::get<8>(data->ui) = true;
					return;
				}
				if (data->view_mode == VIEW_3D) {
					data->focus_field = FOCUS_NONE;
					if (data->cpp_preview_active) {
						Camera3D* active_cam =
							(data->use_game_cam_3d && data->game_cam_3d) ? data->game_cam_3d : data->editor_cam_3d;
						Window* root = SceneTree::get_root();
						if (active_cam && root && data->preview_vp_size.x > 0 && data->preview_vp_size.y > 0) {
							Rect2 inner_vp(
								data->center_viewport_rect.position + Vector2(1.0f, 1.0f),
								data->center_viewport_rect.size - Vector2(2.0f, 2.0f));
							Point2 rel = (std::get<4>(data->ui) - inner_vp.position);
							Point2 cam_pt(
								rel.x * ((float)data->preview_vp_size.x / MAX(1.0f, inner_vp.size.x)),
								rel.y * ((float)data->preview_vp_size.y / MAX(1.0f, inner_vp.size.y)));
							Vector3 ray_org = active_cam->project_ray_origin(cam_pt);
							Vector3 ray_dir = active_cam->project_ray_normal(cam_pt);
							int best_idx = -1;
							float best_dist = 1e18f;
							float best_vol = 1e18f;
							for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
								Node* cn = std::get<0>(data->cpp_nodes[i]);
								if (!dynamic_cast<Node3D*>(cn)) {
									continue;
								}
								// Skip pure top-level scene wrapper container if it has many children
								if (std::get<3>(data->cpp_nodes[i]) == 0 && cn->get_child_count(false) > 3 &&
									!dynamic_cast<MeshInstance3D*>(cn) && !dynamic_cast<PhysicsBody3D*>(cn)) {
									continue;
								}
								AABB box;
								if (!_compute_node3d_world_aabb(cn, box)) {
									continue;
								}
								AABB pick_box = box.grow(0.12f);
								bool inside = false;
								Vector3 hit_pt;
								if (pick_box.find_intersects_ray(ray_org, ray_dir, inside, &hit_pt)) {
									float d = inside ? 0.0f : ray_org.distance_to(hit_pt);
									float vol = MAX(0.01f, box.get_volume());
									if (d + 0.05f < best_dist || (Math::abs(d - best_dist) <= 0.25f && vol < best_vol)) {
										best_dist = d;
										best_vol = vol;
										best_idx = (int)i;
									}
								}
							}
							if (best_idx >= 0) {
								data->selected_cpp_idx = best_idx;
								data->selected_cpp_path =
									_cpp_node_rel_path(std::get<0>(data->cpp_nodes[best_idx]), root);
								std::get<8>(data->ui) = true;
								return;
							}
						}
					}
					data->panning_viewport = true;
					data->panning_3d_target = p_event.is_shift_pressed();
					std::get<8>(data->ui) = true;
					return;
				}
			}

			data->focus_field = FOCUS_NONE;
			std::get<8>(data->ui) = true;
		}
		else {
			if (std::get<6>(data->inspector_name_field)) {
				ui_tf_handle_mouse_button(data->inspector_name_field, p_event, std::get<5>(data->ui), 13);
			}
			if (data->dragging_cpp_node_2d && data->cpp_preview_active && _can_modify_selected_node()) {
				Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
				if (Node2D* n2 = dynamic_cast<Node2D*>(sel_n)) {
					Point2 new_loc = n2->get_position();
					Point2 new_glob = n2->get_global_position();
					if (!new_glob.is_equal_approx(data->drag_cpp_start_global_2d)) {
						sync_cpp_selected_node_position(n2, false,
							Vector3(data->drag_cpp_start_local_2d.x, data->drag_cpp_start_local_2d.y, 0.0f),
							Vector3(new_loc.x, new_loc.y, 0.0f),
							Vector3(data->drag_cpp_start_global_2d.x, data->drag_cpp_start_global_2d.y, 0.0f),
							Vector3(new_glob.x, new_glob.y, 0.0f));
					}
				}
			}
			data->dragging_node_2d = false;
			data->dragging_cpp_node_2d = false;
			data->panning_viewport = false;
			data->panning_3d_target = false;

			void (*c0)() = ui_buttons_release(data->top_buttons, std::get<4>(data->ui));
			void (*c1)() = ui_buttons_release(data->dock_buttons, std::get<4>(data->ui));
			void (*c2)() = ui_buttons_release(data->inspector_buttons, std::get<4>(data->ui));
			void (*to_call)() = c2 ? c2 : (c1 ? c1 : c0);

			std::get<8>(data->ui) = true;
			if (to_call) {
				to_call();
			}
		}
		return;
	}

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode
															: p_event.key.physical_keycode;

		if (data->show_project_settings) {
			if (code == Key::ESCAPE) {
				_close_project_settings();
				return;
			}
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				_save_project_settings();
				return;
			}
			if (data->focus_field == FOCUS_PS_NAME) {
				if (ui_tf_handle_key(data->ps_name_field, p_event)) {
					std::get<8>(data->ui) = true;
				}
			}
			else if (data->focus_field == FOCUS_PS_MAIN_SCENE) {
				if (ui_tf_handle_key(data->ps_main_scene_field, p_event)) {
					std::get<8>(data->ui) = true;
				}
			}
			return;
		}

		if (data->playing) {
			if (code == Key::F8 || code == Key::ESCAPE) {
				stop_play();
			}
			return;
		}
		if (code == Key::F5) {
			start_play();
			return;
		}
		const bool primary_mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
		if ((code == Key::F7 || (primary_mod && code == Key::B)) && !data->playing) {
			_build_game();
			return;
		}
		if (primary_mod && code == Key::S && !data->playing) {
			_save_all();
			return;
		}
		if (code == Key::ESCAPE) {
			data->focus_field = FOCUS_NONE;
			std::get<8>(data->ui) = true;
			return;
		}

		// Inspector Node Name editing via composed UITextField
		if (data->focus_field == FOCUS_NODE_NAME && _can_modify_selected_node()) {
			String& nm = std::get<0>(data->entities[data->selected_entity_idx]);
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				if (nm.strip_edges().is_empty()) {
					nm = "Node";
				}
				data->focus_field = FOCUS_NONE;
				std::get<8>(data->ui) = true;
				return;
			}
			std::get<1>(data->inspector_name_field) = nm;
			if (ui_tf_handle_key(data->inspector_name_field, p_event, '|')) {
				nm = std::get<1>(data->inspector_name_field);
				data->scene_dirty = true;
				std::get<8>(data->ui) = true;
			}
			return;
		}

		// Script Editor keyboard editing
		if (data->focus_field == FOCUS_SCRIPT_EDITOR && data->view_mode == VIEW_SCRIPT &&
			!data->script_lines.is_empty()) {
			data->caret_line = CLAMP(data->caret_line, 0, (int)data->script_lines.size() - 1);
			if (code == Key::UP && data->caret_line > 0) {
				data->caret_line--;
				if (data->caret_line < data->script_scroll_line) {
					data->script_scroll_line = data->caret_line;
				}
				std::get<8>(data->ui) = true;
				return;
			}
			if (code == Key::DOWN && data->caret_line + 1 < data->script_lines.size()) {
				data->caret_line++;
				std::get<8>(data->ui) = true;
				return;
			}
			if (code == Key::ENTER || code == Key::KP_ENTER) {
				data->script_lines.insert(data->caret_line + 1, "");
				data->caret_line++;
				data->script_dirty = true;
				std::get<8>(data->ui) = true;
				return;
			}
			if (code == Key::BACKSPACE) {
				String cur = data->script_lines[data->caret_line];
				if (!cur.is_empty()) {
					data->script_lines.write[data->caret_line] = cur.substr(0, cur.length() - 1);
				}
				else if (data->caret_line > 0) {
					data->script_lines.remove_at(data->caret_line);
					data->caret_line--;
				}
				data->script_dirty = true;
				std::get<8>(data->ui) = true;
				return;
			}
			if (code == Key::TAB) {
				data->script_lines.write[data->caret_line] += "    ";
				data->script_dirty = true;
				std::get<8>(data->ui) = true;
				return;
			}
			char32_t ch = p_event.key.unicode;
			if (ch >= 32 && ch != 127 && !p_event.is_ctrl_pressed() && !p_event.is_meta_pressed()) {
				data->script_lines.write[data->caret_line] += String::chr(ch);
				data->script_dirty = true;
				std::get<8>(data->ui) = true;
				return;
			}
		}

		// Viewport keyboard shortcuts when no text field is focused
		if (data->focus_field == FOCUS_NONE) {
			if (code == Key::F && _can_modify_selected_node()) {
				_focus_selected_node();
				return;
			}
			if (data->view_mode == VIEW_3D) {
				float fly_step = (p_event.is_shift_pressed() ? 4.5f : 1.5f) *
								 CLAMP(data->orbit_distance * 0.08f, 0.5f, 6.0f);
				float cy = Math::cos(data->orbit_yaw);
				float sy = Math::sin(data->orbit_yaw);
				Vector3 fwd(-sy, 0.0f, -cy);
				Vector3 right(cy, 0.0f, -sy);
				bool moved_3d = false;
				if (code == Key::W || code == Key::UP) {
					data->orbit_target_3d += fwd * fly_step;
					moved_3d = true;
				} else if (code == Key::S || code == Key::DOWN) {
					data->orbit_target_3d -= fwd * fly_step;
					moved_3d = true;
				} else if (code == Key::A || code == Key::LEFT) {
					data->orbit_target_3d -= right * fly_step;
					moved_3d = true;
				} else if (code == Key::D || code == Key::RIGHT) {
					data->orbit_target_3d += right * fly_step;
					moved_3d = true;
				} else if (code == Key::E) {
					data->orbit_target_3d.y += fly_step * 0.7f;
					moved_3d = true;
				} else if (code == Key::Q) {
					data->orbit_target_3d.y -= fly_step * 0.7f;
					moved_3d = true;
				}
				if (moved_3d) {
					data->use_game_cam_3d = false;
					std::get<8>(data->ui) = true;
					return;
				}
			}
		}

		// Arrow-key nudging in 2D view when no text field is focused
		if (data->focus_field == FOCUS_NONE && data->view_mode == VIEW_2D &&
			_can_modify_selected_node()) {
			float step = p_event.is_shift_pressed() ? 10.0f : 2.0f;
			if (data->cpp_preview_active) {
				Node* cn = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
				if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
					Vector2 delta_2d;
					if (code == Key::LEFT) {
						delta_2d.x = -step;
					} else if (code == Key::RIGHT) {
						delta_2d.x = step;
					} else if (code == Key::UP) {
						delta_2d.y = -step;
					} else if (code == Key::DOWN) {
						delta_2d.y = step;
					}
					if (delta_2d != Vector2()) {
						Point2 old_loc = n2->get_position();
						Point2 old_glob = n2->get_global_position();
						n2->set_global_position(old_glob + delta_2d);
						n2->queue_redraw();
						Point2 new_loc = n2->get_position();
						Point2 new_glob = n2->get_global_position();
						sync_cpp_selected_node_position(n2, false,
							Vector3(old_loc.x, old_loc.y, 0.0f), Vector3(new_loc.x, new_loc.y, 0.0f),
							Vector3(old_glob.x, old_glob.y, 0.0f), Vector3(new_glob.x, new_glob.y, 0.0f));
						std::get<8>(data->ui) = true;
					}
				}
			} else {
				SceneEntity& ent = data->entities[data->selected_entity_idx];
				if (code == Key::LEFT) {
					std::get<2>(ent).x -= step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::RIGHT) {
					std::get<2>(ent).x += step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::UP) {
					std::get<2>(ent).y -= step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::DOWN) {
					std::get<2>(ent).y += step;
					data->scene_dirty = true;
					std::get<8>(data->ui) = true;
				}
				else if (code == Key::KEY_DELETE && _can_delete_selected_node()) {
					_delete_selected_node();
				}
			}
		}
	}
}

void EditorUI::poll(double p_delta)
{
	if (!data) {
		return;
	}

	if (Input::is_initialized()) {
		Input::flush_buffered_events();
	}

	if (data->pending_return_to_pm) {
		Size2i win_size = std::get<3>(data->ui);
		String last_proj = data->project_path;
		finalize();
		if (DisplayServer::is_initialized()) {
			DisplayServer::window_set_title(
				"Voltaire - Project Manager", DisplayServerEnums::MAIN_WINDOW_ID);
		}
		ProjectManager::initialize(RID(), win_size);
		if (ProjectManager::data && !last_proj.is_empty()) {
			for (uint32_t i = 0; i < ProjectManager::data->projects.size(); i++) {
				if (std::get<1>(ProjectManager::data->projects[i]) == last_proj) {
					ProjectManager::data->selected_project_idx = (int)i;
					ProjectManager::rebuild_filtered_list();
					std::get<8>(ProjectManager::data->ui) = true;
					break;
				}
			}
		}
		return;
	}

	if (data->playing && data->live_scenetree_active) {
		if (DisplayServer::is_initialized()) {
			Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
			if (ds_sz.x > 0 && ds_sz.y > 0 && ds_sz != std::get<3>(data->ui)) {
				std::get<3>(data->ui) = ds_sz;
				if (Window* root = SceneTree::get_root()) {
					root->activate_standalone_viewport(ds_sz);
				}
			}
		}
		return;
	}

	ui_ctx_sync_window_size(data->ui);

	if (data->build_pid != 0) {
		Vector<String> build_lines;
		bool still_running = OS::is_process_running(data->build_pid);
		_drain_build_log_lines(
			data->build_log_path, data->build_log_offset, !still_running, build_lines);
		for (int i = 0; i < build_lines.size(); i++) {
			add_log("[build] " + build_lines[i]);
		}
		if (!still_running) {
			int exit_code = _read_build_exit_code(data->build_log_path);
			double secs = (double)(OS::get_ticks_msec() - data->build_start_msec) / 1000.0;
			data->build_pid = 0;
			bool want_play = data->play_after_build;
			data->play_after_build = false;
			scan_project_files();
			if (exit_code == 0) {
				if (want_play) {
					add_log(vformat("Build succeeded (%.1fs) -- launching Play...", secs));
					start_play();
					return;
				}
				bool had_prev = data->cpp_preview_active;
				bool reloaded = refresh_cpp_preview(!had_prev);
				if (reloaded) {
					add_log(vformat("Build succeeded (%.1fs) -- refreshed live C++ editor viewport (%d nodes).",
						secs, (int)data->cpp_nodes.size()));
				} else {
					add_log(vformat("Build succeeded (%.1fs) -- press Play (F5) to run.", secs));
				}
			} else {
				add_log(vformat("Build failed (exit code %d, %.1fs).", exit_code, secs));
			}
			std::get<8>(data->ui) = true;
		}
	}

	if (data->playing) {
		double dt = CLAMP(p_delta, 0.001, 0.05);
		data->play_time += dt;
		data->fps_accum += dt;
		data->fps_frames++;
		if (data->fps_accum >= 0.5) {
			data->display_fps = MAX(1, (int)Math::round(data->fps_frames / data->fps_accum));
			data->fps_accum = 0.0;
			data->fps_frames = 0;
		}

		const float arena_w = MAX(160.0f, data->center_viewport_rect.size.x - 32.0f);
		const float arena_h = MAX(120.0f, data->center_viewport_rect.size.y - 32.0f);
		for (uint32_t i = 1; i < data->entities.size(); i++) {
			SceneEntity& e = data->entities[i];
			std::get<5>(e) += std::get<6>(e) * (float)dt;
			if (std::get<5>(e).x < 0.0f) {
				std::get<5>(e).x = 0.0f;
				std::get<6>(e).x = Math::abs(std::get<6>(e).x);
			}
			else if (std::get<5>(e).x + std::get<3>(e).x > arena_w) {
				std::get<5>(e).x = MAX(0.0f, arena_w - std::get<3>(e).x);
				std::get<6>(e).x = -Math::abs(std::get<6>(e).x);
			}
			if (std::get<5>(e).y < 0.0f) {
				std::get<5>(e).y = 0.0f;
				std::get<6>(e).y = Math::abs(std::get<6>(e).y);
			}
			else if (std::get<5>(e).y + std::get<3>(e).y > arena_h) {
				std::get<5>(e).y = MAX(0.0f, arena_h - std::get<3>(e).y);
				std::get<6>(e).y = -Math::abs(std::get<6>(e).y);
			}
		}
		std::get<8>(data->ui) = true;
	}

	if (data->preview_settle_frames > 0) {
		data->preview_settle_frames--;
		std::get<8>(data->ui) = true;
	}

	if (std::get<8>(data->ui)) {
		std::get<8>(data->ui) = false;
		process_and_draw();
	}

	if (data->prewarm_frames == 0) {
		data->prewarm_frames = 1;
	} else if (data->prewarm_frames == 1) {
		data->prewarm_frames = 2;
		if (!data->playing && (data->project_data.header.flags & PROJECT_FLAG_USE_3D) != 0 &&
			Renderer::data != nullptr) {
			Ref<StandardMaterial3D> prewarm_mat;
			prewarm_mat.instantiate();
			(void)prewarm_mat->get_rid();
		}
	}
}

void EditorUI::process_and_draw()
{
	if (!data || (data->playing && data->live_scenetree_active)) {
		return;
	}

	RID ci = ui_ctx_begin_draw(data->ui);
	if (!ci.is_valid()) {
		return;
	}

	const float W = (float)std::get<3>(data->ui).x;
	const float H = (float)std::get<3>(data->ui).y;
	if (W <= 8.0f || H <= 8.0f) {
		return;
	}

	const Ref<Font>& font = std::get<5>(data->ui);
	const Color col_bg(0.08f, 0.09f, 0.11f, 1.0f);
	const Color col_header(0.12f, 0.14f, 0.17f, 1.0f);
	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_dock_hdr(0.14f, 0.17f, 0.21f, 1.0f);
	const Color col_vp_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.56f, 0.62f, 0.70f, 1.0f);
	const Color col_border(0.19f, 0.23f, 0.28f, 1.0f);

	Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), col_bg);

	const float pad = 12.0f;
	const float content_w = MAX(0.0f, W - pad * 2.0f);

	// RUNTIME PREVIEW MODE
	if (data->playing) {
		const float bar_h = 46.0f;
		Rect2 bar_rect(pad, pad, content_w, bar_h);
		UIDraw::draw_header_banner(
			ci, bar_rect, col_header, Color(0.22f, 0.85f, 0.52f, 1.0f), 4.0f);

		// Right-aligned runtime control buttons
		float rx = W - pad - 10.0f;
		for (int i = (int)data->runtime_buttons.size() - 1; i >= 0; i--) {
			UIButton& rb = data->runtime_buttons[i];
			if (std::get<2>(rb) == &EditorUI::_stop_and_edit && !data->launched_directly_to_play) {
				std::get<1>(rb) = Rect2();
				continue;
			}
			float bw = (std::get<2>(rb) == &EditorUI::_stop_and_edit) ? 124.0f : 96.0f;
			rx -= bw;
			std::get<1>(rb) = Rect2(rx, pad + (bar_h - 32.0f) * 0.5f, bw, 32.0f);
			UIDraw::draw_button(ci, font, rb, 13);
			rx -= 8.0f;
		}

		if (font.is_valid()) {
			float avail = MAX(0.0f, rx - (pad + 20.0f));
			if (avail > 30.0f) {
				String run_title = vformat("RUNNING // %s   |   %d FPS   |   %.1fs",
					data->project_name, data->display_fps, data->play_time);
				font->draw_string(ci,
					Point2(pad + 16.0f, UIDraw::centered_baseline_y(font, bar_rect, 15)), run_title,
					HORIZONTAL_ALIGNMENT_LEFT, avail, 15, col_text);
			}
		}

		float vp_y = pad + bar_h + 10.0f;
		float vp_h = MAX(0.0f, H - vp_y - pad);
		data->center_viewport_rect = Rect2(pad, vp_y, content_w, vp_h);
		UIDraw::draw_bordered_rect(ci, data->center_viewport_rect, col_vp_bg, col_border, 1.0f);

		Vector2 arena_origin = data->center_viewport_rect.position + Vector2(16.0f, 16.0f);
		for (uint32_t i = 1; i < data->entities.size(); i++) {
			const SceneEntity& e = data->entities[i];
			Rect2 r = Rect2(arena_origin + std::get<5>(e), std::get<3>(e))
						  .intersection(data->center_viewport_rect);
			if (r.size.x > 1.0f && r.size.y > 1.0f) {
				Renderer::canvas_item_add_rect(ci, r, std::get<4>(e));
				if (font.is_valid() && r.size.x > 24.0f && r.size.y >= 20.0f) {
					font->draw_string(ci,
						Point2(r.position.x + 6.0f, UIDraw::centered_baseline_y(font, r, 13)),
						std::get<0>(e), HORIZONTAL_ALIGNMENT_CENTER, r.size.x - 12.0f, 13,
						Color(0.06f, 0.08f, 0.10f, 1.0f));
				}
			}
		}

		if (font.is_valid() && vp_h > 40.0f && content_w > 80.0f) {
			font->draw_string(ci, Point2(pad + 16.0f, vp_y + vp_h - 14.0f),
				"Click inside viewport to impulse entities  |  Press Esc or Stop to exit runtime",
				HORIZONTAL_ALIGNMENT_LEFT, content_w - 32.0f, 12, col_subtext);
		}
		return;
	}

	// EDITOR WORKSPACE MODE
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		std::get<7>(data->entities[i]) = Rect2();
	}
	for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
		std::get<5>(data->cpp_nodes[i]) = Rect2();
		std::get<6>(data->cpp_nodes[i]) = Rect2();
	}
	for (uint32_t i = 0; i < data->files.size(); i++) {
		data->files[i].second.second.first = Rect2();
	}
	data->scene_dock_rect = Rect2();
	data->fs_dock_rect = Rect2();
	ui_buttons_clear_rects(data->dock_buttons);
	ui_buttons_clear_rects(data->inspector_buttons);
	for (uint32_t i = 0; i < data->swatches.size(); i++) {
		data->swatches[i].first.second = Rect2();
	}
	std::get<0>(data->inspector_name_field) = Rect2();

	// 1. Top Editor Bar
	const float top_h = 46.0f;
	Rect2 top_rect(pad, pad, content_w, top_h);
	UIDraw::draw_header_banner(ci, top_rect, col_header, col_accent, 4.0f);

	std::get<7>(data->top_buttons[1]) = (data->view_mode == VIEW_2D);
	std::get<7>(data->top_buttons[2]) = (data->view_mode == VIEW_3D);
	std::get<7>(data->top_buttons[3]) = (data->view_mode == VIEW_SCRIPT);

	const float tbtn_h = 32.0f;
	const float tbtn_y = pad + (top_h - tbtn_h) * 0.5f;

	// Left '< Project List' button
	float left_cur = pad + 10.0f;
	const float back_w = MIN(118.0f, MAX(0.0f, content_w * 0.22f));
	std::get<1>(data->top_buttons[0]) = Rect2(left_cur, tbtn_y, back_w, tbtn_h);
	UIDraw::draw_button(ci, font, data->top_buttons[0], 13);
	left_cur += back_w + 14.0f;

	// Right action buttons: [Project] [+ Add Node] [Save] [Build] [Play]
	std::get<0>(data->top_buttons[7]) = (data->build_pid != 0) ? "Building..." : "Build";
	std::get<7>(data->top_buttons[7]) = (data->build_pid != 0);
	float right_cur = W - pad - 10.0f;
	const float right_widths[5] = {
		74.0f, 92.0f, 62.0f, (data->build_pid != 0) ? 90.0f : 68.0f, 72.0f};
	for (int idx = 8; idx >= 4; idx--) {
		float bw = right_widths[idx - 4];
		if (right_cur - bw > left_cur + 40.0f) {
			right_cur -= bw;
			std::get<1>(data->top_buttons[idx]) = Rect2(right_cur, tbtn_y, bw, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[idx], 13);
			right_cur -= 8.0f;
		}
		else {
			std::get<1>(data->top_buttons[idx]) = Rect2();
		}
	}

	// Center workspace switcher tabs: [2D] [3D] [Script]
	const float tab_w = 64.0f;
	const float tab_gap = 6.0f;
	const float tabs_total = tab_w * 3.0f + tab_gap * 2.0f;
	float tabs_x = Math::floor((W - tabs_total) * 0.5f);
	if (tabs_x < left_cur + 8.0f) {
		tabs_x = left_cur + 8.0f;
	}
	if (tabs_x + tabs_total <= right_cur) {
		for (int t = 0; t < 3; t++) {
			std::get<1>(data->top_buttons[1 + t]) =
				Rect2(tabs_x + t * (tab_w + tab_gap), tbtn_y, tab_w, tbtn_h);
			UIDraw::draw_button(ci, font, data->top_buttons[1 + t], 13);
		}
	}
	else {
		tabs_x = right_cur;
		for (int t = 0; t < 3; t++) {
			std::get<1>(data->top_buttons[1 + t]) = Rect2();
		}
	}

	// Project Title between '< Project List' and center tabs
	if (font.is_valid()) {
		float title_w = MAX(0.0f, tabs_x - left_cur - 12.0f);
		if (title_w > 24.0f) {
			String dirty_mark = (data->scene_dirty || data->script_dirty) ? " *" : "";
			String title = "VOLTAIRE // " + data->project_name + dirty_mark;
			font->draw_string(ci, Point2(left_cur, UIDraw::centered_baseline_y(font, top_rect, 15)),
				title, HORIZONTAL_ALIGNMENT_LEFT, title_w, 15, col_text);
		}
	}

	// 2. Main Body + Bottom Output Layout via composed UISplitLayout
	const float body_y = pad + top_h + 10.0f;
	const float avail_h = MAX(0.0f, H - body_y - pad);
	if (avail_h <= 20.0f) {
		return;
	}

	ui_split_compute_workspace(data->layout, Rect2(pad, body_y, content_w, avail_h), 10.0f);
	const Rect2 left_r = std::get<3>(data->layout);
	const Rect2 center_r = std::get<4>(data->layout);
	const Rect2 right_r = std::get<5>(data->layout);
	const Rect2 bottom_r = std::get<6>(data->layout);

	// 3. Left Column: SCENE Dock (top) + FILESYSTEM Dock (bottom)
	if (std::get<7>(data->layout) && left_r.size.y > 40.0f) {
		const float split_gap = 10.0f;
		const float scene_h = Math::floor((left_r.size.y - split_gap) * 0.52f);
		const float fs_h = MAX(0.0f, left_r.size.y - scene_h - split_gap);

		// SCENE Dock
		Rect2 scene_rect(left_r.position.x, left_r.position.y, left_r.size.x, scene_h);
		data->scene_dock_rect = scene_rect;
		if (data->cpp_preview_active) {
			UIDraw::draw_dock_panel(ci, font, scene_rect,
				vformat("SCENE (C++ %d)", (int)data->cpp_nodes.size()), col_dock, col_dock_hdr,
				col_accent, 30.0f, 66.0f);
			std::get<1>(data->dock_buttons[7]) =
				Rect2(scene_rect.position.x + scene_rect.size.x - 62.0f,
					scene_rect.position.y + 4.0f, 56.0f, 22.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[7], 11);

			Window* root = SceneTree::get_root();
			float ry = scene_rect.position.y + 36.0f;
			const float row_h = 25.0f;
			const int max_vis_rows = MAX(1, (int)((scene_h - 42.0f) / (row_h + 2.0f)));
			data->scene_scroll_idx =
				CLAMP(data->scene_scroll_idx, 0, MAX(0, (int)data->cpp_nodes.size() - max_vis_rows));
			for (uint32_t i = (uint32_t)data->scene_scroll_idx; i < data->cpp_nodes.size(); i++) {
				if (ry + row_h > scene_rect.position.y + scene_h - 6.0f) {
					break;
				}
				CppNodeEntry& cent = data->cpp_nodes[i];
				const int depth = MIN(5, std::get<3>(cent));
				const float indent = 8.0f + depth * 14.0f;
				Rect2 rrect(scene_rect.position.x + 6.0f, ry, scene_rect.size.x - 12.0f, row_h);
				std::get<5>(cent) = rrect;

				const bool is_sel = ((int)i == data->selected_cpp_idx);
				if (is_sel || std::get<7>(cent)) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}

				float badge_x = scene_rect.position.x + indent;
				if (std::get<8>(cent)) {
					Rect2 arrow_r(badge_x - 2.0f, ry, 16.0f, row_h);
					std::get<6>(cent) = arrow_r;
					bool is_exp = root && data->expanded_cpp_paths.has(
											  _cpp_node_rel_path(std::get<0>(cent), root));
					if (font.is_valid()) {
						font->draw_string(ci,
							Point2(badge_x, UIDraw::centered_baseline_y(font, rrect, 11)),
							is_exp ? "v" : ">", HORIZONTAL_ALIGNMENT_LEFT, 14.0f, 11, col_accent);
					}
				}
				badge_x += 13.0f;
				Renderer::canvas_item_add_rect(
					ci, Rect2(badge_x, ry + 6.5f, 9.0f, 12.0f), std::get<4>(cent));
				if (font.is_valid() && scene_rect.size.x > (badge_x - scene_rect.position.x) + 24.0f) {
					String row_lbl = std::get<1>(cent) + "  (" + std::get<2>(cent) + ")";
					float tx = badge_x + 14.0f;
					font->draw_string(ci,
						Point2(tx, UIDraw::centered_baseline_y(font, rrect, 12)),
						row_lbl, HORIZONTAL_ALIGNMENT_LEFT,
						scene_rect.position.x + scene_rect.size.x - tx - 8.0f, 12,
						is_sel ? col_text : Color(0.80f, 0.85f, 0.91f, 1.0f));
				}
				ry += row_h + 2.0f;
			}
		} else {
			UIDraw::draw_dock_panel(
				ci, font, scene_rect, "SCENE", col_dock, col_dock_hdr, col_subtext, 30.0f, 66.0f);
			std::get<1>(data->dock_buttons[0]) = Rect2(scene_rect.position.x + scene_rect.size.x - 62.0f,
				scene_rect.position.y + 4.0f, 56.0f, 22.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[0], 11);

			float ry = scene_rect.position.y + 36.0f;
			const float row_h = 26.0f;
			const int max_vis_rows = MAX(1, (int)((scene_h - 42.0f) / (row_h + 2.0f)));
			data->scene_scroll_idx =
				CLAMP(data->scene_scroll_idx, 0, MAX(0, (int)data->entities.size() - max_vis_rows));
			for (uint32_t i = (uint32_t)data->scene_scroll_idx; i < data->entities.size(); i++) {
				if (ry + row_h > scene_rect.position.y + scene_h - 6.0f) {
					break;
				}
				SceneEntity& ent = data->entities[i];
				const float indent = (i == 0) ? 8.0f : 22.0f;
				Rect2 rrect(scene_rect.position.x + 6.0f, ry, scene_rect.size.x - 12.0f, row_h);
				std::get<7>(ent) = rrect;

				const bool is_sel = ((int)i == data->selected_entity_idx);
				if (is_sel || std::get<8>(ent)) {
					Renderer::canvas_item_add_rect(ci, rrect,
						is_sel ? Color(0.18f, 0.28f, 0.38f, 1.0f) : Color(0.16f, 0.20f, 0.26f, 1.0f));
				}
				Renderer::canvas_item_add_rect(
					ci, Rect2(scene_rect.position.x + indent, ry + 7.0f, 10.0f, 12.0f), std::get<4>(ent));
				if (font.is_valid() && scene_rect.size.x > indent + 28.0f) {
					String row_lbl = std::get<0>(ent) + "  (" + std::get<1>(ent) + ")";
					font->draw_string(ci,
						Point2(scene_rect.position.x + indent + 16.0f,
							UIDraw::centered_baseline_y(font, rrect, 12)),
						row_lbl, HORIZONTAL_ALIGNMENT_LEFT, scene_rect.size.x - indent - 26.0f, 12,
						is_sel ? col_text : Color(0.80f, 0.84f, 0.90f, 1.0f));
				}
				ry += row_h + 2.0f;
			}
		}

		// FILESYSTEM Dock
		const float fs_y = scene_rect.position.y + scene_h + split_gap;
		if (fs_h > 34.0f) {
			Rect2 fs_rect(left_r.position.x, fs_y, left_r.size.x, fs_h);
			data->fs_dock_rect = fs_rect;
			UIDraw::draw_dock_panel(ci, font, fs_rect, "FILESYSTEM", col_dock, col_dock_hdr,
				col_subtext, 30.0f, 124.0f);
			std::get<1>(data->dock_buttons[1]) =
				Rect2(fs_rect.position.x + fs_rect.size.x - 122.0f, fs_y + 4.0f, 58.0f, 22.0f);
			std::get<1>(data->dock_buttons[2]) =
				Rect2(fs_rect.position.x + fs_rect.size.x - 60.0f, fs_y + 4.0f, 54.0f, 22.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[1], 11);
			UIDraw::draw_button(ci, font, data->dock_buttons[2], 11);

			float fy = fs_y + 36.0f;
			const int max_fs_rows = MAX(1, (int)((fs_h - 42.0f) / 25.0f));
			data->fs_scroll_idx =
				CLAMP(data->fs_scroll_idx, 0, MAX(0, (int)data->files.size() - max_fs_rows));
			for (uint32_t i = (uint32_t)data->fs_scroll_idx; i < data->files.size(); i++) {
				if (fy + 24.0f > fs_y + fs_h - 6.0f) {
					break;
				}
				FileEntry& fe = data->files[i];
				Rect2 frect(fs_rect.position.x + 6.0f, fy, fs_rect.size.x - 12.0f, 24.0f);
				fe.second.second.first = frect;
				const bool fsel = ((int)i == data->selected_file_idx) ||
								  (!fe.second.first && fe.first.second == data->open_file_path);
				if (fsel || fe.second.second.second) {
					Renderer::canvas_item_add_rect(ci, frect,
						fsel ? Color(0.17f, 0.26f, 0.35f, 1.0f) : Color(0.15f, 0.19f, 0.24f, 1.0f));
				}
				if (font.is_valid() && fs_rect.size.x > 28.0f) {
					String disp = fe.second.first ? ("[DIR] " + fe.first.first) : fe.first.first;
					font->draw_string(ci,
						Point2(fs_rect.position.x + 12.0f,
							UIDraw::centered_baseline_y(font, frect, 12)),
						disp, HORIZONTAL_ALIGNMENT_LEFT, fs_rect.size.x - 24.0f, 12,
						fe.second.first ? col_accent : col_text);
				}
				fy += 25.0f;
			}
		}
	}

	// 4. Center Main Viewport (2D / 3D / Script)
	data->center_viewport_rect = center_r;
	UIDraw::draw_bordered_rect(ci, data->center_viewport_rect, col_vp_bg, col_border, 1.0f);
	if (data->cpp_preview_active && data->view_mode != VIEW_SCRIPT) {
		sync_preview_camera_and_viewport(center_r);
	}

	if (center_r.size.x > 40.0f && center_r.size.y > 40.0f) {
		const Rect2 vp = data->center_viewport_rect;
		Window* preview_root = data->cpp_preview_active ? SceneTree::get_root() : nullptr;
		RID preview_tex = (preview_root && preview_root->get_viewport_rid().is_valid())
							  ? Renderer::viewport_get_texture(preview_root->get_viewport_rid())
							  : RID();

		if (data->view_mode == VIEW_2D) {
			const float cam_w = MAX(320.0f, (float)data->project_data.config.window_width);
			const float cam_h = MAX(240.0f, (float)data->project_data.config.window_height);
			if (data->zoom_2d_auto) {
				float zx = MAX(0.2f, (vp.size.x - 44.0f) / cam_w);
				float zy = MAX(0.2f, (vp.size.y - 54.0f) / cam_h);
				data->zoom_2d = CLAMP(MIN(zx, zy), 0.25f, 1.0f);
			}
			const float z = MAX(0.15f, data->zoom_2d);
			const Vector2 origin = vp.position + Vector2(20.0f, 36.0f) + data->pan_2d;
			const float step = MAX(24.0f, 64.0f * z);
			const Color grid_col(0.11f, 0.13f, 0.16f, 0.72f);

			// Project clear-color backdrop or live C++ 2D GameModule render inside camera frame
			const Vector2 cam_sz(cam_w * z, cam_h * z);
			Rect2 cam_rect = Rect2(origin, cam_sz).intersection(vp);
			if (cam_rect.size.x > 1.0f && cam_rect.size.y > 1.0f) {
				const float* cc = data->project_data.config.clear_color;
				Renderer::canvas_item_add_rect(ci, cam_rect, Color(cc[0], cc[1], cc[2], 1.0f));
				if (data->cpp_preview_active && preview_tex.is_valid()) {
					const float inv_z = 1.0f / z;
					Rect2 src_rect((cam_rect.position - origin) * inv_z, cam_rect.size * inv_z);
					Renderer::canvas_item_add_texture_rect_region(
						ci, cam_rect, preview_tex, src_rect, Color(1, 1, 1, 1));
				}
			}

			if (!data->cpp_preview_active) {
				float start_gx = vp.position.x + Math::fposmod(origin.x - vp.position.x, step);
				for (float gx = start_gx; gx < vp.position.x + vp.size.x; gx += step) {
					UIDraw::draw_clipped_line(ci, vp, Point2(gx, vp.position.y + 1.0f),
						Point2(gx, vp.position.y + vp.size.y - 1.0f), grid_col, 1.0f);
				}
				float start_gy = vp.position.y + Math::fposmod(origin.y - vp.position.y, step);
				for (float gy = start_gy; gy < vp.position.y + vp.size.y; gy += step) {
					UIDraw::draw_clipped_line(ci, vp, Point2(vp.position.x + 1.0f, gy),
						Point2(vp.position.x + vp.size.x - 1.0f, gy), grid_col, 1.0f);
				}

				// X & Y Origin Axes
				UIDraw::draw_clipped_line(ci, vp, Point2(vp.position.x + 1.0f, origin.y),
					Point2(vp.position.x + vp.size.x - 1.0f, origin.y),
					Color(0.55f, 0.22f, 0.26f, 1.0f), 1.5f);
				UIDraw::draw_clipped_line(ci, vp, Point2(origin.x, vp.position.y + 1.0f),
					Point2(origin.x, vp.position.y + vp.size.y - 1.0f),
					Color(0.20f, 0.52f, 0.34f, 1.0f), 1.5f);
			}

			// Reference project camera frame
			const Color cam_col(0.28f, 0.44f, 0.68f, 1.0f);
			UIDraw::draw_clipped_line(
				ci, vp, origin, origin + Vector2(cam_sz.x, 0.0f), cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + Vector2(cam_sz.x, 0.0f), origin + cam_sz, cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + cam_sz, origin + Vector2(0.0f, cam_sz.y), cam_col, 1.5f);
			UIDraw::draw_clipped_line(
				ci, vp, origin + Vector2(0.0f, cam_sz.y), origin, cam_col, 1.5f);

			if (data->cpp_preview_active) {
				// Overlay subtle 2D collision bounds + active C++ selection box
				const Size2 canvas_sz(cam_w, cam_h);
				for (uint32_t i = 0; i < data->cpp_nodes.size(); i++) {
					Node* cn = std::get<0>(data->cpp_nodes[i]);
					const bool is_sel = ((int)i == data->selected_cpp_idx);
					if (!is_sel && !dynamic_cast<PhysicsBody2D*>(cn)) {
						continue;
					}
					Rect2 local_r;
					if (!_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
						continue;
					}
					Rect2 world_r(origin + local_r.position * z, local_r.size * z);
					Rect2 clipped = world_r.intersection(vp);
					if (clipped.size.x > 1.0f && clipped.size.y > 1.0f) {
						Color ocol = is_sel ? Color(0.18f, 0.90f, 1.0f, 0.95f)
											: Color(0.24f, 0.78f, 0.66f, 0.45f);
						UIDraw::draw_bordered_rect(
							ci, clipped, Color(0, 0, 0, 0), ocol, is_sel ? 2.0f : 1.0f);
						if (is_sel && font.is_valid() && clipped.position.y > vp.position.y + 18.0f) {
							font->draw_string(ci,
								Point2(clipped.position.x, clipped.position.y - 4.0f),
								std::get<1>(data->cpp_nodes[i]), HORIZONTAL_ALIGNMENT_LEFT,
								MAX(48.0f, vp.size.x - (clipped.position.x - vp.position.x) - 8.0f),
								11, Color(0.28f, 0.94f, 1.0f, 1.0f));
						}
					}
				}
			} else {
				// Draw 2D scene entities (real Sprite2D textures when attached, or tinted shapes)
				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					Rect2 world_r(origin + std::get<2>(e) * z, std::get<3>(e) * z);
					Rect2 clipped = world_r.intersection(vp);
					if (clipped.size.x > 1.0f && clipped.size.y > 1.0f) {
						const bool is_sel = ((int)i == data->selected_entity_idx);
						const Ref<Texture2D>& tex = std::get<10>(e);
						if (tex.is_valid()) {
							Renderer::canvas_item_add_texture_rect(
								ci, clipped, tex->get_rid(), false, Color(1.0f, 1.0f, 1.0f, 1.0f));
							if (is_sel) {
								UIDraw::draw_bordered_rect(ci, clipped, Color(0, 0, 0, 0),
									Color(1.0f, 1.0f, 1.0f, 1.0f), 2.0f);
							}
						} else {
							UIDraw::draw_bordered_rect(ci, clipped, std::get<4>(e),
								is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.05f, 0.07f, 0.09f, 0.8f),
								is_sel ? 2.0f : 1.0f);
							if (font.is_valid() && clipped.size.x > 28.0f && clipped.size.y >= 16.0f) {
								font->draw_string(ci,
									Point2(clipped.position.x + 4.0f,
										UIDraw::centered_baseline_y(font, clipped, 11)),
									std::get<0>(e), HORIZONTAL_ALIGNMENT_CENTER, clipped.size.x - 8.0f, 11,
									Color(0.06f, 0.08f, 0.10f, 1.0f));
							}
						}
					}
				}
			}

			// Top viewport header bar & utility buttons
			Renderer::canvas_item_add_rect(ci,
				Rect2(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 32.0f),
				Color(0.06f, 0.08f, 0.11f, 0.82f));
			std::get<0>(data->dock_buttons[3]) = "Reset View";
			std::get<1>(data->dock_buttons[3]) =
				Rect2(vp.position.x + vp.size.x - 92.0f, vp.position.y + 4.0f, 84.0f, 24.0f);
			UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
			float right_reserve_2d = 104.0f;
			if (data->cpp_preview_active && vp.size.x > 280.0f) {
				std::get<0>(data->dock_buttons[5]) = "Focus (F)";
				std::get<1>(data->dock_buttons[5]) =
					Rect2(vp.position.x + vp.size.x - 168.0f, vp.position.y + 4.0f, 70.0f, 24.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[5], 11);
				right_reserve_2d = 180.0f;
			}
			if (font.is_valid() && vp.size.x > right_reserve_2d + 60.0f) {
				String hdr_2d = data->cpp_preview_active
					? vformat("2D C++ PREVIEW (%dx%d @ %d%%)  --  Click/drag nodes, Wheel zoom, F7 Rebuild, F5 Play",
						  (int)cam_w, (int)cam_h, (int)Math::round(z * 100.0f))
					: vformat("2D VIEWPORT (%dx%d @ %d%%)  --  Drag nodes, Wheel zoom, F5 Play",
						  (int)cam_w, (int)cam_h, (int)Math::round(z * 100.0f));
				font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 21.0f),
					hdr_2d, HORIZONTAL_ALIGNMENT_LEFT, vp.size.x - right_reserve_2d - 16.0f, 12,
					data->cpp_preview_active ? col_text : col_subtext);
			}
		}
		else if (data->view_mode == VIEW_3D) {
			if (data->cpp_preview_active && preview_tex.is_valid() && preview_root) {
				Rect2 dest_3d(vp.position.x + 1.0f, vp.position.y + 1.0f,
					MAX(2.0f, vp.size.x - 2.0f), MAX(2.0f, vp.size.y - 2.0f));
				Renderer::canvas_item_add_texture_rect(
					ci, dest_3d, preview_tex, false, Color(1, 1, 1, 1));

				Camera3D* active_cam =
					(data->use_game_cam_3d && data->game_cam_3d) ? data->game_cam_3d : data->editor_cam_3d;
				if (active_cam && data->preview_vp_size.x > 0 && data->preview_vp_size.y > 0) {
					if (!data->use_game_cam_3d) {
						// Subtle world origin triad + reference grid
						const Color gcol(0.22f, 0.28f, 0.38f, 0.34f);
						for (int g = -5; g <= 5; g++) {
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								Vector3((float)g * 2.0f, 0.0f, -10.0f),
								Vector3((float)g * 2.0f, 0.0f, 10.0f),
								g == 0 ? Color(0.28f, 0.50f, 0.90f, 0.55f) : gcol,
								g == 0 ? 1.6f : 1.0f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								Vector3(-10.0f, 0.0f, (float)g * 2.0f),
								Vector3(10.0f, 0.0f, (float)g * 2.0f),
								g == 0 ? Color(0.88f, 0.30f, 0.34f, 0.55f) : gcol,
								g == 0 ? 1.6f : 1.0f);
						}
					}

					// Draw collision wireframes for any 3D physics bodies without meshes (e.g. OrbitalBeacon3D)
					_draw_meshless_collision3d_gizmos(
						ci, preview_root, active_cam, data->preview_vp_size, dest_3d, vp);

					// Draw selection bounding box + local XYZ axes on the selected C++ Node3D
					if (_can_modify_selected_node()) {
						Node* sel_n = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
						if (Node3D* sel_3d = dynamic_cast<Node3D*>(sel_n)) {
							AABB sel_box;
							if (_compute_node3d_world_aabb(sel_3d, sel_box)) {
								_draw_cam3d_aabb(ci, active_cam, data->preview_vp_size, dest_3d, vp,
									sel_box.grow(0.04f), Color(0.18f, 0.92f, 1.0f, 0.95f), 2.0f);
							}
							Transform3D sxf = sel_3d->get_global_transform();
							float ax_len = CLAMP(data->orbit_distance * 0.09f, 0.6f, 3.0f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(0).normalized() * ax_len,
								Color(0.98f, 0.28f, 0.32f, 0.95f), 2.2f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(1).normalized() * ax_len,
								Color(0.28f, 0.96f, 0.44f, 0.95f), 2.2f);
							_draw_cam3d_segment(ci, active_cam, data->preview_vp_size, dest_3d, vp,
								sxf.origin, sxf.origin + sxf.basis.get_column(2).normalized() * ax_len,
								Color(0.30f, 0.62f, 1.0f, 0.95f), 2.2f);
						}
					}
				}

				// Translucent header overlay bar in 3D C++ preview
				Renderer::canvas_item_add_rect(ci,
					Rect2(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 32.0f),
					Color(0.05f, 0.07f, 0.10f, 0.76f));
				float btn_rx = vp.position.x + vp.size.x - 8.0f;
				std::get<0>(data->dock_buttons[3]) = "Reset Orbit";
				btn_rx -= 84.0f;
				std::get<1>(data->dock_buttons[3]) = Rect2(btn_rx, vp.position.y + 4.0f, 84.0f, 24.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
				btn_rx -= 6.0f;

				if (vp.size.x > 300.0f) {
					std::get<0>(data->dock_buttons[5]) = "Focus (F)";
					btn_rx -= 70.0f;
					std::get<1>(data->dock_buttons[5]) = Rect2(btn_rx, vp.position.y + 4.0f, 70.0f, 24.0f);
					UIDraw::draw_button(ci, font, data->dock_buttons[5], 11);
					btn_rx -= 6.0f;
				}
				if (data->game_cam_3d && vp.size.x > 400.0f) {
					std::get<0>(data->dock_buttons[6]) =
						data->use_game_cam_3d ? "Cam: Game" : "Cam: Free";
					std::get<7>(data->dock_buttons[6]) = data->use_game_cam_3d;
					btn_rx -= 80.0f;
					std::get<1>(data->dock_buttons[6]) = Rect2(btn_rx, vp.position.y + 4.0f, 80.0f, 24.0f);
					UIDraw::draw_button(ci, font, data->dock_buttons[6], 11);
					btn_rx -= 6.0f;
				}
				if (font.is_valid() && btn_rx > vp.position.x + 80.0f) {
					font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 21.0f),
						"3D C++ PREVIEW  --  Drag orbit  |  Shift+Drag / WASD pan  |  Wheel zoom  |  Click pick",
						HORIZONTAL_ALIGNMENT_LEFT, btn_rx - vp.position.x - 18.0f, 12, col_text);
				}
			} else {
				// Fallback wireframe 3D view when no compiled C++ GameModule is loaded yet
				const Color gcol(0.14f, 0.17f, 0.22f, 1.0f);
				for (int g = -5; g <= 5; g++) {
					Point2 a, b;
					if (_project_3d(Vector3((float)g, 0.0f, -5.0f), data->orbit_yaw, data->orbit_pitch,
							vp, a) &&
						_project_3d(
							Vector3((float)g, 0.0f, 5.0f), data->orbit_yaw, data->orbit_pitch, vp, b)) {
						UIDraw::draw_clipped_line(ci, vp, a, b,
							g == 0 ? Color(0.24f, 0.42f, 0.78f, 1.0f) : gcol, g == 0 ? 2.0f : 1.0f);
					}
					if (_project_3d(Vector3(-5.0f, 0.0f, (float)g), data->orbit_yaw, data->orbit_pitch,
							vp, a) &&
						_project_3d(
							Vector3(5.0f, 0.0f, (float)g), data->orbit_yaw, data->orbit_pitch, vp, b)) {
						UIDraw::draw_clipped_line(ci, vp, a, b,
							g == 0 ? Color(0.78f, 0.26f, 0.30f, 1.0f) : gcol, g == 0 ? 2.0f : 1.0f);
					}
				}
				{
					Point2 o, up;
					if (_project_3d(Vector3(0, 0, 0), data->orbit_yaw, data->orbit_pitch, vp, o) &&
						_project_3d(Vector3(0, 2.5f, 0), data->orbit_yaw, data->orbit_pitch, vp, up)) {
						UIDraw::draw_clipped_line(
							ci, vp, o, up, Color(0.25f, 0.80f, 0.45f, 1.0f), 2.0f);
					}
				}

				for (uint32_t i = 1; i < data->entities.size(); i++) {
					const SceneEntity& e = data->entities[i];
					const float cx = (std::get<2>(e).x - 240.0f) / 80.0f;
					const float cz = (std::get<2>(e).y - 200.0f) / 80.0f;
					const float hw = MAX(0.25f, std::get<3>(e).x / 180.0f);
					const float hh = MAX(0.25f, std::get<3>(e).y / 120.0f);
					Vector3 corners[8] = {
						Vector3(cx - hw, 0.0f, cz - hw),
						Vector3(cx + hw, 0.0f, cz - hw),
						Vector3(cx + hw, 0.0f, cz + hw),
						Vector3(cx - hw, 0.0f, cz + hw),
						Vector3(cx - hw, hh * 2.0f, cz - hw),
						Vector3(cx + hw, hh * 2.0f, cz - hw),
						Vector3(cx + hw, hh * 2.0f, cz + hw),
						Vector3(cx - hw, hh * 2.0f, cz + hw),
					};
					Point2 pts[8];
					bool ok = true;
					for (int c = 0; c < 8; c++) {
						if (!_project_3d(corners[c], data->orbit_yaw, data->orbit_pitch, vp, pts[c])) {
							ok = false;
							break;
						}
					}
					if (ok) {
						const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
							{6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
						const bool is_sel = ((int)i == data->selected_entity_idx);
						Color wire_col = is_sel ? Color(1.0f, 1.0f, 1.0f, 1.0f) : std::get<4>(e);
						for (int ed = 0; ed < 12; ed++) {
							UIDraw::draw_clipped_line(ci, vp, pts[edges[ed][0]], pts[edges[ed][1]],
								wire_col, is_sel ? 2.0f : 1.4f);
						}
					}
				}

				std::get<0>(data->dock_buttons[3]) = "Reset Orbit";
				std::get<1>(data->dock_buttons[3]) =
					Rect2(vp.position.x + vp.size.x - 96.0f, vp.position.y + 8.0f, 88.0f, 26.0f);
				UIDraw::draw_button(ci, font, data->dock_buttons[3], 11);
				if (font.is_valid() && vp.size.x > 160.0f) {
					String msg = (data->build_pid != 0)
									 ? "3D VIEWPORT  --  Building C++ GameModule preview..."
									 : "3D PERSPECTIVE VIEWPORT  --  Click Build (F7) to preview C++ scene";
					font->draw_string(ci, Point2(vp.position.x + 12.0f, vp.position.y + 24.0f),
						msg, HORIZONTAL_ALIGNMENT_LEFT, vp.size.x - 120.0f, 12, col_subtext);
				}
			}
		}
		else {
			// SCRIPT / TEXT EDITOR VIEW
			Rect2 shdr(vp.position.x + 1.0f, vp.position.y + 1.0f, vp.size.x - 2.0f, 30.0f);
			Renderer::canvas_item_add_rect(ci, shdr, col_dock_hdr);
			if (font.is_valid()) {
				String fname = data->open_file_name.is_empty() ? "No file open"
															   : ("res://" + data->open_file_name);
				if (data->script_dirty) {
					fname += " *";
				}
				font->draw_string(ci,
					Point2(shdr.position.x + 12.0f, UIDraw::centered_baseline_y(font, shdr, 13)),
#if defined(MACOS_ENABLED)
					fname + "   (Click below to type  |  Cmd+S: Save  |  F7 / Cmd+B: Build  |  F5: Play)",
#else
					fname + "   (Click below to type  |  Ctrl+S: Save  |  F7 / Ctrl+B: Build  |  F5: Play)",
#endif
					HORIZONTAL_ALIGNMENT_LEFT, MAX(0.0f, shdr.size.x - 24.0f), 13, col_text);
			}

			const float gutter_w = 44.0f;
			Renderer::canvas_item_add_rect(ci,
				Rect2(vp.position.x + 1.0f, vp.position.y + 31.0f, gutter_w, vp.size.y - 32.0f),
				Color(0.08f, 0.09f, 0.12f, 1.0f));

			const float line_h = 22.0f;
			float ly = vp.position.y + 36.0f;
			const int max_vis = MAX(1, (int)((vp.size.y - 42.0f) / line_h));
			for (int idx = data->script_scroll_line;
				 idx < data->script_lines.size() && (idx - data->script_scroll_line) < max_vis;
				 idx++) {
				const bool is_caret =
					(data->focus_field == FOCUS_SCRIPT_EDITOR && idx == data->caret_line);
				Rect2 lrect(
					vp.position.x + gutter_w + 2.0f, ly, vp.size.x - gutter_w - 6.0f, line_h);
				if (is_caret) {
					Renderer::canvas_item_add_rect(ci, lrect, Color(0.13f, 0.18f, 0.25f, 1.0f));
				}
				if (font.is_valid()) {
					float by = UIDraw::centered_baseline_y(font, lrect, 13);
					font->draw_string(ci, Point2(vp.position.x + 6.0f, by), itos(idx + 1),
						HORIZONTAL_ALIGNMENT_RIGHT, gutter_w - 12.0f, 12, col_subtext);
					String code_txt =
						is_caret ? (data->script_lines[idx] + "|") : data->script_lines[idx];
					Color line_col = data->script_lines[idx].strip_edges().begins_with("#") ||
											 data->script_lines[idx].strip_edges().begins_with(";")
										 ? Color(0.45f, 0.62f, 0.50f, 1.0f)
										 : col_text;
					if (lrect.size.x > 16.0f) {
						font->draw_string(ci, Point2(lrect.position.x + 8.0f, by), code_txt,
							HORIZONTAL_ALIGNMENT_LEFT, lrect.size.x - 16.0f, 13, line_col);
					}
				}
				ly += line_h;
			}
		}
	}

	// 5. Right Column: INSPECTOR Dock
	if (std::get<8>(data->layout) && right_r.size.y > 40.0f) {
		const float ix = right_r.position.x;
		const float right_w = right_r.size.x;
		const float main_h = right_r.size.y;
		UIDraw::draw_dock_panel(ci, font, right_r,
			data->cpp_preview_active ? "INSPECTOR (C++ NODE)" : "INSPECTOR",
			col_dock, col_dock_hdr, data->cpp_preview_active ? col_accent : col_subtext, 30.0f, 10.0f);

		if (data->cpp_preview_active && _can_modify_selected_node() && right_w > 60.0f) {
			const CppNodeEntry& csel = data->cpp_nodes[data->selected_cpp_idx];
			Node* cn = std::get<0>(csel);
			float iy = body_y + 40.0f;
			const float inner_w = right_w - 20.0f;

			if (font.is_valid()) {
				font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
					"C++ Node (" + std::get<2>(csel) + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12,
					col_subtext);
			}
			iy += 18.0f;
			Rect2 name_box(ix + 10.0f, iy, inner_w, 28.0f);
			UIDraw::draw_bordered_rect(ci, name_box, col_vp_bg, col_border, 1.0f);
			if (font.is_valid()) {
				font->draw_string(ci,
					Point2(ix + 18.0f, UIDraw::centered_baseline_y(font, name_box, 13)),
					std::get<1>(csel), HORIZONTAL_ALIGNMENT_LEFT, inner_w - 16.0f, 13, col_text);
			}
			iy += 38.0f;

			auto draw_cpp_stepper = [&](const String& p_lbl, const String& p_fmt_val,
										int p_btn_neg, int p_btn_pos, const char* p_neg_txt,
										const char* p_pos_txt) {
				if (iy + 46.0f > body_y + main_h - 46.0f) {
					return;
				}
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f), p_lbl,
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 16.0f;
				const float step_bw = 44.0f;
				std::get<0>(data->inspector_buttons[p_btn_neg]) = p_neg_txt;
				std::get<0>(data->inspector_buttons[p_btn_pos]) = p_pos_txt;
				std::get<1>(data->inspector_buttons[p_btn_neg]) = Rect2(ix + 10.0f, iy, step_bw, 26.0f);
				std::get<1>(data->inspector_buttons[p_btn_pos]) =
					Rect2(ix + 10.0f + inner_w - step_bw, iy, step_bw, 26.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_neg], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_pos], 12);

				Rect2 val_r(
					ix + 10.0f + step_bw + 6.0f, iy, inner_w - step_bw * 2.0f - 12.0f, 26.0f);
				Renderer::canvas_item_add_rect(ci, val_r, col_vp_bg);
				if (font.is_valid() && val_r.size.x > 12.0f) {
					font->draw_string(ci,
						Point2(val_r.position.x, UIDraw::centered_baseline_y(font, val_r, 13)),
						p_fmt_val, HORIZONTAL_ALIGNMENT_CENTER, val_r.size.x, 13, col_text);
				}
				iy += 33.0f;
			};

			if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
				Vector3 gp = n3->get_global_position();
				draw_cpp_stepper("Position X (m)", vformat("%.2f", gp.x), 0, 1, "-0.5", "+0.5");
				draw_cpp_stepper("Position Y (m)", vformat("%.2f", gp.y), 2, 3, "-0.5", "+0.5");
				draw_cpp_stepper("Position Z (m)", vformat("%.2f", gp.z), 10, 11, "-0.5", "+0.5");

				AABB box;
				if (_compute_node3d_world_aabb(n3, box) && iy + 36.0f <= body_y + main_h - 46.0f &&
					font.is_valid()) {
					Vector3 rot_deg = n3->get_rotation_degrees();
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Bounds: %.1f x %.1f x %.1fm", box.size.x, box.size.y, box.size.z),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 16.0f;
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Rot (deg): %.0f, %.0f, %.0f", rot_deg.x, rot_deg.y, rot_deg.z),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			} else if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
				Point2 gp = n2->get_global_position();
				draw_cpp_stepper("Position X (px)", vformat("%.1f", gp.x), 0, 1, "-10", "+10");
				draw_cpp_stepper("Position Y (px)", vformat("%.1f", gp.y), 2, 3, "-10", "+10");
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					Vector2 sc = n2->get_scale();
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Scale: %.2f, %.2f  |  Z: %d", sc.x, sc.y, n2->get_z_index()),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
					if (!n2->get_script_path().is_empty()) {
						font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
							"Script: " + n2->get_script_path(), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11,
							col_accent);
						iy += 18.0f;
					}
				}
			} else if (Control* ctrl = dynamic_cast<Control*>(cn)) {
				Rect2 gr = ctrl->get_global_rect();
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Rect: (%.0f, %.0f)  %.0fx%.0f", gr.position.x, gr.position.y,
							gr.size.x, gr.size.y),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			} else if (Timer* tmr = dynamic_cast<Timer*>(cn)) {
				if (iy + 36.0f <= body_y + main_h - 46.0f && font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						vformat("Wait Time: %.2fs  |  OneShot: %s", tmr->get_wait_time(),
							tmr->is_one_shot() ? "Yes" : "No"),
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_subtext);
					iy += 18.0f;
				}
			}

			// Preview Color Swatches (tints 3D material/light or 2D CanvasItem)
			if ((dynamic_cast<Node3D*>(cn) || dynamic_cast<CanvasItem*>(cn)) &&
				iy + 46.0f <= body_y + main_h - 46.0f) {
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
						"Color (C++ Sync):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 18.0f;
				const float sw_gap = 8.0f;
				const float sw_w =
					(inner_w - sw_gap * (data->swatches.size() - 1)) / (float)data->swatches.size();
				for (uint32_t s = 0; s < data->swatches.size(); s++) {
					Rect2 sr(ix + 10.0f + s * (sw_w + sw_gap), iy, sw_w, 24.0f);
					data->swatches[s].first.second = sr;
					bool match = std::get<4>(csel).is_equal_approx(data->swatches[s].first.first);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].first.first,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].second ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 32.0f;
			}

			// Bottom Inspector Actions: [Focus Node]  [Find in C++]
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				std::get<1>(data->inspector_buttons[12]) = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				std::get<1>(data->inspector_buttons[13]) =
					Rect2(ix + 10.0f + half_w + 8.0f, act_y, half_w, 28.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[12], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[13], 12);
			}
		} else if (_can_modify_selected_node() && right_w > 60.0f) {
			const SceneEntity& sel = data->entities[data->selected_entity_idx];
			float iy = body_y + 40.0f;
			const float inner_w = right_w - 20.0f;

			if (font.is_valid()) {
				font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
					"Node Name (" + std::get<1>(sel) + "):", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12,
					col_subtext);
			}
			iy += 18.0f;
			std::get<1>(data->inspector_name_field) = std::get<0>(sel);
			std::get<0>(data->inspector_name_field) = Rect2(ix + 10.0f, iy, inner_w, 30.0f);
			ui_tf_draw(data->inspector_name_field, ci, font, data->focus_field == FOCUS_NODE_NAME, 13,
				col_vp_bg, col_accent, col_border);
			iy += 42.0f;

			std::get<0>(data->inspector_buttons[0]) = "-10";
			std::get<0>(data->inspector_buttons[1]) = "+10";
			std::get<0>(data->inspector_buttons[2]) = "-10";
			std::get<0>(data->inspector_buttons[3]) = "+10";

			auto draw_prop_stepper = [&](const String& p_lbl, float p_val, int p_btn_neg,
										 int p_btn_pos) {
				if (iy + 46.0f > body_y + main_h - 48.0f) {
					return;
				}
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f), p_lbl,
						HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 16.0f;
				const float step_bw = 42.0f;
				std::get<1>(data->inspector_buttons[p_btn_neg]) = Rect2(ix + 10.0f, iy, step_bw, 26.0f);
				std::get<1>(data->inspector_buttons[p_btn_pos]) =
					Rect2(ix + 10.0f + inner_w - step_bw, iy, step_bw, 26.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_neg], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[p_btn_pos], 12);

				Rect2 val_r(
					ix + 10.0f + step_bw + 6.0f, iy, inner_w - step_bw * 2.0f - 12.0f, 26.0f);
				Renderer::canvas_item_add_rect(ci, val_r, col_vp_bg);
				if (font.is_valid() && val_r.size.x > 12.0f) {
					font->draw_string(ci,
						Point2(val_r.position.x, UIDraw::centered_baseline_y(font, val_r, 13)),
						vformat("%.0f", p_val), HORIZONTAL_ALIGNMENT_CENTER, val_r.size.x, 13,
						col_text);
				}
				iy += 34.0f;
			};

			draw_prop_stepper("Position X", std::get<2>(sel).x, 0, 1);
			draw_prop_stepper("Position Y", std::get<2>(sel).y, 2, 3);
			draw_prop_stepper("Width", std::get<3>(sel).x, 4, 5);
			draw_prop_stepper("Height", std::get<3>(sel).y, 6, 7);

			// Color Swatches
			if (iy + 46.0f <= body_y + main_h - 48.0f) {
				if (font.is_valid()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 12.0f),
						"Tint Color:", HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
				}
				iy += 18.0f;
				const float sw_gap = 8.0f;
				const float sw_w =
					(inner_w - sw_gap * (data->swatches.size() - 1)) / (float)data->swatches.size();
				for (uint32_t s = 0; s < data->swatches.size(); s++) {
					Rect2 sr(ix + 10.0f + s * (sw_w + sw_gap), iy, sw_w, 24.0f);
					data->swatches[s].first.second = sr;
					bool match = std::get<4>(sel).is_equal_approx(data->swatches[s].first.first);
					UIDraw::draw_bordered_rect(ci, sr, data->swatches[s].first.first,
						match ? Color(1, 1, 1, 1)
							  : (data->swatches[s].second ? col_accent : col_border),
						match ? 2.0f : 1.0f);
				}
				iy += 34.0f;
			}

			// Attached Texture / Script summary in Inspector
			if ((!std::get<9>(sel).is_empty() || !std::get<11>(sel).is_empty()) &&
				iy + 36.0f <= body_y + main_h - 44.0f && font.is_valid()) {
				if (!std::get<9>(sel).is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Texture: " + std::get<9>(sel), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
				if (!std::get<11>(sel).is_empty()) {
					font->draw_string(ci, Point2(ix + 10.0f, iy + 11.0f),
						"Script: " + std::get<11>(sel), HORIZONTAL_ALIGNMENT_LEFT, inner_w, 11, col_accent);
					iy += 16.0f;
				}
			}

			// Bottom Inspector Duplicate & Delete buttons
			const float act_y = body_y + main_h - 38.0f;
			if (act_y > iy) {
				const float half_w = (inner_w - 8.0f) * 0.5f;
				std::get<1>(data->inspector_buttons[8]) = Rect2(ix + 10.0f, act_y, half_w, 28.0f);
				std::get<1>(data->inspector_buttons[9]) =
					Rect2(ix + 10.0f + half_w + 8.0f, act_y, half_w, 28.0f);
				UIDraw::draw_button(ci, font, data->inspector_buttons[8], 12);
				UIDraw::draw_button(ci, font, data->inspector_buttons[9], 12);
			}
		}
	}

	// 6. Bottom OUTPUT / CONSOLE Panel
	if (std::get<9>(data->layout)) {
		UIDraw::draw_dock_panel(ci, font, bottom_r,
			"OUTPUT   --   Shortcuts: Ctrl+S Save  |  F5 Play  |  Arrow Keys Nudge Node", col_dock,
			col_dock_hdr, col_subtext, 26.0f, 80.0f);
		std::get<1>(data->dock_buttons[4]) = Rect2(bottom_r.position.x + bottom_r.size.x - 64.0f,
			bottom_r.position.y + 3.0f, 56.0f, 20.0f);
		UIDraw::draw_button(ci, font, data->dock_buttons[4], 11);

		if (font.is_valid()) {
			const float line_h = 18.0f;
			const int max_lines = MAX(1, (int)((bottom_r.size.y - 32.0f) / line_h));
			const int start_idx = MAX(0, (int)data->logs.size() - max_lines);
			float ly = bottom_r.position.y + 30.0f;
			for (int i = start_idx; i < data->logs.size(); i++) {
				Rect2 lr(bottom_r.position.x + 10.0f, ly, bottom_r.size.x - 20.0f, line_h);
				font->draw_string(ci,
					Point2(lr.position.x, UIDraw::centered_baseline_y(font, lr, 12)),
					"> " + data->logs[i], HORIZONTAL_ALIGNMENT_LEFT, lr.size.x, 12, col_text);
				ly += line_h;
			}
		}
	}

	// 7. Project Settings Modal Overlay (edits project.vltr)
	ui_buttons_clear_rects(data->ps_buttons);
	std::get<0>(data->ps_name_field) = Rect2();
	std::get<0>(data->ps_main_scene_field) = Rect2();

	if (data->show_project_settings) {
		Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), Color(0.02f, 0.03f, 0.04f, 0.72f));

		const float mw = MIN(520.0f, W - 40.0f);
		const float mh = MIN(470.0f, H - 40.0f);
		const float mx = Math::floor((W - mw) * 0.5f);
		const float my = Math::floor((H - mh) * 0.5f);
		Rect2 modal_r(mx, my, mw, mh);

		UIDraw::draw_bordered_rect(ci, modal_r, col_dock, col_accent, 2.0f);
		Rect2 mhdr(mx + 2.0f, my + 2.0f, mw - 4.0f, 36.0f);
		Renderer::canvas_item_add_rect(ci, mhdr, col_dock_hdr);
		if (font.is_valid()) {
			font->draw_string(ci,
				Point2(mx + 16.0f, UIDraw::centered_baseline_y(font, mhdr, 14)),
				"PROJECT SETTINGS  (project.vltr)", HORIZONTAL_ALIGNMENT_LEFT, mw - 32.0f, 14,
				col_text);
		}

		float cy = my + 50.0f;
		const float inner_x = mx + 18.0f;
		const float inner_w = mw - 36.0f;

		if (font.is_valid()) {
			font->draw_string(ci, Point2(inner_x, cy + 12.0f), "Project Name:",
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->ps_name_field) = Rect2(inner_x, cy, inner_w, 30.0f);
		ui_tf_draw(data->ps_name_field, ci, font, data->focus_field == FOCUS_PS_NAME, 13, col_vp_bg,
			col_accent, col_border);
		cy += 40.0f;

		if (font.is_valid()) {
			font->draw_string(ci, Point2(inner_x, cy + 12.0f), "Main Scene:",
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 12, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->ps_main_scene_field) = Rect2(inner_x, cy, inner_w, 30.0f);
		ui_tf_draw(data->ps_main_scene_field, ci, font, data->focus_field == FOCUS_PS_MAIN_SCENE, 13,
			col_vp_bg, col_accent, col_border);
		cy += 42.0f;

		auto draw_modal_stepper = [&](const String& p_lbl, uint32_t p_val, int p_dec, int p_inc) {
			if (font.is_valid()) {
				font->draw_string(ci, Point2(inner_x, cy + 18.0f), p_lbl,
					HORIZONTAL_ALIGNMENT_LEFT, inner_w * 0.45f, 13, col_text);
			}
			const float bw = 48.0f;
			const float val_w = 78.0f;
			const float right_edge = inner_x + inner_w;
			std::get<1>(data->ps_buttons[p_inc]) = Rect2(right_edge - bw, cy, bw, 28.0f);
			Rect2 vr(right_edge - bw - 6.0f - val_w, cy, val_w, 28.0f);
			std::get<1>(data->ps_buttons[p_dec]) = Rect2(vr.position.x - 6.0f - bw, cy, bw, 28.0f);

			UIDraw::draw_button(ci, font, data->ps_buttons[p_dec], 12);
			Renderer::canvas_item_add_rect(ci, vr, col_vp_bg);
			if (font.is_valid()) {
				font->draw_string(ci, Point2(vr.position.x, UIDraw::centered_baseline_y(font, vr, 13)),
					itos((int64_t)p_val), HORIZONTAL_ALIGNMENT_CENTER, vr.size.x, 13, col_text);
			}
			UIDraw::draw_button(ci, font, data->ps_buttons[p_inc], 12);
			cy += 36.0f;
		};

		draw_modal_stepper("Window Width", data->ps_draft.config.window_width, 0, 1);
		draw_modal_stepper("Window Height", data->ps_draft.config.window_height, 2, 3);
		draw_modal_stepper(
			"Physics Ticks / Sec", data->ps_draft.config.physics_ticks_per_second, 4, 5);

		cy += 4.0f;
		const uint32_t fl = data->ps_draft.header.flags;
		std::get<0>(data->ps_buttons[6]) = (fl & PROJECT_FLAG_VSYNC) ? "VSync: ON" : "VSync: OFF";
		std::get<0>(data->ps_buttons[7]) =
			(fl & PROJECT_FLAG_RESIZABLE) ? "Resizable: ON" : "Resizable: OFF";
		std::get<0>(data->ps_buttons[8]) =
			(fl & PROJECT_FLAG_BORDERLESS) ? "Borderless: ON" : "Borderless: OFF";
		std::get<0>(data->ps_buttons[9]) = (fl & PROJECT_FLAG_USE_3D) ? "3D Mode: ON" : "3D Mode: OFF";

		const float half_w = (inner_w - 10.0f) * 0.5f;
		std::get<1>(data->ps_buttons[6]) = Rect2(inner_x, cy, half_w, 30.0f);
		std::get<1>(data->ps_buttons[7]) = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[6], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[7], 12);
		cy += 38.0f;

		std::get<1>(data->ps_buttons[8]) = Rect2(inner_x, cy, half_w, 30.0f);
		std::get<1>(data->ps_buttons[9]) = Rect2(inner_x + half_w + 10.0f, cy, half_w, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[8], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[9], 12);

		// Footer Cancel & Save buttons
		const float fy = my + mh - 44.0f;
		std::get<1>(data->ps_buttons[11]) = Rect2(inner_x + inner_w - 122.0f, fy, 122.0f, 30.0f);
		std::get<1>(data->ps_buttons[10]) =
			Rect2(std::get<1>(data->ps_buttons[11]).position.x - 94.0f, fy, 86.0f, 30.0f);
		UIDraw::draw_button(ci, font, data->ps_buttons[10], 12);
		UIDraw::draw_button(ci, font, data->ps_buttons[11], 12);
	}
}

void EditorUI::finalize()
{
	if (!data) {
		return;
	}
	if (data->live_scenetree_active) {
		data->launched_directly_to_play = false;
		stop_play();
	}
	teardown_cpp_preview();
	ui_ctx_teardown(data->ui, &EditorUI::handle_input_event);
	memdelete(data);
	data = nullptr;
	_initialized = false;
}

void EditorUI::_back_to_project_list()
{
	if (data) {
		data->pending_return_to_pm = true;
	}
}

void EditorUI::_switch_view_2d()
{
	if (data) {
		data->view_mode = VIEW_2D;
		data->focus_field = FOCUS_NONE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_switch_view_3d()
{
	if (data) {
		data->view_mode = VIEW_3D;
		data->focus_field = FOCUS_NONE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_switch_view_script()
{
	if (data) {
		data->view_mode = VIEW_SCRIPT;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_add_node()
{
	if (!data) {
		return;
	}
	SceneEntity ent = make_scene_entity();
	std::get<0>(ent) = vformat("Sprite2D_%d", data->next_entity_serial++);
	std::get<1>(ent) = "Sprite2D";
	float offset = 36.0f * ((data->entities.size() % 5));
	std::get<2>(ent) = Vector2(140.0f + offset, 120.0f + offset);
	std::get<3>(ent) = Size2(88.0f, 72.0f);
	std::get<4>(ent) = data->swatches[data->entities.size() % data->swatches.size()].first.first;
	std::get<6>(ent) = Vector2(120.0f + offset, -110.0f);
	data->entities.push_back(ent);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Added node: " + std::get<0>(ent));
}

void EditorUI::_save_all()
{
	if (!data) {
		return;
	}
	save_scene();
	bool saved_cpp = false;
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		String low = data->open_file_path.to_lower();
		saved_cpp = low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp");
		save_open_text_file();
	}
	if (saved_cpp && data->build_pid == 0 && _is_project_cpp_build_stale(data->project_path)) {
		_build_game();
	}
}

void EditorUI::_build_game()
{
	if (!data || data->playing) {
		return;
	}
	if (data->build_pid != 0) {
		add_log("A build is already running.");
		return;
	}
	if (!data->open_file_path.is_empty() && data->script_dirty) {
		save_open_text_file();
	}
	if (data->scene_dirty) {
		save_scene();
	}

#if defined(WINDOWS_ENABLED)
	teardown_cpp_preview();
#endif

	String err_msg;
	ProcessID pid = 0;
	String log_path;
	if (!_start_project_build_process(
			data->project_path, data->project_name, &pid, &log_path, &err_msg)) {
		add_log("Build launch error: " + err_msg);
		return;
	}

	data->build_pid = pid;
	data->build_log_path = log_path;
	data->build_log_offset = 0;
	data->build_start_msec = OS::get_ticks_msec();
	add_log(String("Running res://") + _primary_build_script_name() + " ...");
	std::get<8>(data->ui) = true;
}

void EditorUI::_toggle_play()
{
	if (!data) {
		return;
	}
	if (data->playing) {
		stop_play();
	}
	else {
		start_play();
	}
}

void EditorUI::_stop_and_edit()
{
	if (!data) {
		return;
	}
	data->launched_directly_to_play = false;
	stop_play();
}

void EditorUI::_reset_simulation()
{
	if (!data) {
		return;
	}
	data->play_time = 0.0;
	for (uint32_t i = 0; i < data->entities.size(); i++) {
		std::get<5>(data->entities[i]) = std::get<2>(data->entities[i]);
	}
	std::get<8>(data->ui) = true;
}

void EditorUI::_reset_camera_view()
{
	if (!data) {
		return;
	}
	data->pan_2d = Vector2();
	data->zoom_2d_auto = true;
	data->use_game_cam_3d = false;
	if (data->cpp_preview_active) {
		data->orbit_target_3d = data->default_orbit_target_3d;
		data->orbit_distance = data->default_orbit_distance;
		data->orbit_yaw = data->default_orbit_yaw;
		data->orbit_pitch = data->default_orbit_pitch;
	} else {
		data->orbit_yaw = 0.65f;
		data->orbit_pitch = 0.42f;
	}
	std::get<8>(data->ui) = true;
	add_log("Reset viewport camera.");
}

void EditorUI::_focus_selected_node()
{
	if (!data || !_can_modify_selected_node()) {
		return;
	}
	if (data->cpp_preview_active) {
		Node* cn = std::get<0>(data->cpp_nodes[data->selected_cpp_idx]);
		if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
			AABB box;
			if (_compute_node3d_world_aabb(n3, box)) {
				data->orbit_target_3d = box.get_center();
				float radius = MAX(0.8f, box.get_longest_axis_size());
				data->orbit_distance = CLAMP(radius * 1.65f, 3.0f, 160.0f);
			} else {
				data->orbit_target_3d = n3->get_global_position();
			}
			data->use_game_cam_3d = false;
			if (data->view_mode != VIEW_3D) {
				data->view_mode = VIEW_3D;
			}
			std::get<8>(data->ui) = true;
			return;
		}
		if (dynamic_cast<Node2D*>(cn) || dynamic_cast<Control*>(cn)) {
			const Size2 canvas_sz(
				MAX(320.0f, (float)data->project_data.config.window_width),
				MAX(240.0f, (float)data->project_data.config.window_height));
			Rect2 local_r;
			if (_compute_node2d_world_rect(cn, canvas_sz, local_r)) {
				if (data->view_mode != VIEW_2D) {
					data->view_mode = VIEW_2D;
				}
				const float z = MAX(0.15f, data->zoom_2d);
				Point2 center = local_r.get_center();
				data->pan_2d = (data->center_viewport_rect.size * 0.5f) - Vector2(20.0f, 36.0f) - center * z;
				std::get<8>(data->ui) = true;
			}
			return;
		}
	}
}

void EditorUI::_toggle_preview_camera_mode()
{
	if (!data || !data->cpp_preview_active || !data->game_cam_3d) {
		return;
	}
	data->use_game_cam_3d = !data->use_game_cam_3d;
	add_log(data->use_game_cam_3d
				? "3D Viewport: Switched to C++ Game Camera3D view."
				: "3D Viewport: Switched to Free Editor Orbit Camera.");
	std::get<8>(data->ui) = true;
}

void EditorUI::_reload_cpp_preview()
{
	if (!data || data->playing) {
		return;
	}
	if (_is_project_cpp_build_stale(data->project_path) && data->build_pid == 0) {
		_build_game();
		return;
	}
	if (refresh_cpp_preview(false)) {
		add_log(vformat("Reloaded live C++ preview (%d nodes).", (int)data->cpp_nodes.size()));
	} else if (_project_has_cpp_sources(data->project_path) && data->build_pid == 0) {
		_build_game();
	}
}

void EditorUI::_find_selected_in_cpp()
{
	if (!data || !data->cpp_preview_active || !_can_modify_selected_node()) {
		return;
	}
	const CppNodeEntry& csel = data->cpp_nodes[data->selected_cpp_idx];
	const String node_nm = std::get<1>(csel);
	const String type_nm = std::get<2>(csel);

	Vector<String> cpp_files;
	if (!data->open_file_path.is_empty() && data->open_file_path.to_lower().ends_with(".cpp")) {
		cpp_files.push_back(data->open_file_path);
	}
	const String dirs[2] = { data->project_path, data->project_path.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir()) {
				String low = it.to_lower();
				if (low.ends_with(".cpp") || low.ends_with(".h") || low.ends_with(".hpp")) {
					String fp = dirs[d].path_join(it);
					if (!cpp_files.has(fp)) {
						cpp_files.push_back(fp);
					}
				}
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}

	String quoted = "\"" + node_nm + "\"";
	// Handle indexed names like Checkpoint_1 -> "Checkpoint_%d" prefix fallback
	String base_prefix = node_nm;
	int us_pos = node_nm.rfind("_");
	if (us_pos > 0) {
		base_prefix = node_nm.substr(0, us_pos);
	}

	String best_file;
	int best_line = -1;
	int best_score = 0;
	for (int f = 0; f < cpp_files.size(); f++) {
		Error err = OK;
		String txt = FileAccess::get_file_as_string(cpp_files[f], &err);
		if (err != OK || txt.is_empty()) {
			continue;
		}
		Vector<String> lines = txt.split("\n", true);
		for (int l = 0; l < lines.size(); l++) {
			const String& ln = lines[l];
			int score = 0;
			if (ln.contains(quoted)) {
				score = ln.contains("set_name") ? 100 : 90;
			} else if (ln.contains("class " + node_nm) || ln.contains("struct " + node_nm)) {
				score = 85;
			} else if (base_prefix.length() >= 4 && ln.contains("\"" + base_prefix)) {
				score = 70;
			} else if (node_nm.length() >= 3 && ln.contains(node_nm)) {
				score = 50;
			} else if (type_nm.length() >= 4 && ln.contains(type_nm)) {
				score = 20;
			}
			if (score > best_score) {
				best_score = score;
				best_file = cpp_files[f];
				best_line = l;
				if (score == 100) {
					break;
				}
			}
		}
		if (best_score == 100) {
			break;
		}
	}

	if (!best_file.is_empty() && best_line >= 0) {
		if (data->open_file_path != best_file || !data->script_dirty) {
			open_text_file(best_file);
		}
		data->view_mode = VIEW_SCRIPT;
		data->focus_field = FOCUS_SCRIPT_EDITOR;
		data->caret_line = CLAMP(best_line, 0, MAX(0, (int)data->script_lines.size() - 1));
		data->script_scroll_line = MAX(0, data->caret_line - 6);
		add_log(vformat("Jumped to '%s' in res://%s:%d", node_nm, best_file.get_file(), best_line + 1));
		std::get<8>(data->ui) = true;
	} else {
		add_log("Could not find '" + node_nm + "' in project C++ sources.");
	}
}

void EditorUI::_refresh_files()
{
	if (!data) {
		return;
	}
	scan_project_files();
	add_log(vformat("Refreshed res:// (%d items)", data->files.size()));
}

void EditorUI::_new_script_file()
{
	if (!data || data->project_path.is_empty()) {
		return;
	}
	String path = data->project_path.path_join("main.gd");
	int idx = 1;
	while (FileAccess::exists(path)) {
		path = data->project_path.path_join(vformat("script_%d.gd", idx++));
	}
	Ref<FileAccess> fa = FileAccess::open(path, FileAccess::WRITE);
	if (fa.is_valid()) {
		fa->store_line("# Voltaire Script");
		fa->store_line("extends Node2D");
		fa->store_line("");
		fa->store_line("func _ready() -> void:");
		fa->store_line("    print(\"Hello from Voltaire!\")");
		fa->close();
		scan_project_files();
		open_text_file(path);
		_switch_view_script();
		add_log("Created script: res://" + path.get_file());
	}
}

void EditorUI::_clear_output()
{
	if (data) {
		data->logs.clear();
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_duplicate_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	SceneEntity copy = data->entities[data->selected_entity_idx];
	std::get<0>(copy) = vformat("%s_%d", std::get<0>(copy), data->next_entity_serial++);
	std::get<2>(copy) += Vector2(24.0f, 24.0f);
	data->entities.push_back(copy);
	data->selected_entity_idx = (int)data->entities.size() - 1;
	data->scene_dirty = true;
	add_log("Duplicated node as " + std::get<0>(copy));
}

void EditorUI::_delete_selected_node()
{
	if (!_can_delete_selected_node()) {
		return;
	}
	String removed = std::get<0>(data->entities[data->selected_entity_idx]);
	data->entities.remove_at(data->selected_entity_idx);
	data->selected_entity_idx = MIN(data->selected_entity_idx, (int)data->entities.size() - 1);
	data->scene_dirty = true;
	add_log("Removed node: " + removed);
}

static void _nudge_selected_editor_node_pos(
	const Vector3& p_delta_3d, const Vector2& p_delta_2d, bool p_allow_entity_2d)
{
	if (!EditorUI::_can_modify_selected_node()) {
		return;
	}
	EditorUI::Data* d = EditorUI::data;
	if (d->cpp_preview_active) {
		Node* cn = std::get<0>(d->cpp_nodes[d->selected_cpp_idx]);
		if (Node3D* n3 = dynamic_cast<Node3D*>(cn)) {
			Vector3 old_loc = n3->get_position();
			Vector3 old_glob = n3->get_global_position();
			n3->set_global_position(old_glob + p_delta_3d);
			Vector3 new_loc = n3->get_position();
			Vector3 new_glob = n3->get_global_position();
			EditorUI::sync_cpp_selected_node_position(
				n3, true, old_loc, new_loc, old_glob, new_glob);
			std::get<8>(d->ui) = true;
		} else if (p_allow_entity_2d) {
			if (Node2D* n2 = dynamic_cast<Node2D*>(cn)) {
				Point2 old_loc = n2->get_position();
				Point2 old_glob = n2->get_global_position();
				n2->set_global_position(old_glob + p_delta_2d);
				n2->queue_redraw();
				Point2 new_loc = n2->get_position();
				Point2 new_glob = n2->get_global_position();
				EditorUI::sync_cpp_selected_node_position(n2, false,
					Vector3(old_loc.x, old_loc.y, 0.0f), Vector3(new_loc.x, new_loc.y, 0.0f),
					Vector3(old_glob.x, old_glob.y, 0.0f), Vector3(new_glob.x, new_glob.y, 0.0f));
				std::get<8>(d->ui) = true;
			}
		}
	} else if (p_allow_entity_2d) {
		std::get<2>(d->entities[d->selected_entity_idx]) += p_delta_2d;
		d->scene_dirty = true;
		std::get<8>(d->ui) = true;
	}
}

void EditorUI::_nudge_pos_x_neg()
{
	_nudge_selected_editor_node_pos(Vector3(-0.5f, 0.0f, 0.0f), Vector2(-10.0f, 0.0f), true);
}

void EditorUI::_nudge_pos_x_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.5f, 0.0f, 0.0f), Vector2(10.0f, 0.0f), true);
}

void EditorUI::_nudge_pos_y_neg()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, -0.5f, 0.0f), Vector2(0.0f, -10.0f), true);
}

void EditorUI::_nudge_pos_y_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.5f, 0.0f), Vector2(0.0f, 10.0f), true);
}

void EditorUI::_nudge_pos_z_neg()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.0f, -0.5f), Vector2(), false);
}

void EditorUI::_nudge_pos_z_pos()
{
	_nudge_selected_editor_node_pos(Vector3(0.0f, 0.0f, 0.5f), Vector2(), false);
}

void EditorUI::_nudge_size_w_neg()
{
	if (_can_modify_selected_node()) {
		SceneEntity& e = data->entities[data->selected_entity_idx];
		std::get<3>(e).x = MAX(16.0f, std::get<3>(e).x - 10.0f);
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_w_pos()
{
	if (_can_modify_selected_node()) {
		std::get<3>(data->entities[data->selected_entity_idx]).x += 10.0f;
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_h_neg()
{
	if (_can_modify_selected_node()) {
		SceneEntity& e = data->entities[data->selected_entity_idx];
		std::get<3>(e).y = MAX(16.0f, std::get<3>(e).y - 10.0f);
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_nudge_size_h_pos()
{
	if (_can_modify_selected_node()) {
		std::get<3>(data->entities[data->selected_entity_idx]).y += 10.0f;
		data->scene_dirty = true;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_open_project_settings()
{
	if (!data) {
		return;
	}
	data->ps_draft = data->project_data;
	ui_tf_set_text(data->ps_name_field, String::utf8(data->ps_draft.config.project_name));
	ui_tf_set_text(data->ps_main_scene_field, String::utf8(data->ps_draft.config.main_scene));
	data->show_project_settings = true;
	data->focus_field = FOCUS_PS_NAME;
	std::get<8>(data->ui) = true;
}

void EditorUI::_close_project_settings()
{
	if (!data) {
		return;
	}
	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	std::get<8>(data->ui) = true;
}

void EditorUI::_save_project_settings()
{
	if (!data) {
		return;
	}
	String new_name = std::get<1>(data->ps_name_field).strip_edges();
	if (new_name.is_empty()) {
		new_name = "Voltaire Project";
	}
	String new_scene = std::get<1>(data->ps_main_scene_field).strip_edges();
	if (new_scene.is_empty()) {
		new_scene = "res://main.vscn";
	}

	vltr_copy_cstr(data->ps_draft.config.project_name, sizeof(data->ps_draft.config.project_name),
		new_name.utf8().get_data());
	vltr_copy_cstr(data->ps_draft.config.main_scene, sizeof(data->ps_draft.config.main_scene),
		new_scene.utf8().get_data());

	data->project_data = data->ps_draft;
	data->project_name = new_name;

	String proj_path = data->project_path.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_path, FileAccess::WRITE);
	if (fa.is_valid()) {
		fa->store_buffer((const uint8_t*)&data->project_data, sizeof(VoltaireProjectFile));
		fa->close();
		scan_project_files();
		add_log(vformat("Saved project.vltr (%s, %dx%d)", data->project_name,
			data->project_data.config.window_width, data->project_data.config.window_height));
	}
	else {
		add_log("ERROR: Failed to write " + proj_path);
	}

	if (DisplayServer::is_initialized()) {
		DisplayServer::window_set_title(
			data->project_name + " - Voltaire Editor", DisplayServerEnums::MAIN_WINDOW_ID);
	}

	data->show_project_settings = false;
	data->focus_field = FOCUS_NONE;
	std::get<8>(data->ui) = true;
}

void EditorUI::_ps_width_dec()
{
	if (data) {
		data->ps_draft.config.window_width = MAX(320u,
			data->ps_draft.config.window_width > 80u ? data->ps_draft.config.window_width - 80u
													: 320u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_width_inc()
{
	if (data) {
		data->ps_draft.config.window_width = MIN(7680u, data->ps_draft.config.window_width + 80u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_height_dec()
{
	if (data) {
		data->ps_draft.config.window_height = MAX(240u,
			data->ps_draft.config.window_height > 45u ? data->ps_draft.config.window_height - 45u
													 : 240u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_height_inc()
{
	if (data) {
		data->ps_draft.config.window_height = MIN(4320u, data->ps_draft.config.window_height + 45u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_ticks_dec()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MAX(10u, data->ps_draft.config.physics_ticks_per_second > 10u
						 ? data->ps_draft.config.physics_ticks_per_second - 10u
						 : 10u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_ticks_inc()
{
	if (data) {
		data->ps_draft.config.physics_ticks_per_second =
			MIN(240u, data->ps_draft.config.physics_ticks_per_second + 10u);
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_vsync()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_VSYNC;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_resizable()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_RESIZABLE;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_borderless()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_BORDERLESS;
		std::get<8>(data->ui) = true;
	}
}

void EditorUI::_ps_toggle_use_3d()
{
	if (data) {
		data->ps_draft.header.flags ^= PROJECT_FLAG_USE_3D;
		std::get<8>(data->ui) = true;
	}
}

#include "servers/display/display_server.h"

static inline bool _is_word_char(char32_t c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static inline int _prev_word_boundary(const String& s, int pos)
{
	pos = CLAMP(pos, 0, s.length());
	while (pos > 0 && !_is_word_char(s[pos - 1])) {
		pos--;
	}
	while (pos > 0 && _is_word_char(s[pos - 1])) {
		pos--;
	}
	return pos;
}

static inline int _next_word_boundary(const String& s, int pos)
{
	int len = s.length();
	pos = CLAMP(pos, 0, len);
	while (pos < len && _is_word_char(s[pos])) {
		pos++;
	}
	while (pos < len && !_is_word_char(s[pos])) {
		pos++;
	}
	return pos;
}

int ui_tf_hit_test_cursor(const UITextField& p_tf, const Ref<Font>& p_font, int p_font_size, float p_mouse_x)
{
	if (p_font.is_null() || std::get<1>(p_tf).is_empty()) {
		return 0;
	}
	float local_x = p_mouse_x - (std::get<0>(p_tf).position.x + 10.0f) + std::get<5>(p_tf);
	if (local_x <= 0.0f) {
		return 0;
	}
	int len = std::get<1>(p_tf).length();
	float prev_w = 0.0f;
	for (int i = 1; i <= len; i++) {
		float w =
			p_font->get_string_size(std::get<1>(p_tf).substr(0, i), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size)
				.x;
		if (local_x < (prev_w + w) * 0.5f) {
			return i - 1;
		}
		prev_w = w;
	}
	return len;
}

bool ui_tf_handle_mouse_button(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (p_event.type != InputEventType::MOUSE_BUTTON ||
		p_event.mouse_button.button_index != MouseButton::LEFT) {
		return false;
	}
	if (!p_event.is_pressed()) {
		if (std::get<6>(r_tf)) {
			std::get<6>(r_tf) = false;
			return true;
		}
		return false;
	}
	if (!std::get<0>(r_tf).has_point(p_event.mouse_button.position)) {
		std::get<6>(r_tf) = false;
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	if (p_event.mouse_button.double_click) {
		ui_tf_select_all(r_tf);
		std::get<6>(r_tf) = false;
		return true;
	}

	int idx = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_button.position.x);
	std::get<3>(r_tf) = idx;
	if (!p_event.is_shift_pressed()) {
		std::get<4>(r_tf) = idx;
	}
	std::get<6>(r_tf) = true;
	return true;
}

bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size)
{
	if (!std::get<6>(r_tf) || p_event.type != InputEventType::MOUSE_MOTION) {
		return false;
	}
	int next = ui_tf_hit_test_cursor(r_tf, p_font, p_font_size, p_event.mouse_motion.position.x);
	if (next != std::get<3>(r_tf)) {
		std::get<3>(r_tf) = next;
		return true;
	}
	return false;
}

bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char)
{
	if (p_key_event.type != InputEventType::KEY || !p_key_event.is_pressed()) {
		return false;
	}

	int len = std::get<1>(r_tf).length();
	std::get<3>(r_tf) = CLAMP(std::get<3>(r_tf), 0, len);
	std::get<4>(r_tf) = CLAMP(std::get<4>(r_tf), 0, len);

	const Key code = p_key_event.key.keycode;
	const bool ctrl = p_key_event.is_ctrl_pressed() || p_key_event.is_meta_pressed();
	const bool shift = p_key_event.is_shift_pressed();

	auto erase_selection = [&]() -> bool {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a == sel_b) {
			return false;
		}
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, sel_a) + std::get<1>(r_tf).substr(sel_b);
		std::get<3>(r_tf) = std::get<4>(r_tf) = sel_a;
		return true;
	};

	// Select All (Ctrl+A)
	if (ctrl && code == Key::A) {
		ui_tf_select_all(r_tf);
		return true;
	}

	// Copy / Cut (Ctrl+C / Ctrl+X)
	if (ctrl && (code == Key::C || code == Key::X)) {
		int sel_a = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
		int sel_b = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
		if (sel_a < sel_b && DisplayServer::is_initialized()) {
			DisplayServer::clipboard_set(std::get<1>(r_tf).substr(sel_a, sel_b - sel_a));
			if (code == Key::X) {
				erase_selection();
			}
			return true;
		}
		return false;
	}

	// Paste (Ctrl+V)
	if (ctrl && code == Key::V && DisplayServer::is_initialized()) {
		String clip = DisplayServer::clipboard_get().replace("\r", "").replace("\n", "");
		if (p_disallow_char != 0) {
			clip = clip.replace(String::chr(p_disallow_char), "_");
		}
		bool changed = erase_selection();
		if (!clip.is_empty()) {
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + clip + std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) += clip.length();
			std::get<4>(r_tf) = std::get<3>(r_tf);
			changed = true;
		}
		return changed;
	}

	// Caret navigation
	if (code == Key::LEFT || code == Key::RIGHT || code == Key::HOME || code == Key::END) {
		int next = std::get<3>(r_tf);
		if (code == Key::LEFT) {
			if (!shift && std::get<3>(r_tf) != std::get<4>(r_tf)) {
				next = MIN(std::get<3>(r_tf), std::get<4>(r_tf));
			}
			else {
				next = ctrl ? _prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf)) : MAX(0, std::get<3>(r_tf) - 1);
			}
		}
		else if (code == Key::RIGHT) {
			if (!shift && std::get<3>(r_tf) != std::get<4>(r_tf)) {
				next = MAX(std::get<3>(r_tf), std::get<4>(r_tf));
			}
			else {
				next = ctrl ? _next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf)) : MIN(len, std::get<3>(r_tf) + 1);
			}
		}
		else if (code == Key::HOME) {
			next = 0;
		}
		else if (code == Key::END) {
			next = len;
		}
		std::get<3>(r_tf) = next;
		if (!shift) {
			std::get<4>(r_tf) = std::get<3>(r_tf);
		}
		return true;
	}

	// Backspace
	if (code == Key::BACKSPACE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) > 0) {
			int del_from = ctrl ? _prev_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf)) : (std::get<3>(r_tf) - 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, del_from) + std::get<1>(r_tf).substr(std::get<3>(r_tf));
			std::get<3>(r_tf) = std::get<4>(r_tf) = del_from;
			return true;
		}
		return false;
	}

	// Delete
	if (code == Key::KEY_DELETE) {
		if (erase_selection()) {
			return true;
		}
		if (std::get<3>(r_tf) < len) {
			int del_to = ctrl ? _next_word_boundary(std::get<1>(r_tf), std::get<3>(r_tf)) : (std::get<3>(r_tf) + 1);
			std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + std::get<1>(r_tf).substr(del_to);
			std::get<4>(r_tf) = std::get<3>(r_tf);
			return true;
		}
		return false;
	}

	// Printable character insertion (replaces selection if active)
	char32_t ch = p_key_event.key.unicode;
	if (ch >= 32 && ch != 127 && ch != p_disallow_char && !ctrl) {
		erase_selection();
		std::get<1>(r_tf) = std::get<1>(r_tf).substr(0, std::get<3>(r_tf)) + String::chr(ch) + std::get<1>(r_tf).substr(std::get<3>(r_tf));
		std::get<3>(r_tf) += 1;
		std::get<4>(r_tf) = std::get<3>(r_tf);
		return true;
	}

	return false;
}

void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve)
{
	UIDraw::draw_bordered_rect(
		p_ci, std::get<0>(p_tf), p_bg, p_focused ? p_accent : p_border, p_focused ? 2.0f : 1.0f);

	const float max_w = std::get<0>(p_tf).size.x - 20.0f - p_right_reserve;
	if (p_font.is_null() || max_w <= 12.0f) {
		return;
	}

	const float text_x = std::get<0>(p_tf).position.x + 10.0f;
	const float base_y = UIDraw::centered_baseline_y(p_font, std::get<0>(p_tf), p_font_size);

	if (std::get<1>(p_tf).is_empty()) {
		if (!std::get<2>(p_tf).is_empty()) {
			p_font->draw_string(p_ci, Point2(text_x, base_y), std::get<2>(p_tf),
				HORIZONTAL_ALIGNMENT_LEFT, max_w, p_font_size, Color(0.58f, 0.64f, 0.72f, 1.0f));
		}
		if (p_focused) {
			float caret_h = MAX(12.0f, std::get<0>(p_tf).size.y - 14.0f);
			float caret_y = std::get<0>(p_tf).position.y + (std::get<0>(p_tf).size.y - caret_h) * 0.5f;
			Renderer::canvas_item_add_rect(p_ci, Rect2(text_x, caret_y, 2.0f, caret_h), p_accent);
		}
		return;
	}

	int len = std::get<1>(p_tf).length();
	int cur = CLAMP(std::get<3>(p_tf), 0, len);
	int anc = CLAMP(std::get<4>(p_tf), 0, len);

	auto prefix_w = [&](int idx) -> float {
		if (idx <= 0) {
			return 0.0f;
		}
		return p_font
			->get_string_size(std::get<1>(p_tf).substr(0, idx), HORIZONTAL_ALIGNMENT_LEFT, -1, p_font_size)
			.x;
	};

	float cur_px = prefix_w(cur);
	float sx = std::get<5>(p_tf);
	if (cur_px - sx > max_w - 4.0f) {
		sx = cur_px - max_w + 4.0f;
	}
	else if (cur_px - sx < 0.0f) {
		sx = cur_px;
	}
	std::get<5>(const_cast<UITextField&>(p_tf)) = MAX(0.0f, sx);

	// Find visible character slice [vis_start, vis_end) that fits inside max_w
	int vis_start = 0;
	while (vis_start < len && prefix_w(vis_start + 1) <= sx) {
		vis_start++;
	}
	float start_px = prefix_w(vis_start);
	int vis_end = vis_start;
	while (vis_end < len && (prefix_w(vis_end + 1) - start_px) <= max_w) {
		vis_end++;
	}

	const float caret_h = MAX(12.0f, std::get<0>(p_tf).size.y - 12.0f);
	const float caret_y = std::get<0>(p_tf).position.y + (std::get<0>(p_tf).size.y - caret_h) * 0.5f;

	// Draw selection highlight rectangle
	if (p_focused && cur != anc) {
		int sel_a = CLAMP(MIN(cur, anc), vis_start, vis_end);
		int sel_b = CLAMP(MAX(cur, anc), vis_start, vis_end);
		if (sel_b > sel_a) {
			float x0 = text_x + (prefix_w(sel_a) - start_px);
			float x1 = text_x + (prefix_w(sel_b) - start_px);
			Renderer::canvas_item_add_rect(p_ci, Rect2(x0, caret_y, x1 - x0, caret_h),
				Color(p_accent.r, p_accent.g, p_accent.b, 0.32f));
		}
	}

	// Draw visible std::get<1>(p_tf) slice
	String vis_str = std::get<1>(p_tf).substr(vis_start, vis_end - vis_start);
	p_font->draw_string(p_ci, Point2(text_x, base_y), vis_str, HORIZONTAL_ALIGNMENT_LEFT, max_w,
		p_font_size, Color(0.92f, 0.94f, 0.96f, 1.0f));

	// Draw vertical caret bar
	if (p_focused) {
		float caret_x = text_x + CLAMP(cur_px - start_px, 0.0f, max_w);
		Renderer::canvas_item_add_rect(p_ci, Rect2(caret_x, caret_y, 2.0f, caret_h), p_accent);
	}
}

void ui_ctx_initialize(
	UIContext& r_ui, RID p_viewport_rid, Size2i p_size, Size2i p_default_size, Input::EventDispatchFunc p_handler)
{
	std::get<3>(r_ui) = (p_size.x > 0 && p_size.y > 0) ? p_size : p_default_size;

	if (p_viewport_rid.is_valid()) {
		std::get<0>(r_ui) = p_viewport_rid;
		std::get<7>(r_ui) = false;
	}
	else {
		std::get<0>(r_ui) = Renderer::viewport_create();
		std::get<7>(r_ui) = true;
	}

	std::get<1>(r_ui) = Renderer::canvas_create();
	Renderer::viewport_attach_canvas(std::get<0>(r_ui), std::get<1>(r_ui));
	Renderer::viewport_set_size(std::get<0>(r_ui), std::get<3>(r_ui).x, std::get<3>(r_ui).y);
	Renderer::viewport_set_active(std::get<0>(r_ui), true);
	Renderer::viewport_set_update_mode(std::get<0>(r_ui), RSE::VIEWPORT_UPDATE_ALWAYS);
	Renderer::viewport_attach_to_screen(std::get<0>(r_ui), Rect2(0, 0, std::get<3>(r_ui).x, std::get<3>(r_ui).y),
		DisplayServerEnums::MAIN_WINDOW_ID);

	std::get<2>(r_ui) = Renderer::canvas_item_create();
	Renderer::canvas_item_set_parent(std::get<2>(r_ui), std::get<1>(r_ui));
	Renderer::canvas_item_set_visible(std::get<2>(r_ui), true);

	if (ThemeDB::is_initialized()) {
		std::get<5>(r_ui) = ThemeDB::get_fallback_font();
	}

	if (p_handler && Input::is_initialized() && Input::data) {
		std::get<6>(r_ui) = Input::data->event_dispatch_function;
		Input::set_event_dispatch_function(p_handler);
	}

	std::get<8>(r_ui) = true;
}

void ui_ctx_teardown(UIContext& r_ui, Input::EventDispatchFunc p_handler)
{
	if (p_handler && Input::is_initialized() && Input::data &&
		Input::data->event_dispatch_function == p_handler) {
		Input::set_event_dispatch_function(std::get<6>(r_ui));
	}
	std::get<6>(r_ui) = nullptr;

	if (std::get<2>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<2>(r_ui));
		std::get<2>(r_ui) = RID();
	}
	if (std::get<1>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<1>(r_ui));
		std::get<1>(r_ui) = RID();
	}
	if (std::get<7>(r_ui) && std::get<0>(r_ui).is_valid()) {
		Renderer::free_rid(std::get<0>(r_ui));
		std::get<0>(r_ui) = RID();
	}
	std::get<7>(r_ui) = false;
}

void ui_ctx_forward_input(const UIContext& p_ui, const InputEvent& p_event, Input::EventDispatchFunc p_handler)
{
	if (std::get<6>(p_ui) && std::get<6>(p_ui) != p_handler) {
		std::get<6>(p_ui)(p_event);
	}
}

bool ui_ctx_sync_window_size(UIContext& r_ui)
{
	if (!DisplayServer::is_initialized()) {
		return false;
	}
	Size2i ds_size = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
	if (ds_size.x > 0 && ds_size.y > 0 && ds_size != std::get<3>(r_ui)) {
		std::get<3>(r_ui) = ds_size;
		Renderer::viewport_set_size(std::get<0>(r_ui), std::get<3>(r_ui).x, std::get<3>(r_ui).y);
		Renderer::viewport_attach_to_screen(std::get<0>(r_ui), Rect2(0, 0, std::get<3>(r_ui).x, std::get<3>(r_ui).y),
			DisplayServerEnums::MAIN_WINDOW_ID);
		std::get<8>(r_ui) = true;
		return true;
	}
	return false;
}

RID ui_ctx_begin_draw(const UIContext& p_ui)
{
	if (!std::get<2>(p_ui).is_valid()) {
		return RID();
	}
	Renderer::canvas_item_clear(std::get<2>(p_ui));
	return std::get<2>(p_ui);
}

void ui_buttons_clear_rects(UIButtonGroup& r_group)
{
	for (uint32_t i = 0; i < r_group.size(); i++) {
		std::get<1>(r_group[i]) = Rect2();
	}
}

void ui_buttons_add(UIButtonGroup& r_group, const String& p_label, void (*p_on_click)(),
	bool (*p_is_enabled)(), bool p_primary, bool p_active_tab)
{
	r_group.push_back(
		UIButton(p_label, Rect2(), p_on_click, p_is_enabled, false, false, p_primary, p_active_tab));
}

bool ui_buttons_update_hover(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool changed = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		bool h = std::get<1>(r_group[i]).has_point(p_mouse);
		if (std::get<4>(r_group[i]) != h) {
			std::get<4>(r_group[i]) = h;
			changed = true;
		}
	}
	return changed;
}

bool ui_buttons_press(UIButtonGroup& r_group, Point2 p_mouse)
{
	bool any = false;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		std::get<4>(b) = std::get<1>(b).has_point(p_mouse);
		const bool enabled = (std::get<3>(b) == nullptr) || std::get<3>(b)();
		std::get<5>(b) = std::get<4>(b) && enabled;
		any |= std::get<5>(b);
	}
	return any;
}

void (*ui_buttons_release(UIButtonGroup& r_group, Point2 p_mouse))()
{
	void (*to_invoke)() = nullptr;
	for (uint32_t i = 0; i < r_group.size(); i++) {
		UIButton& b = r_group[i];
		const bool was_pressed = std::get<5>(b);
		std::get<5>(b) = false;
		std::get<4>(b) = std::get<1>(b).has_point(p_mouse);
		const bool enabled = (std::get<3>(b) == nullptr) || std::get<3>(b)();
		if (was_pressed && std::get<4>(b) && enabled && std::get<2>(b)) {
			to_invoke = std::get<2>(b);
		}
	}
	return to_invoke;
}

void ui_scroll_update_metrics(UIScrollView& r_scroll, float p_content_h, float p_view_h)
{
	std::get<2>(r_scroll) = MAX(0.0f, p_content_h - p_view_h);
	std::get<1>(r_scroll) = CLAMP(std::get<1>(r_scroll), 0.0f, std::get<2>(r_scroll));
}

bool ui_scroll_handle_wheel(UIScrollView& r_scroll, MouseButton p_btn, float p_step)
{
	if (p_btn == MouseButton::WHEEL_UP) {
		float next = MAX(0.0f, std::get<1>(r_scroll) - p_step);
		if (next != std::get<1>(r_scroll)) {
			std::get<1>(r_scroll) = next;
			return true;
		}
	}
	else if (p_btn == MouseButton::WHEEL_DOWN) {
		float next = MIN(std::get<2>(r_scroll), std::get<1>(r_scroll) + p_step);
		if (next != std::get<1>(r_scroll)) {
			std::get<1>(r_scroll) = next;
			return true;
		}
	}
	return false;
}

void ui_scroll_draw(const UIScrollView& p_scroll, RID p_ci, float p_track_x, float p_top_y,
	float p_view_h, float p_content_h, const Color& p_accent)
{
	if (std::get<2>(p_scroll) <= 0.0f || p_view_h <= 12.0f || p_content_h <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(
		p_ci, Rect2(p_track_x, p_top_y, 4.0f, p_view_h), Color(0.08f, 0.09f, 0.11f, 1.0f));
	float thumb_h = MAX(20.0f, p_view_h * (p_view_h / p_content_h));
	float thumb_y = p_top_y + (p_view_h - thumb_h) * (std::get<1>(p_scroll) / std::get<2>(p_scroll));
	Renderer::canvas_item_add_rect(p_ci, Rect2(p_track_x, thumb_y, 4.0f, thumb_h), p_accent);
}

void ui_split_compute_sidebar(UISplitLayout& r_layout, const Rect2& p_area,
	float p_min_width_for_sidebar, float p_max_sidebar_w, float p_sidebar_ratio, float p_gap)
{
	std::get<2>(r_layout) = p_area.size.x >= p_min_width_for_sidebar;
	const float gap = std::get<2>(r_layout) ? p_gap : 0.0f;
	const float side_w =
		std::get<2>(r_layout) ? MIN(p_max_sidebar_w, p_area.size.x * p_sidebar_ratio) : 0.0f;
	const float prim_w = MAX(0.0f, p_area.size.x - side_w - gap);

	std::get<0>(r_layout) = Rect2(p_area.position.x, p_area.position.y, prim_w, p_area.size.y);
	std::get<1>(r_layout) = std::get<2>(r_layout)
		? Rect2(p_area.position.x + prim_w + gap, p_area.position.y, side_w, p_area.size.y)
		: Rect2();
}

void ui_split_compute_workspace(UISplitLayout& r_layout, const Rect2& p_area, float p_gap)
{
	std::get<9>(r_layout) = p_area.size.y >= 240.0f;
	const float bot_gap = std::get<9>(r_layout) ? p_gap : 0.0f;
	const float bot_h = std::get<9>(r_layout) ? MIN(124.0f, p_area.size.y * 0.24f) : 0.0f;
	const float main_h = MAX(0.0f, p_area.size.y - bot_h - bot_gap);

	std::get<7>(r_layout) = p_area.size.x >= 620.0f;
	std::get<8>(r_layout) = p_area.size.x >= 820.0f;

	const float left_w = std::get<7>(r_layout) ? MIN(230.0f, p_area.size.x * 0.23f) : 0.0f;
	const float right_w = std::get<8>(r_layout) ? MIN(250.0f, p_area.size.x * 0.25f) : 0.0f;
	const float center_x = p_area.position.x + (std::get<7>(r_layout) ? left_w + p_gap : 0.0f);
	const float center_w = MAX(0.0f, p_area.size.x - (std::get<7>(r_layout) ? left_w + p_gap : 0.0f) -
										 (std::get<8>(r_layout) ? right_w + p_gap : 0.0f));

	std::get<3>(r_layout) = std::get<7>(r_layout) ? Rect2(p_area.position.x, p_area.position.y, left_w, main_h) : Rect2();
	std::get<4>(r_layout) = Rect2(center_x, p_area.position.y, center_w, main_h);
	std::get<5>(r_layout) = std::get<8>(r_layout) ? Rect2(center_x + center_w + p_gap, p_area.position.y, right_w, main_h)
							: Rect2();
	std::get<6>(r_layout) = std::get<9>(r_layout) ? Rect2(p_area.position.x, p_area.position.y + main_h + bot_gap,
									p_area.size.x, bot_h)
							  : Rect2();
}

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size)
{
	if (p_font.is_valid()) {
		float ascent = p_font->get_ascent(p_font_size);
		float descent = p_font->get_descent(p_font_size);
		if (ascent > 0.0f) {
			return Math::round(p_rect.position.y + (p_rect.size.y + ascent - descent) * 0.5f);
		}
	}
	return Math::round(p_rect.position.y + p_rect.size.y * 0.65f);
}

void draw_bordered_rect(
	RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border, float p_border_w)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_fill);
	const float bw = MIN(p_border_w, MIN(p_rect.size.x * 0.5f, p_rect.size.y * 0.5f));
	if (bw > 0.0f) {
		Renderer::canvas_item_add_rect(
			p_ci, Rect2(p_rect.position.x, p_rect.position.y, p_rect.size.x, bw), p_border);
		Renderer::canvas_item_add_rect(p_ci,
			Rect2(p_rect.position.x, p_rect.position.y + p_rect.size.y - bw, p_rect.size.x, bw),
			p_border);
		Renderer::canvas_item_add_rect(
			p_ci, Rect2(p_rect.position.x, p_rect.position.y, bw, p_rect.size.y), p_border);
		Renderer::canvas_item_add_rect(p_ci,
			Rect2(p_rect.position.x + p_rect.size.x - bw, p_rect.position.y, bw, p_rect.size.y),
			p_border);
	}
}

void draw_header_banner(
	RID p_ci, const Rect2& p_rect, const Color& p_bg, const Color& p_accent, float p_strip_w)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(p_rect.position.x, p_rect.position.y, MIN(p_strip_w, p_rect.size.x), p_rect.size.y),
		p_accent);
}

void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h,
	float p_right_reserve)
{
	if (p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f) {
		return;
	}
	Renderer::canvas_item_add_rect(p_ci, p_rect, p_dock_bg);
	Rect2 hdr(p_rect.position.x, p_rect.position.y, p_rect.size.x, MIN(p_hdr_h, p_rect.size.y));
	Renderer::canvas_item_add_rect(p_ci, hdr, p_hdr_bg);
	if (p_font.is_valid()) {
		float max_w = MAX(0.0f, p_rect.size.x - 10.0f - p_right_reserve);
		if (max_w > 8.0f) {
			p_font->draw_string(p_ci,
				Point2(p_rect.position.x + 10.0f, centered_baseline_y(p_font, hdr, 12)), p_title,
				HORIZONTAL_ALIGNMENT_LEFT, max_w, 12, p_title_col);
		}
	}
}

void draw_button(RID p_ci, const Ref<Font>& p_font, const UIButton& p_btn, int p_font_size)
{
	if (std::get<1>(p_btn).size.x <= 2.0f || std::get<1>(p_btn).size.y <= 2.0f) {
		return;
	}
	const bool enabled = (std::get<3>(p_btn) == nullptr) || std::get<3>(p_btn)();

	Color bg(0.19f, 0.23f, 0.29f, 1.0f);
	Color accent(0.0f, 0.75f, 0.95f, 1.0f);
	Color text_col(0.92f, 0.94f, 0.96f, 1.0f);

	if (!enabled) {
		bg = Color(0.13f, 0.15f, 0.18f, 1.0f);
		accent = Color(0.20f, 0.24f, 0.29f, 1.0f);
		text_col = Color(0.45f, 0.49f, 0.55f, 1.0f);
	}
	else if (std::get<6>(p_btn)) {
		if (std::get<5>(p_btn) && std::get<4>(p_btn)) {
			bg = Color(0.0f, 0.50f, 0.68f, 1.0f);
		}
		else if (std::get<4>(p_btn)) {
			bg = Color(0.06f, 0.68f, 0.88f, 1.0f);
		}
		else {
			bg = Color(0.02f, 0.58f, 0.78f, 1.0f);
		}
		accent = Color(0.45f, 0.92f, 1.0f, 1.0f);
		text_col = Color(0.98f, 0.99f, 1.0f, 1.0f);
	}
	else if (std::get<7>(p_btn)) {
		bg = std::get<4>(p_btn) ? Color(0.24f, 0.34f, 0.44f, 1.0f) : Color(0.20f, 0.30f, 0.40f, 1.0f);
		accent = Color(0.0f, 0.85f, 1.0f, 1.0f);
	}
	else {
		if (std::get<5>(p_btn) && std::get<4>(p_btn)) {
			bg = Color(0.15f, 0.20f, 0.27f, 1.0f);
		}
		else if (std::get<4>(p_btn)) {
			bg = Color(0.27f, 0.34f, 0.44f, 1.0f);
		}
	}

	const float strip_h = std::get<7>(p_btn) ? 3.0f : 2.0f;
	Renderer::canvas_item_add_rect(p_ci, std::get<1>(p_btn), bg);
	Renderer::canvas_item_add_rect(p_ci,
		Rect2(std::get<1>(p_btn).position.x, std::get<1>(p_btn).position.y + std::get<1>(p_btn).size.y - strip_h,
			std::get<1>(p_btn).size.x, strip_h),
		accent);

	if (p_font.is_valid() && std::get<1>(p_btn).size.x > 14.0f) {
		const float pad_x = 6.0f;
		const float avail_w = std::get<1>(p_btn).size.x - pad_x * 2.0f;
		const float base_y = centered_baseline_y(p_font, std::get<1>(p_btn), p_font_size);
		p_font->draw_string(p_ci, Point2(std::get<1>(p_btn).position.x + pad_x, base_y), std::get<0>(p_btn),
			HORIZONTAL_ALIGNMENT_CENTER, avail_w, p_font_size, text_col);
	}
}

bool clip_segment(const Rect2& p_bounds, Point2& r_a, Point2& r_b)
{
	const float xmin = p_bounds.position.x;
	const float ymin = p_bounds.position.y;
	const float xmax = p_bounds.position.x + p_bounds.size.x;
	const float ymax = p_bounds.position.y + p_bounds.size.y;

	auto outcode = [&](const Point2& p) -> int {
		int code = 0;
		if (p.x < xmin) {
			code |= 1;
		}
		else if (p.x > xmax) {
			code |= 2;
		}
		if (p.y < ymin) {
			code |= 4;
		}
		else if (p.y > ymax) {
			code |= 8;
		}
		return code;
	};

	int c0 = outcode(r_a);
	int c1 = outcode(r_b);
	for (int iter = 0; iter < 12; iter++) {
		if (!(c0 | c1)) {
			return true;
		}
		if (c0 & c1) {
			return false;
		}
		int cout = c0 ? c0 : c1;
		Point2 p;
		if (cout & 8) {
			p.x = r_a.x + (r_b.x - r_a.x) * (ymax - r_a.y) / (r_b.y - r_a.y);
			p.y = ymax;
		}
		else if (cout & 4) {
			p.x = r_a.x + (r_b.x - r_a.x) * (ymin - r_a.y) / (r_b.y - r_a.y);
			p.y = ymin;
		}
		else if (cout & 2) {
			p.y = r_a.y + (r_b.y - r_a.y) * (xmax - r_a.x) / (r_b.x - r_a.x);
			p.x = xmax;
		}
		else {
			p.y = r_a.y + (r_b.y - r_a.y) * (xmin - r_a.x) / (r_b.x - r_a.x);
			p.x = xmin;
		}
		if (cout == c0) {
			r_a = p;
			c0 = outcode(r_a);
		}
		else {
			r_b = p;
			c1 = outcode(r_b);
		}
	}
	return false;
}

void draw_clipped_line(
	RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col, float p_width)
{
	if (clip_segment(p_clip, p_a, p_b)) {
		Renderer::canvas_item_add_line(p_ci, p_a, p_b, p_col, p_width, true);
	}
}

bool read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	if (!r_out) {
		return false;
	}
	String proj_file = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}

String read_project_name(const String& p_dir)
{
	VoltaireProjectFile proj;
	if (read_voltaire_project(p_dir, &proj) && proj.config.project_name[0] != '\0') {
		return String::utf8(proj.config.project_name);
	}
	String fallback = p_dir.get_file();
	return fallback.is_empty() ? p_dir : fallback;
}
} // namespace UIDraw

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

static String _get_indent(const String& p_text)
{
	String indent;
	bool has_text = false;
	int line_start = 0;

	for (int i = 0; i < p_text.length(); i++) {
		const char32_t c = p_text[i];
		if (c == '\n') {
			line_start = i + 1;
		}
		else if (c > 32) {
			has_text = true;
			indent = p_text.substr(line_start, i - line_start);
			break; // Indentation of the first line that has text.
		}
	}
	if (!has_text) {
		return p_text;
	}
	return indent;
}

static String _translate_doc_string(const String& p_text)
{
	const String indent = _get_indent(p_text);
	const String message = p_text.dedent().strip_edges();
	const String translated =
		TranslationServer::get_doc_domain()->translate(message, String());
	// No need to restore stripped edges because they'll be stripped again later.
	return translated.indent(indent);
}

Error DocTools::load_classes(const String& p_dir)
{
	Error err;
	Ref<DirAccess> da = DirAccess::open(p_dir, &err);
	if (da.is_null()) {
		return err;
	}

	da->list_dir_begin();
	String path;
	path = da->get_next();
	while (!path.is_empty()) {
		if (!da->current_is_dir() && path.ends_with("xml")) {
			Ref<XMLParser> parser = memnew(XMLParser);
			Error err2 = parser->open(p_dir.path_join(path));
			if (err2) {
				return err2;
			}

			_load(parser);
		}
		path = da->get_next();
	}

	da->list_dir_end();

	return OK;
}

Error DocTools::erase_classes(const String& p_dir)
{
	Error err;
	Ref<DirAccess> da = DirAccess::open(p_dir, &err);
	if (da.is_null()) {
		return err;
	}

	List<String> to_erase;

	da->list_dir_begin();
	String path;
	path = da->get_next();
	while (!path.is_empty()) {
		if (!da->current_is_dir() && path.ends_with("xml")) {
			to_erase.push_back(path);
		}
		path = da->get_next();
	}
	da->list_dir_end();

	while (to_erase.size()) {
		da->remove(to_erase.front()->get());
		to_erase.pop_front();
	}

	return OK;
}

static void _write_string(Ref<FileAccess> f, int p_tablevel, const String& p_string)
{
	if (p_string.is_empty()) {
		return;
	}
	String tab = String("\t").repeat(p_tablevel);
	f->store_string(tab + p_string + "\n");
}

Error DocTools::load_compressed(
	const uint8_t* p_data, int64_t p_compressed_size, int64_t p_uncompressed_size)
{
	Vector<uint8_t> data;
	data.resize(p_uncompressed_size);
	const int64_t ret = Compression::decompress(
		data.ptrw(), p_uncompressed_size, p_data, p_compressed_size, Compression::MODE_DEFLATE);
	ERR_FAIL_COND_V_MSG(ret == -1, ERR_FILE_CORRUPT, "Compressed file is corrupt.");

	Ref<XMLParser> parser = memnew(XMLParser);
	Error err = parser->open_buffer(data);
	if (err) {
		return err;
	}

	_load(parser);

	return OK;
}

Error DocTools::load_xml(const uint8_t* p_data, int64_t p_size)
{
	Ref<XMLParser> parser = memnew(XMLParser);
	Error err = parser->_open_buffer(p_data, p_size);
	if (err) {
		return err;
	}

	_load(parser);

	return OK;
}

Error DocTools::_load(Ref<XMLParser> parser) { return OK; }

Error DocTools::save_classes(const String& p_default_path,
	const HashMap<String, String>& p_class_path, bool p_use_relative_schema)
{
	return OK;
}


#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

String ProjectManager::_get_default_projects_dir()
{
	String home = OS::get_environment("HOME");
	if (home.is_empty()) {
		home = OS::get_environment("USERPROFILE");
	}
	if (home.is_empty()) {
		home = OS::get_system_dir(OS::SYSTEM_DIR_DOCUMENTS);
	}
	if (!home.is_empty()) {
		return home.simplify_path();
	}
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	if (da.is_valid()) {
		return da->get_current_dir();
	}
	return ".";
}

void ProjectManager::_scan_dir_for_projects(
	const String& p_dir, int p_depth, int p_max_depth, LocalVector<String>& r_found)
{
	if (p_depth > p_max_depth) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}

	String cur_dir = da->get_current_dir();
	VoltaireProjectFile tmp;
	if (_read_voltaire_project(cur_dir, &tmp)) {
		r_found.push_back(cur_dir);
		return;
	}

	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != ".." && !item.begins_with(".")) {
			if (da->current_is_dir()) {
				_scan_dir_for_projects(cur_dir.path_join(item), p_depth + 1, p_max_depth, r_found);
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
}

bool ProjectManager::_has_valid_selected_project()
{
	if (!data || data->selected_project_idx < 0 ||
		data->selected_project_idx >= (int)data->projects.size()) {
		return false;
	}
	return !std::get<3>(data->projects[data->selected_project_idx]);
}

bool ProjectManager::_has_any_selected_project()
{
	return data && data->selected_project_idx >= 0 &&
		   data->selected_project_idx < (int)data->projects.size();
}

bool ProjectManager::_can_build_selected_project()
{
	return _host_supports_cpp_builds() && _has_valid_selected_project() && data->build_pid == 0;
}

void ProjectManager::load_projects()
{
	if (!data) {
		return;
	}
	data->projects.clear();

	String data_dir = EditorPaths::get_data_dir();
	if (data_dir.is_empty()) {
		data_dir = OS::get_data_path();
	}
	if (data_dir.is_empty()) {
		data_dir = _get_default_projects_dir().path_join(".local/share/voltaire");
	}
	data->config_path = data_dir.path_join("projects.cfg");

	if (FileAccess::exists(data->config_path)) {
		Ref<FileAccess> fa = FileAccess::open(data->config_path, FileAccess::READ);
		if (fa.is_valid()) {
			String current_section;
			bool current_fav = false;
			auto flush_section = [&]() {
				if (!current_section.is_empty()) {
					ProjectEntry entry;
					std::get<1>(entry) = current_section.simplify_path();
					std::get<2>(entry) = current_fav;
					VoltaireProjectFile proj_data;
					if (_read_voltaire_project(std::get<1>(entry), &proj_data)) {
						std::get<3>(entry) = false;
						std::get<0>(entry) = String::utf8(proj_data.config.project_name);
					}
					else {
						std::get<3>(entry) = true;
						std::get<0>(entry) = std::get<1>(entry).get_file();
					}
					data->projects.push_back(entry);
				}
			};

			while (!fa->eof_reached()) {
				String line = fa->get_line().strip_edges();
				if (line.is_empty() || line.begins_with(";") || line.begins_with("#")) {
					continue;
				}
				if (line.begins_with("[") && line.ends_with("]")) {
					flush_section();
					current_section = line.substr(1, line.length() - 2).strip_edges();
					current_fav = false;
				}
				else if (line.begins_with("favorite=")) {
					String val = line.substr(9).strip_edges().to_lower();
					current_fav = (val == "true" || val == "1");
				}
			}
			flush_section();
		}
	}

	rebuild_filtered_list();
	if (!data->filtered_indices.is_empty()) {
		data->selected_project_idx = data->filtered_indices[0];
		const ProjectEntry& sel0 = data->projects[data->selected_project_idx];
		if (!std::get<3>(sel0)) {
			_ensure_project_build_script(std::get<1>(sel0), std::get<0>(sel0));
		}
		data->status_text = vformat("Loaded %d project(s).", data->projects.size());
	}
	else {
		data->selected_project_idx = -1;
		data->status_text =
			"No projects registered yet. Click '+ New Project', 'Import', or 'Scan' to begin.";
	}
}

void ProjectManager::save_projects()
{
	if (!data || data->config_path.is_empty()) {
		return;
	}
	String base_dir = data->config_path.get_base_dir();
	if (!DirAccess::dir_exists_absolute(base_dir)) {
		DirAccess::make_dir_recursive_absolute(base_dir);
	}
	Ref<FileAccess> fa = FileAccess::open(data->config_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return;
	}
	for (uint32_t i = 0; i < data->projects.size(); i++) {
		const ProjectEntry& p = data->projects[i];
		fa->store_line("[" + std::get<1>(p) + "]");
		fa->store_line(String("favorite=") + (std::get<2>(p) ? "true" : "false"));
		fa->store_line("");
	}
}

void ProjectManager::rebuild_filtered_list()
{
	if (!data) {
		return;
	}
	data->filtered_indices.clear();
	String needle = std::get<1>(data->search_field).strip_edges().to_lower();

	// Pass 1: favorites first, Pass 2: non-favorites
	for (int pass = 0; pass < 2; pass++) {
		const bool want_fav = (pass == 0);
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			const ProjectEntry& p = data->projects[i];
			if (std::get<2>(p) != want_fav) {
				continue;
			}
			if (!needle.is_empty()) {
				if (!std::get<0>(p).to_lower().contains(needle) && !std::get<1>(p).to_lower().contains(needle)) {
					continue;
				}
			}
			data->filtered_indices.push_back((int)i);
		}
	}

	// Update Favorite button label dynamically based on current selection
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_toggle_favorite_selected) {
			if (_has_any_selected_project() &&
				std::get<2>(data->projects[data->selected_project_idx])) {
				std::get<0>(data->sidebar_buttons[i]) = "Unfavorite";
			}
			else {
				std::get<0>(data->sidebar_buttons[i]) = "Favorite";
			}
		}
	}
}

void ProjectManager::initialize(RID p_viewport_rid, Size2i p_size)
{
	if (data) {
		return;
	}
	data = memnew(Data);

	ui_ctx_initialize(data->ui, p_viewport_rid, p_size, Size2i(DEFAULT_WINDOW_WIDTH, DEFAULT_WINDOW_HEIGHT),
		&ProjectManager::handle_input_event);

	std::get<2>(data->search_field) = "Filter projects by name or path...";

	// Top toolbar buttons
	ui_buttons_add(data->buttons, "+ New Project", &ProjectManager::_new_project, nullptr, true);
	ui_buttons_add(data->buttons, "Import", &ProjectManager::_import_project);
	ui_buttons_add(data->buttons, "Scan", &ProjectManager::_scan_projects);
	ui_buttons_add(data->buttons, "Donate", &ProjectManager::_open_donate_page);

	// Right-hand project action sidebar buttons
	ui_buttons_add(data->sidebar_buttons, "Edit", &ProjectManager::_edit_selected_project,
		&ProjectManager::_has_valid_selected_project, true);
	ui_buttons_add(data->sidebar_buttons, "Run", &ProjectManager::_run_selected_project,
		&ProjectManager::_has_valid_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Build", &ProjectManager::_build_selected_project,
		&ProjectManager::_can_build_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Open Folder", &ProjectManager::_open_selected_folder,
		&ProjectManager::_has_valid_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Favorite", &ProjectManager::_toggle_favorite_selected,
		&ProjectManager::_has_any_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Remove", &ProjectManager::_remove_selected_project,
		&ProjectManager::_has_any_selected_project);
	ui_buttons_add(data->sidebar_buttons, "Quit", &ProjectManager::_quit_manager);

	load_projects();

	_initialized = true;
	std::get<8>(data->ui) = false;
	process_and_draw();
}

void ProjectManager::handle_input_event(const InputEvent& p_event)
{
	if (!data || p_event.is_null()) {
		return;
	}
	ui_ctx_forward_input(data->ui, p_event, &ProjectManager::handle_input_event);

	if (p_event.type == InputEventType::MOUSE_MOTION) {
		std::get<4>(data->ui) = p_event.mouse_motion.position;
		bool changed = false;

		if (data->modal_mode != MODAL_NONE) {
			changed |= ui_buttons_update_hover(data->modal_buttons, std::get<4>(data->ui));
			changed |= ui_tf_handle_mouse_motion(data->modal_primary_field, p_event, std::get<5>(data->ui), 14);
			changed |= ui_tf_handle_mouse_motion(data->modal_secondary_field, p_event, std::get<5>(data->ui), 14);
		}
		else {
			changed |= ui_tf_handle_mouse_motion(data->search_field, p_event, std::get<5>(data->ui), 14);
			changed |= ui_buttons_update_hover(data->buttons, std::get<4>(data->ui));
			changed |= ui_buttons_update_hover(data->sidebar_buttons, std::get<4>(data->ui));

			bool clear_h = !std::get<1>(data->search_field).is_empty() &&
						   data->clear_search_rect.has_point(std::get<4>(data->ui));
			if (data->clear_search_hovered != clear_h) {
				data->clear_search_hovered = clear_h;
				changed = true;
			}

			int new_hover_proj = -1;
			if (std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (std::get<4>(data->projects[pidx]).has_point(std::get<4>(data->ui))) {
						new_hover_proj = pidx;
						break;
					}
				}
			}
			if (data->hovered_project_idx != new_hover_proj) {
				if (data->hovered_project_idx >= 0 &&
					data->hovered_project_idx < (int)data->projects.size()) {
					std::get<5>(data->projects[data->hovered_project_idx]) = false;
				}
				data->hovered_project_idx = new_hover_proj;
				if (new_hover_proj >= 0) {
					std::get<5>(data->projects[new_hover_proj]) = true;
				}
				changed = true;
			}
		}

		if (changed) {
			std::get<8>(data->ui) = true;
		}
		return;
	}

	if (p_event.type == InputEventType::MOUSE_BUTTON) {
		const MouseButton btn = p_event.mouse_button.button_index;
		const bool is_pressed = p_event.is_pressed();
		std::get<4>(data->ui) = p_event.mouse_button.position;

		if (is_pressed && data->modal_mode == MODAL_NONE &&
			std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
			if (ui_scroll_handle_wheel(data->list_scroll, btn, 40.0f)) {
				std::get<8>(data->ui) = true;
				return;
			}
		}

		if (btn != MouseButton::LEFT) {
			return;
		}

		if (data->modal_mode != MODAL_NONE) {
			if (is_pressed) {
				bool hit_button = ui_buttons_press(data->modal_buttons, std::get<4>(data->ui));
				if (!hit_button) {
					if (ui_tf_handle_mouse_button(data->modal_primary_field, p_event, std::get<5>(data->ui), 14)) {
						data->active_field = FIELD_MODAL_PRIMARY;
					}
					else if (data->modal_mode == MODAL_NEW_PROJECT &&
							   ui_tf_handle_mouse_button(data->modal_secondary_field, 
								   p_event, std::get<5>(data->ui), 14)) {
						data->active_field = FIELD_MODAL_SECONDARY;
					}
					else if (!data->modal_panel_rect.has_point(std::get<4>(data->ui))) {
						_cancel_modal();
						return;
					}
				}
				std::get<8>(data->ui) = true;
			}
			else {
				ui_tf_handle_mouse_button(data->modal_primary_field, p_event, std::get<5>(data->ui), 14);
				ui_tf_handle_mouse_button(data->modal_secondary_field, p_event, std::get<5>(data->ui), 14);
				void (*to_invoke)() = ui_buttons_release(data->modal_buttons, std::get<4>(data->ui));
				std::get<8>(data->ui) = true;
				if (to_invoke) {
					to_invoke();
				}
			}
			return;
		}

		// Normal (non-modal) left click press / release
		if (is_pressed) {
			bool hit_ui = false;
			hit_ui |= ui_buttons_press(data->buttons, std::get<4>(data->ui));
			hit_ui |= ui_buttons_press(data->sidebar_buttons, std::get<4>(data->ui));

			if (!std::get<1>(data->search_field).is_empty() &&
				data->clear_search_rect.has_point(std::get<4>(data->ui))) {
				std::get<1>(data->search_field) = String();
				rebuild_filtered_list();
				data->active_field = FIELD_SEARCH;
				std::get<8>(data->ui) = true;
				return;
			}

			if (ui_tf_handle_mouse_button(data->search_field, p_event, std::get<5>(data->ui), 14)) {
				data->active_field = FIELD_SEARCH;
				std::get<8>(data->ui) = true;
				return;
			}

			if (!hit_ui) {
				data->active_field = FIELD_NONE;
			}

			if (std::get<0>(data->list_scroll).has_point(std::get<4>(data->ui))) {
				for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
					int pidx = data->filtered_indices[i];
					if (std::get<4>(data->projects[pidx]).has_point(std::get<4>(data->ui))) {
						data->selected_project_idx = pidx;
						rebuild_filtered_list();
						const ProjectEntry& sel = data->projects[pidx];
						bool gen_helper = false;
						if (!std::get<3>(sel)) {
							gen_helper = _ensure_project_build_script(std::get<1>(sel), std::get<0>(sel));
						}
						data->status_text = std::get<3>(sel)
												? vformat("Selected missing project: %s", std::get<1>(sel))
												: (gen_helper
													  ? vformat("Selected '%s' (%s) -- generated %s",
															std::get<0>(sel), std::get<1>(sel), _primary_build_script_name())
													  : vformat("Selected '%s' (%s)", std::get<0>(sel), std::get<1>(sel)));
						std::get<8>(data->ui) = true;
						if (p_event.mouse_button.double_click && !std::get<3>(sel)) {
							_edit_selected_project();
						}
						return;
					}
				}
			}

			std::get<8>(data->ui) = true;
		}
		else {
			ui_tf_handle_mouse_button(data->search_field, p_event, std::get<5>(data->ui), 14);
			void (*c0)() = ui_buttons_release(data->buttons, std::get<4>(data->ui));
			void (*c1)() = ui_buttons_release(data->sidebar_buttons, std::get<4>(data->ui));
			void (*to_invoke)() = c1 ? c1 : c0;
			std::get<8>(data->ui) = true;
			if (to_invoke) {
				to_invoke();
			}
		}
		return;
	}

	if (p_event.type == InputEventType::KEY && p_event.is_pressed()) {
		const Key code = p_event.key.keycode;

		if (code == Key::ESCAPE) {
			if (data->modal_mode != MODAL_NONE) {
				_cancel_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				if (!std::get<1>(data->search_field).is_empty()) {
					std::get<1>(data->search_field) = String();
					rebuild_filtered_list();
				}
				else {
					data->active_field = FIELD_NONE;
				}
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (code == Key::TAB && data->modal_mode == MODAL_NEW_PROJECT) {
			if (data->active_field == FIELD_MODAL_PRIMARY) {
				data->active_field = FIELD_MODAL_SECONDARY;
				ui_tf_select_all(data->modal_secondary_field);
			}
			else {
				data->active_field = FIELD_MODAL_PRIMARY;
				ui_tf_select_all(data->modal_primary_field);
			}
			std::get<8>(data->ui) = true;
			return;
		}

		if (code == Key::ENTER || code == Key::KP_ENTER) {
			if (data->modal_mode != MODAL_NONE) {
				_confirm_modal();
			}
			else if (data->active_field == FIELD_SEARCH) {
				data->active_field = FIELD_NONE;
				std::get<8>(data->ui) = true;
			}
			else if (_has_valid_selected_project()) {
				_edit_selected_project();
			}
			return;
		}

		UITextField* target_field = nullptr;
		if (data->active_field == FIELD_SEARCH) {
			target_field = &data->search_field;
		}
		else if (data->active_field == FIELD_MODAL_PRIMARY) {
			target_field = &data->modal_primary_field;
		}
		else if (data->active_field == FIELD_MODAL_SECONDARY) {
			target_field = &data->modal_secondary_field;
		}

		if (target_field) {
			if (ui_tf_handle_key(*target_field, p_event)) {
				if (data->active_field == FIELD_SEARCH) {
					std::get<1>(data->list_scroll) = 0.0f;
					rebuild_filtered_list();
				}
				data->modal_error_text = String();
				std::get<8>(data->ui) = true;
			}
			return;
		}

		if (data->modal_mode == MODAL_NONE && !data->filtered_indices.is_empty() &&
			(code == Key::UP || code == Key::DOWN)) {
			int cur_pos = -1;
			for (uint32_t i = 0; i < data->filtered_indices.size(); i++) {
				if (data->filtered_indices[i] == data->selected_project_idx) {
					cur_pos = (int)i;
					break;
				}
			}
			if (cur_pos < 0) {
				cur_pos = 0;
			}
			else if (code == Key::UP && cur_pos > 0) {
				cur_pos--;
			}
			else if (code == Key::DOWN && cur_pos + 1 < (int)data->filtered_indices.size()) {
				cur_pos++;
			}
			data->selected_project_idx = data->filtered_indices[cur_pos];
			rebuild_filtered_list();
			if (data->selected_project_idx >= 0 &&
				data->selected_project_idx < (int)data->projects.size()) {
				const ProjectEntry& sel = data->projects[data->selected_project_idx];
				if (!std::get<3>(sel)) {
					_ensure_project_build_script(std::get<1>(sel), std::get<0>(sel));
				}
			}
			std::get<8>(data->ui) = true;
		}
	}
}

void ProjectManager::poll()
{
	if (!data) {
		return;
	}

	if (Input::is_initialized()) {
		Input::flush_buffered_events();
	}

	if (!data->pending_open_path.is_empty()) {
		Size2i win_size = std::get<3>(data->ui);
		String open_path = data->pending_open_path;
		String open_name = data->pending_open_name;
		bool open_play = data->pending_open_play;
		finalize();
		EditorUI::initialize(RID(), win_size, open_path, open_name, open_play);
		return;
	}

	ui_ctx_sync_window_size(data->ui);

	if (data->build_pid != 0) {
		Vector<String> build_lines;
		bool still_running = OS::is_process_running(data->build_pid);
		_drain_build_log_lines(
			data->build_log_path, data->build_log_offset, !still_running, build_lines);
		if (!build_lines.is_empty()) {
			data->status_text = "[" + data->build_project_name + "] " + build_lines[build_lines.size() - 1];
			std::get<8>(data->ui) = true;
		}
		if (!still_running) {
			int exit_code = _read_build_exit_code(data->build_log_path);
			double secs = (double)(OS::get_ticks_msec() - data->build_start_msec) / 1000.0;
			data->build_pid = 0;
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_build_selected_project) {
					std::get<0>(data->sidebar_buttons[i]) = "Build";
					std::get<7>(data->sidebar_buttons[i]) = false;
				}
			}
			if (exit_code == 0) {
				data->status_text = vformat(
					"Built '%s' (%s) in %.1fs.", data->build_project_name, _primary_game_module_relpath(), secs);
			} else {
				String tail = build_lines.is_empty() ? String() : (" -- " + build_lines[build_lines.size() - 1]);
				data->status_text = vformat("Build failed for '%s' (exit code %d)%s",
					data->build_project_name, exit_code, tail);
			}
			std::get<8>(data->ui) = true;
		}
	}

	if (std::get<8>(data->ui)) {
		std::get<8>(data->ui) = false;
		process_and_draw();
	}
}

void ProjectManager::process_and_draw()
{
	if (!data) {
		return;
	}

	RID ci = ui_ctx_begin_draw(data->ui);
	if (!ci.is_valid()) {
		return;
	}

	const float W = (float)std::get<3>(data->ui).x;
	const float H = (float)std::get<3>(data->ui).y;
	const float pad = 24.0f;
	const Ref<Font>& font = std::get<5>(data->ui);

	// Palette
	const Color col_bg(0.09f, 0.10f, 0.12f, 1.0f);
	const Color col_header(0.13f, 0.15f, 0.18f, 1.0f);
	const Color col_accent(0.0f, 0.75f, 0.95f, 1.0f);
	const Color col_search_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_workspace(0.12f, 0.14f, 0.17f, 1.0f);
	const Color col_sidebar(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_card(0.16f, 0.19f, 0.24f, 1.0f);
	const Color col_card_hover(0.20f, 0.24f, 0.31f, 1.0f);
	const Color col_card_selected(0.18f, 0.27f, 0.36f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.96f, 1.0f);
	const Color col_subtext(0.58f, 0.64f, 0.72f, 1.0f);
	const Color col_warn(0.95f, 0.45f, 0.40f, 1.0f);
	const Color col_border(0.18f, 0.21f, 0.26f, 1.0f);

	// 1. Full-window background
	Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), col_bg);

	const float content_w = MAX(0.0f, W - pad * 2.0f);
	if (content_w <= 0.0f || H <= 0.0f) {
		return;
	}

	// 2. Top Header Bar
	float y = 20.0f;
	const float header_h = 48.0f;
	Rect2 header_rect(pad, y, content_w, header_h);
	UIDraw::draw_header_banner(ci, header_rect, col_header, col_accent, 4.0f);

	// 3. Toolbar Buttons aligned to the right of the header bar
	const uint32_t btn_count = data->buttons.size();
	float btn_w = 126.0f;
	const float btn_h = 34.0f;
	const float btn_gap = 10.0f;
	if (btn_count > 0) {
		const float avail_btn_w = MAX(0.0f, content_w - 20.0f);
		const float total_gaps = btn_gap * (btn_count - 1);
		if (avail_btn_w < btn_count * btn_w + total_gaps) {
			btn_w = MAX(0.0f, (avail_btn_w - total_gaps) / (float)btn_count);
		}
	}
	float btn_x = (W - pad - 10.0f) - (btn_count * (btn_w + btn_gap)) + btn_gap;
	const float btn_y = y + (header_h - btn_h) * 0.5f;

	if (font.is_valid()) {
		const float title_max_w = MAX(0.0f, btn_x - (pad + 28.0f));
		if (title_max_w > 12.0f) {
			const float title_base_y = UIDraw::centered_baseline_y(font, header_rect, 16);
			font->draw_string(ci, Point2(pad + 18.0f, title_base_y), "VOLTAIRE // PROJECT MANAGER",
				HORIZONTAL_ALIGNMENT_LEFT, title_max_w, 16, col_text);
		}
	}

	for (uint32_t i = 0; i < btn_count; i++) {
		UIButton& btn = data->buttons[i];
		std::get<1>(btn) = Rect2(btn_x, btn_y, btn_w, btn_h);
		UIDraw::draw_button(ci, font, btn, 14);
		btn_x += btn_w + btn_gap;
	}

	y += header_h + 12.0f;

	// 4. Horizontal Separator
	Renderer::canvas_item_add_rect(
		ci, Rect2(pad, y, content_w, 2.0f), Color(0.22f, 0.25f, 0.30f, 1.0f));
	y += 14.0f;

	// 5. Search Bar Box via composed UITextField
	const float search_h = 38.0f;
	std::get<0>(data->search_field) = Rect2(pad, y, content_w, search_h);
	const bool has_clear = !std::get<1>(data->search_field).is_empty() && content_w > 64.0f;
	const float clear_reserve = has_clear ? 36.0f : 0.0f;
	ui_tf_draw(data->search_field, ci, font, data->active_field == FIELD_SEARCH, 14, col_search_bg,
		col_accent, col_border, clear_reserve);

	data->clear_search_rect = Rect2();
	if (has_clear) {
		const float clr_sz = 24.0f;
		data->clear_search_rect =
			Rect2(pad + content_w - clr_sz - 8.0f, y + (search_h - clr_sz) * 0.5f, clr_sz, clr_sz);
		Renderer::canvas_item_add_rect(ci, data->clear_search_rect,
			data->clear_search_hovered ? Color(0.30f, 0.36f, 0.45f, 1.0f)
									   : Color(0.16f, 0.19f, 0.24f, 1.0f));
		if (font.is_valid()) {
			font->draw_string(ci,
				Point2(data->clear_search_rect.position.x,
					UIDraw::centered_baseline_y(font, data->clear_search_rect, 13)),
				"X", HORIZONTAL_ALIGNMENT_CENTER, clr_sz, 13, col_text);
		}
	}
	y += search_h + 14.0f;

	// 6. Bottom Status Bar reservation & Main Workspace Split via composed UISplitLayout
	const float status_h = 30.0f;
	const float workspace_h = MAX(0.0f, H - y - pad - status_h - 10.0f);

	for (uint32_t i = 0; i < data->projects.size(); i++) {
		std::get<4>(data->projects[i]) = Rect2();
	}

	if (workspace_h > 0.0f) {
		ui_split_compute_sidebar(data->layout, 
			Rect2(pad, y, content_w, workspace_h), 420.0f, 180.0f, 0.28f, 14.0f);
		const Rect2 list_rect = std::get<0>(data->layout);
		const Rect2 sidebar_rect = std::get<1>(data->layout);

		std::get<0>(data->list_scroll) = list_rect;
		Renderer::canvas_item_add_rect(ci, list_rect, col_workspace);

		// Project cards inside list_scroll.bounds
		const float list_pad = 12.0f;
		const float card_h = 66.0f;
		const float card_gap = 8.0f;
		const float inner_h = MAX(0.0f, workspace_h - list_pad * 2.0f);
		const float card_w = MAX(0.0f, list_rect.size.x - list_pad * 2.0f - 8.0f);
		const uint32_t vis_count = data->filtered_indices.size();
		const float total_list_h =
			vis_count > 0 ? vis_count * card_h + (vis_count - 1) * card_gap : 0.0f;

		ui_scroll_update_metrics(data->list_scroll, total_list_h, inner_h);

		if (vis_count == 0) {
			if (font.is_valid() && card_w > 24.0f && inner_h > 30.0f) {
				String empty_msg =
					data->projects.is_empty()
						? "No projects yet. Use '+ New Project', 'Import', or 'Scan'."
						: "No projects match the current filter.";
				font->draw_string(ci, Point2(pad + list_pad, y + workspace_h * 0.5f), empty_msg,
					HORIZONTAL_ALIGNMENT_CENTER, card_w, 15, col_subtext);
			}
		}
		else if (card_w > 16.0f && inner_h > 16.0f) {
			const float top_clip = y + list_pad;
			const float bot_clip = y + workspace_h - list_pad;

			for (uint32_t i = 0; i < vis_count; i++) {
				int pidx = data->filtered_indices[i];
				ProjectEntry& proj = data->projects[pidx];
				float cy = top_clip + i * (card_h + card_gap) - std::get<1>(data->list_scroll);
				if (cy + card_h <= top_clip || cy >= bot_clip) {
					continue;
				}
				float draw_y = MAX(cy, top_clip);
				float draw_end = MIN(cy + card_h, bot_clip);
				float draw_h = draw_end - draw_y;
				if (draw_h <= 4.0f) {
					continue;
				}

				Rect2 crect(pad + list_pad, draw_y, card_w, draw_h);
				std::get<4>(proj) = crect;

				const bool is_sel = (pidx == data->selected_project_idx);
				Color cbg = is_sel ? col_card_selected : (std::get<5>(proj) ? col_card_hover : col_card);
				Color strip_col =
					std::get<3>(proj) ? col_warn
								 : (is_sel ? col_accent
										   : (std::get<2>(proj) ? Color(0.95f, 0.78f, 0.20f, 1.0f)
															: Color(0.26f, 0.31f, 0.38f, 1.0f)));
				UIDraw::draw_header_banner(ci, crect, cbg, strip_col, 4.0f);

				if (font.is_valid() && draw_h >= 48.0f && card_w > 32.0f) {
					String title = std::get<2>(proj) ? (String::utf8("[★] ") + std::get<0>(proj)) : std::get<0>(proj);
					if (std::get<3>(proj)) {
						title += "  [Missing]";
					}
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + 27.0f), title,
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, 15,
						std::get<3>(proj) ? col_warn : col_text);
					font->draw_string(ci, Point2(crect.position.x + 16.0f, cy + 50.0f), std::get<1>(proj),
						HORIZONTAL_ALIGNMENT_LEFT, card_w - 28.0f, 12, col_subtext);
				}
			}

			ui_scroll_draw(data->list_scroll, 
				ci, pad + list_rect.size.x - 8.0f, top_clip, inner_h, total_list_h, col_accent);
		}

		// Right Action Sidebar
		if (std::get<2>(data->layout)) {
			const float sx = sidebar_rect.position.x;
			const float sidebar_w = sidebar_rect.size.x;
			Renderer::canvas_item_add_rect(ci, sidebar_rect, col_sidebar);

			float sy = y + 12.0f;
			if (font.is_valid() && sidebar_w > 24.0f) {
				font->draw_string(ci, Point2(sx + 12.0f, sy + 14.0f), "ACTIONS",
					HORIZONTAL_ALIGNMENT_LEFT, sidebar_w - 24.0f, 12, col_subtext);
				sy += 24.0f;
			}

			const float sbtn_h = 34.0f;
			const float sbtn_gap = 8.0f;
			const float sbtn_w = MAX(0.0f, sidebar_w - 24.0f);
			for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
				UIButton& sbtn = data->sidebar_buttons[i];
				if (i + 1 == data->sidebar_buttons.size()) {
					float bottom_y = y + workspace_h - 12.0f - sbtn_h;
					if (bottom_y > sy + 8.0f) {
						sy = bottom_y;
					}
				}
				if (sy + sbtn_h <= y + workspace_h - 6.0f) {
					std::get<1>(sbtn) = Rect2(sx + 12.0f, sy, sbtn_w, sbtn_h);
					UIDraw::draw_button(ci, font, sbtn, 14);
				}
				else {
					std::get<1>(sbtn) = Rect2();
				}
				sy += sbtn_h + sbtn_gap;
			}
		}
		else {
			ui_buttons_clear_rects(data->sidebar_buttons);
		}
	}

	// 8. Bottom Status Bar
	const float status_y = H - pad - status_h;
	if (status_y > y) {
		Rect2 status_rect(pad, status_y, content_w, status_h);
		UIDraw::draw_header_banner(ci, status_rect, col_header, col_accent, 3.0f);
		if (font.is_valid() && content_w > 24.0f) {
			String count_badge =
				vformat("%d / %d projects", data->filtered_indices.size(), data->projects.size());
			float badge_w = MIN(160.0f, content_w * 0.3f);
			float msg_w = MAX(0.0f, content_w - badge_w - 32.0f);
			float sbase_y = UIDraw::centered_baseline_y(font, status_rect, 13);
			if (msg_w > 16.0f) {
				font->draw_string(ci, Point2(pad + 14.0f, sbase_y), data->status_text,
					HORIZONTAL_ALIGNMENT_LEFT, msg_w, 13, col_text);
			}
			font->draw_string(ci, Point2(pad + content_w - badge_w - 12.0f, sbase_y), count_badge,
				HORIZONTAL_ALIGNMENT_RIGHT, badge_w, 13, col_subtext);
		}
	}

	// 9. Inline Modal Dialog Overlay (New Project / Import / Scan)
	if (data->modal_mode != MODAL_NONE) {
		Renderer::canvas_item_add_rect(ci, Rect2(0, 0, W, H), Color(0.03f, 0.04f, 0.06f, 0.72f));

		const float mw = MIN(540.0f, MAX(240.0f, content_w - 24.0f));
		const float mh = (data->modal_mode == MODAL_NEW_PROJECT) ? 268.0f : 204.0f;
		const float mx = (W - mw) * 0.5f;
		const float my = MAX(20.0f, (H - mh) * 0.5f);
		data->modal_panel_rect = Rect2(mx, my, mw, mh);

		UIDraw::draw_bordered_rect(
			ci, data->modal_panel_rect, Color(0.13f, 0.15f, 0.19f, 1.0f), col_accent, 2.0f);

		String modal_title;
		String label_1;
		String label_2;
		if (data->modal_mode == MODAL_NEW_PROJECT) {
			modal_title = "CREATE NEW VOLTAIRE PROJECT";
			label_1 = "Project Name:";
			label_2 = "Parent Directory:";
		}
		else if (data->modal_mode == MODAL_IMPORT_PROJECT) {
			modal_title = "IMPORT EXISTING PROJECT";
			label_1 = "Project Folder or project.vltr Path:";
		}
		else {
			modal_title = "SCAN DIRECTORY FOR PROJECTS";
			label_1 = "Directory to Scan Recursively:";
		}

		float cy = my + 16.0f;
		const float inner_w = MAX(0.0f, mw - 36.0f);
		if (font.is_valid() && inner_w > 20.0f) {
			font->draw_string(ci, Point2(mx + 18.0f, cy + 16.0f), modal_title,
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 15, col_text);
		}
		cy += 28.0f;
		const Color modal_field_border(0.24f, 0.28f, 0.34f, 1.0f);
		Renderer::canvas_item_add_rect(
			ci, Rect2(mx + 18.0f, cy, inner_w, 1.0f), modal_field_border);
		cy += 14.0f;

		// Primary Field
		if (font.is_valid() && inner_w > 20.0f) {
			font->draw_string(ci, Point2(mx + 18.0f, cy + 12.0f), label_1,
				HORIZONTAL_ALIGNMENT_LEFT, inner_w, 13, col_subtext);
		}
		cy += 18.0f;
		std::get<0>(data->modal_primary_field) = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
		ui_tf_draw(data->modal_primary_field, ci, font, data->active_field == FIELD_MODAL_PRIMARY, 14,
			col_search_bg, col_accent, modal_field_border);
		cy += 44.0f;

		// Secondary Field (New Project parent directory)
		if (data->modal_mode == MODAL_NEW_PROJECT) {
			if (font.is_valid() && inner_w > 20.0f) {
				font->draw_string(ci, Point2(mx + 18.0f, cy + 12.0f), label_2,
					HORIZONTAL_ALIGNMENT_LEFT, inner_w, 13, col_subtext);
			}
			cy += 18.0f;
			std::get<0>(data->modal_secondary_field) = Rect2(mx + 18.0f, cy, inner_w, 34.0f);
			ui_tf_draw(data->modal_secondary_field, ci, font, data->active_field == FIELD_MODAL_SECONDARY,
				14, col_search_bg, col_accent, modal_field_border);
			cy += 42.0f;
		}
		else {
			std::get<0>(data->modal_secondary_field) = Rect2();
		}

		// Modal error or target preview hint
		const float mbtn_w = 108.0f;
		const float mbtn_h = 34.0f;
		const float mbtn_gap = 8.0f;
		const float total_mbtns_w = data->modal_buttons.size() * (mbtn_w + mbtn_gap) - mbtn_gap;

		if (font.is_valid() && inner_w > 20.0f) {
			float hint_max_w = MAX(20.0f, inner_w - total_mbtns_w - 14.0f);
			if (!data->modal_error_text.is_empty()) {
				font->draw_string(ci, Point2(mx + 18.0f, my + mh - 24.0f), data->modal_error_text,
					HORIZONTAL_ALIGNMENT_LEFT, hint_max_w, 12, col_warn);
			}
			else if (data->modal_mode == MODAL_NEW_PROJECT) {
				String folder_slug = std::get<1>(data->modal_primary_field).strip_edges();
				String preview =
					std::get<1>(data->modal_secondary_field).strip_edges().path_join(folder_slug);
				font->draw_string(ci, Point2(mx + 18.0f, my + mh - 24.0f), preview,
					HORIZONTAL_ALIGNMENT_LEFT, hint_max_w, 12, col_subtext);
			}
		}

		// Modal Action Buttons (bottom-right)
		float mbtn_x = mx + mw - 18.0f - total_mbtns_w;
		float mbtn_y = my + mh - 16.0f - mbtn_h;
		for (uint32_t i = 0; i < data->modal_buttons.size(); i++) {
			std::get<1>(data->modal_buttons[i]) = Rect2(mbtn_x, mbtn_y, mbtn_w, mbtn_h);
			UIDraw::draw_button(ci, font, data->modal_buttons[i], 13);
			mbtn_x += mbtn_w + mbtn_gap;
		}
	}
}

void ProjectManager::finalize()
{
	if (!data) {
		return;
	}
	ui_ctx_teardown(data->ui, &ProjectManager::handle_input_event);
	memdelete(data);
	data = nullptr;
	_initialized = false;
}

void ProjectManager::_new_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NEW_PROJECT;
	std::get<1>(data->modal_primary_field) = "New Voltaire Project";
	std::get<1>(data->modal_secondary_field) = _get_default_projects_dir();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Create", &ProjectManager::_confirm_modal);
	ui_buttons_add(data->modal_buttons, 
		"Create & Edit", &ProjectManager::_confirm_modal_and_edit, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_import_project()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_IMPORT_PROJECT;
	std::get<1>(data->modal_primary_field) = _get_default_projects_dir();
	std::get<1>(data->modal_secondary_field) = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Import", &ProjectManager::_confirm_modal, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_scan_projects()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_SCAN_PROJECTS;
	std::get<1>(data->modal_primary_field) = _get_default_projects_dir();
	std::get<1>(data->modal_secondary_field) = String();
	data->modal_error_text = String();
	data->active_field = FIELD_MODAL_PRIMARY;
	data->modal_buttons.clear();
	ui_buttons_add(data->modal_buttons, "Cancel", &ProjectManager::_cancel_modal);
	ui_buttons_add(data->modal_buttons, "Scan Folder", &ProjectManager::_confirm_modal, nullptr, true);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_open_donate_page()
{
	Error err = OS::shell_open("https://ko-fi.com/bendyland");
	if (data) {
		data->status_text = (err == OK) ? "Opened support page in browser."
										: "Support URL: https://ko-fi.com/bendyland";
		std::get<8>(data->ui) = true;
	}
}

void ProjectManager::_edit_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	data->pending_open_path = std::get<1>(proj);
	data->pending_open_name = std::get<0>(proj);
	data->pending_open_play = false;
}

void ProjectManager::_run_selected_project()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	if (data->build_pid != 0) {
		data->status_text = vformat("Build in progress -- wait for %s to finish before running.", _primary_build_script_name());
		std::get<8>(data->ui) = true;
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	data->pending_open_path = std::get<1>(proj);
	data->pending_open_name = std::get<0>(proj);
	data->pending_open_play = true;
}

void ProjectManager::_build_selected_project()
{
	if (!_can_build_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	String err_msg;
	ProcessID pid = 0;
	String log_path;
	if (!_start_project_build_process(
			std::get<1>(proj), std::get<0>(proj), &pid, &log_path, &err_msg)) {
		data->status_text = "Build error: " + err_msg;
		std::get<8>(data->ui) = true;
		return;
	}
	data->build_pid = pid;
	data->build_project_name = std::get<0>(proj);
	data->build_log_path = log_path;
	data->build_log_offset = 0;
	data->build_start_msec = OS::get_ticks_msec();
	data->status_text = vformat("Building '%s' via %s ...", data->build_project_name, _primary_build_script_name());
	for (uint32_t i = 0; i < data->sidebar_buttons.size(); i++) {
		if (std::get<2>(data->sidebar_buttons[i]) == &ProjectManager::_build_selected_project) {
			std::get<0>(data->sidebar_buttons[i]) = "Building...";
			std::get<7>(data->sidebar_buttons[i]) = true;
		}
	}
	std::get<8>(data->ui) = true;
}

void ProjectManager::_open_selected_folder()
{
	if (!_has_valid_selected_project()) {
		return;
	}
	const ProjectEntry& proj = data->projects[data->selected_project_idx];
	_ensure_project_build_script(std::get<1>(proj), std::get<0>(proj));
	Error err = OS::shell_show_in_file_manager(std::get<1>(proj), true);
	data->status_text = (err == OK) ? vformat("Opened folder: %s", std::get<1>(proj))
									: vformat("Could not open folder: %s", std::get<1>(proj));
	std::get<8>(data->ui) = true;
}

void ProjectManager::_toggle_favorite_selected()
{
	if (!_has_any_selected_project()) {
		return;
	}
	ProjectEntry& proj = data->projects[data->selected_project_idx];
	std::get<2>(proj) = !std::get<2>(proj);
	String target_path = std::get<1>(proj);
	save_projects();
	rebuild_filtered_list();
	for (uint32_t i = 0; i < data->projects.size(); i++) {
		if (std::get<1>(data->projects[i]) == target_path) {
			data->selected_project_idx = (int)i;
			break;
		}
	}
	data->status_text = std::get<2>(proj) ? vformat("Pinned '%s' to favorites.", std::get<0>(proj))
									  : vformat("Unpinned '%s' from favorites.", std::get<0>(proj));
	std::get<8>(data->ui) = true;
}

void ProjectManager::_remove_selected_project()
{
	if (!_has_any_selected_project()) {
		return;
	}
	String removed_name = std::get<0>(data->projects[data->selected_project_idx]);
	data->projects.remove_at(data->selected_project_idx);
	save_projects();
	rebuild_filtered_list();
	if (!data->filtered_indices.is_empty()) {
		data->selected_project_idx = data->filtered_indices[0];
	}
	else {
		data->selected_project_idx = -1;
	}
	data->status_text = vformat("Removed '%s' from project list.", removed_name);
	std::get<8>(data->ui) = true;
}

void ProjectManager::_quit_manager()
{
	::s_quit_requested = true;
}

void ProjectManager::_cancel_modal()
{
	if (!data) {
		return;
	}
	data->modal_mode = MODAL_NONE;
	data->active_field = FIELD_NONE;
	data->modal_error_text = String();
	data->modal_buttons.clear();
	std::get<8>(data->ui) = true;
}

void ProjectManager::_confirm_modal_and_edit()
{
	if (!data) {
		return;
	}
	_confirm_modal();
	if (data && data->modal_mode == MODAL_NONE && _has_valid_selected_project()) {
		_edit_selected_project();
	}
}

void ProjectManager::_confirm_modal()
{
	if (!data) {
		return;
	}

	auto register_project_dir = [&](const String& p_dir) -> int {
		String clean = p_dir.simplify_path();
		for (uint32_t i = 0; i < data->projects.size(); i++) {
			if (std::get<1>(data->projects[i]) == clean) {
				VoltaireProjectFile proj_data;
				if (_read_voltaire_project(clean, &proj_data)) {
					std::get<3>(data->projects[i]) = false;
					std::get<0>(data->projects[i]) = String::utf8(proj_data.config.project_name);
				}
				else {
					std::get<3>(data->projects[i]) = true;
					std::get<0>(data->projects[i]) = clean.get_file();
				}
				return (int)i;
			}
		}
		ProjectEntry entry;
		std::get<1>(entry) = clean;
		VoltaireProjectFile proj_data;
		if (_read_voltaire_project(std::get<1>(entry), &proj_data)) {
			std::get<3>(entry) = false;
			std::get<0>(entry) = String::utf8(proj_data.config.project_name);
		}
		else {
			std::get<3>(entry) = true;
			std::get<0>(entry) = std::get<1>(entry).get_file();
		}
		data->projects.push_back(entry);
		return (int)data->projects.size() - 1;
	};

	if (data->modal_mode == MODAL_NEW_PROJECT) {
		String proj_name = std::get<1>(data->modal_primary_field).strip_edges();
		String parent_dir = std::get<1>(data->modal_secondary_field).strip_edges().simplify_path();
		if (proj_name.is_empty()) {
			data->modal_error_text = "Project name cannot be empty.";
			std::get<8>(data->ui) = true;
			return;
		}
		if (parent_dir.is_empty()) {
			data->modal_error_text = "Parent directory cannot be empty.";
			std::get<8>(data->ui) = true;
			return;
		}
		String target_dir = parent_dir.path_join(proj_name);
		String proj_file = target_dir.path_join("project.vltr");
		if (FileAccess::exists(proj_file)) {
			data->modal_error_text = "A project already exists at that path.";
			std::get<8>(data->ui) = true;
			return;
		}
		Error dir_err = DirAccess::make_dir_recursive_absolute(target_dir);
		if (dir_err != OK && !DirAccess::dir_exists_absolute(target_dir)) {
			data->modal_error_text = "Failed to create project directory.";
			std::get<8>(data->ui) = true;
			return;
		}
		Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::WRITE);
		if (fa.is_null()) {
			data->modal_error_text = "Failed to write project.vltr.";
			std::get<8>(data->ui) = true;
			return;
		}

		VoltaireProjectFile new_proj;
		vltr_project_init(&new_proj, proj_name.utf8().get_data(), "res://main.vscn");
		new_proj.header.flags |= PROJECT_FLAG_USE_3D;
		fa->store_buffer((const uint8_t*)&new_proj, sizeof(new_proj));
		fa->close();
		_ensure_project_build_script(target_dir, proj_name);
		_ensure_project_starter_game_source(target_dir, proj_name);

		int idx = register_project_dir(target_dir);
		save_projects();
		rebuild_filtered_list();
		data->selected_project_idx = idx;
		rebuild_filtered_list();

		data->status_text = vformat("Created project '%s' at %s", proj_name, target_dir);
		_cancel_modal();
		return;
	}

	if (data->modal_mode == MODAL_IMPORT_PROJECT) {
		VoltaireProjectFile tmp;
		String raw_path = std::get<1>(data->modal_primary_field).strip_edges().simplify_path();
		if (raw_path.is_empty() || !_read_voltaire_project(raw_path, &tmp)) {
			data->modal_error_text = "Invalid or missing project.vltr in directory.";
			std::get<8>(data->ui) = true;
			return;
		}
		int idx = register_project_dir(raw_path);
		_ensure_project_build_script(raw_path, std::get<0>(data->projects[idx]));
		save_projects();
		rebuild_filtered_list();
		data->selected_project_idx = idx;
		rebuild_filtered_list();
		data->status_text = vformat("Imported project '%s'.", std::get<0>(data->projects[idx]));
		_cancel_modal();
		return;
	}

	if (data->modal_mode == MODAL_SCAN_PROJECTS) {
		String scan_dir = std::get<1>(data->modal_primary_field).strip_edges().simplify_path();
		if (scan_dir.is_empty() || !DirAccess::dir_exists_absolute(scan_dir)) {
			data->modal_error_text = "Directory does not exist.";
			std::get<8>(data->ui) = true;
			return;
		}
		LocalVector<String> found;
		_scan_dir_for_projects(scan_dir, 0, 3, found);
		int added = 0;
		int last_idx = data->selected_project_idx;
		for (uint32_t i = 0; i < found.size(); i++) {
			uint32_t before = data->projects.size();
			last_idx = register_project_dir(found[i]);
			if (data->projects.size() > before) {
				added++;
			}
		}
		save_projects();
		rebuild_filtered_list();
		if (last_idx >= 0) {
			data->selected_project_idx = last_idx;
			rebuild_filtered_list();
		}
		data->status_text =
			vformat("Scanned %s: %d project(s) found (%d new).", scan_dir, found.size(), added);
		_cancel_modal();
		return;
	}
}

bool ProjectManager::_read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	String file_path = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(file_path, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}

#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// PRIVATE METHODS

// Properties


// Default configs

void EditorSettings::_set_initialized()
{
	if (_data_initialized) {
		initialized = true;
	}
}

static LocalVector<String> _get_skipped_locales()
{
	// Skip locales if Text server lack required features.
	LocalVector<String> locales_to_skip;
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT) ||
		!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("ar"); // Arabic.
		locales_to_skip.push_back("fa"); // Persian.
		locales_to_skip.push_back("ur"); // Urdu.
	}
	if (!TS->has_feature(TextServer::FEATURE_BIDI_LAYOUT)) {
		locales_to_skip.push_back("he"); // Hebrew.
	}
	if (!TS->has_feature(TextServer::FEATURE_SHAPING)) {
		locales_to_skip.push_back("bn"); // Bengali.
		locales_to_skip.push_back("hi"); // Hindi.
		locales_to_skip.push_back("ml"); // Malayalam.
		locales_to_skip.push_back("si"); // Sinhala.
		locales_to_skip.push_back("ta"); // Tamil.
		locales_to_skip.push_back("te"); // Telugu.
	}
	return locales_to_skip;
}

String EditorSettings::_get_project_metadata_path()
{
	return EditorPaths::get_project_settings_dir().path_join(
		"project_metadata.cfg");
}

#ifndef DISABLE_DEPRECATED
void EditorSettings::_handle_setting_compatibility()
{
	// Remove deprecated settings.
	erase("interface/theme/preset");
	erase("network/connection/engine_version_update_mode");
	erase("run/output/always_open_output_on_play");
	erase("run/output/always_close_output_on_stop");
	erase("text_editor/theme/line_spacing"); // See GH-106137.
	erase("interface/editors/show_scene_tree_root_selection");
	erase("asset_library/available_urls"); // Workaround bugged settings treating the previous
										   // default as a modified value (see GH-118755).

	// Handle renamed settings.
	_rename_setting(
		"interface/editor/editor_language", "interface/editor/localization/editor_language");
	_rename_setting(
		"interface/editor/localize_settings", "interface/editor/localization/localize_settings");
	_rename_setting("interface/editor/dock_tab_style", "interface/editor/docks/dock_tab_style");
	_rename_setting(
		"interface/editor/bottom_dock_tab_style", "interface/editor/docks/bottom_dock_tab_style");
	_rename_setting("interface/editor/ui_layout_direction",
		"interface/editor/localization/ui_layout_direction");
	_rename_setting("interface/editor/display_scale", "interface/editor/appearance/display_scale");
	_rename_setting("interface/editor/custom_display_scale",
		"interface/editor/appearance/custom_display_scale");
	_rename_setting("interface/editor/editor_screen", "interface/editor/appearance/editor_screen");
	_rename_setting("interface/editor/tablet_driver", "interface/editor/input/tablet_driver");
	_rename_setting("interface/editor/project_manager_screen",
		"interface/editor/appearance/project_manager_screen");
	_rename_setting(
		"interface/editor/use_embedded_menu", "interface/editor/appearance/use_embedded_menu");
	_rename_setting("interface/editor/use_native_file_dialogs",
		"interface/editor/appearance/use_native_file_dialogs");
	_rename_setting(
		"interface/editor/expand_to_title", "interface/editor/appearance/expand_to_title");
	_rename_setting("interface/editor/main_font_size", "interface/editor/fonts/main_font_size");
	_rename_setting("interface/editor/code_font_size", "interface/editor/fonts/code_font_size");
	_rename_setting("interface/editor/main_font_custom_opentype_features",
		"interface/editor/fonts/main_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_contextual_ligatures",
		"interface/editor/fonts/code_font_contextual_ligatures");
	_rename_setting("interface/editor/code_font_custom_opentype_features",
		"interface/editor/fonts/code_font_custom_opentype_features");
	_rename_setting("interface/editor/code_font_custom_variations",
		"interface/editor/fonts/code_font_custom_variations");
	_rename_setting(
		"interface/editor/font_antialiasing", "interface/editor/fonts/font_antialiasing");
	_rename_setting("interface/editor/font_hinting", "interface/editor/fonts/font_hinting");
	_rename_setting("interface/editor/font_subpixel_positioning",
		"interface/editor/fonts/font_subpixel_positioning");
	_rename_setting("interface/editor/font_disable_embedded_bitmaps",
		"interface/editor/fonts/font_disable_embedded_bitmaps");
	_rename_setting("interface/editor/font_allow_msdf", "interface/editor/fonts/font_allow_msdf");
	_rename_setting("interface/editor/main_font", "interface/editor/fonts/main_font");
	_rename_setting("interface/editor/main_font_bold", "interface/editor/fonts/main_font_bold");
	_rename_setting("interface/editor/code_font", "interface/editor/fonts/code_font");
	_rename_setting("interface/editor/dragging_hover_wait_seconds",
		"interface/editor/timers/dragging_hover_wait_seconds");
	_rename_setting("interface/editor/separate_distraction_mode",
		"interface/editor/behavior/separate_distraction_mode");
	_rename_setting("interface/editor/automatically_open_screenshots",
		"interface/editor/behavior/automatically_open_screenshots");
	_rename_setting(
		"interface/editor/single_window_mode", "interface/editor/display/single_window_mode");
	_rename_setting("interface/editor/mouse_extra_buttons_navigate_history",
		"interface/editor/input/mouse_extra_buttons_navigate_history");
	_rename_setting("interface/editor/save_each_scene_on_quit",
		"interface/editor/behavior/save_each_scene_on_quit");
	_rename_setting(
		"interface/editor/save_on_focus_loss", "interface/editor/behavior/save_on_focus_loss");
	_rename_setting("interface/editor/accept_dialog_cancel_ok_buttons",
		"interface/editor/appearance/accept_dialog_cancel_ok_buttons");
	_rename_setting("interface/editor/show_internal_errors_in_toast_notifications",
		"interface/editor/behavior/show_internal_errors_in_toast_notifications");
	_rename_setting(
		"interface/editor/show_update_spinner", "interface/editor/appearance/show_update_spinner");
	_rename_setting("interface/editor/keep_screen_on", "interface/editor/display/keep_screen_on");
	_rename_setting("interface/editor/low_processor_mode_sleep_usec",
		"interface/editor/timers/low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/unfocused_low_processor_mode_sleep_usec",
		"interface/editor/timers/unfocused_low_processor_mode_sleep_usec");
	_rename_setting("interface/editor/import_resources_when_unfocused",
		"interface/editor/behavior/import_resources_when_unfocused");
	_rename_setting("interface/editor/vsync_mode", "interface/editor/display/vsync_mode");
	_rename_setting(
		"interface/editor/update_continuously", "interface/editor/display/update_continuously");
	_rename_setting(
		"interface/editor/collapse_main_menu", "interface/editor/appearance/collapse_main_menu");
	_rename_setting("asset_library/use_threads", "asset_store/use_threads");
	_rename_setting("interface/editors/derive_script_globals_by_name",
		"docks/scene_tree/derive_script_globals_by_name");

	// Handle renamed shortcuts.
	_rename_shortcut("editor/editor_assetlib", "editor/editor_asset_store");
}

void EditorSettings::_rename_shortcut(const String& p_old_path, const String& p_new_path)
{
	if (!_data_initialized || !shortcuts.has(p_old_path)) {
		return;
	}
	if (!shortcuts.has(p_new_path)) {
		shortcuts[p_new_path] = shortcuts[p_old_path];
	}
	shortcuts.erase(p_old_path);
}
#endif

// PUBLIC METHODS

void EditorSettings::initialize()
{
	if (!_data_initialized) {
		_data_initialized = true;
		project_metadata_dirty = false;
		last_order = 0;
		save_changed_setting = true;
		optimize_save = true;
		project_metadata.instantiate();
		initialized = true;
	}
}

void EditorSettings::finalize()
{
	if (!_data_initialized) {
		return;
	}
	save();
	changed_settings = HashSet<String>();
	auto_language = String();
	project_metadata.unref();
	clipboard.unref();
	shortcuts = HashMap<String, Ref<Shortcut>>();
	builtin_action_overrides = HashMap<String, List<InputEvent>>();
	favorites = Vector<String>();
	favorite_properties = HashMap<String, PackedStringArray>();
	recent_dirs = Vector<String>();
#ifndef DISABLE_DEPRECATED
	compat_map = HashMap<String, String>();
#endif
	initialized = false;
	_data_initialized = false;
}

String EditorSettings::get_existing_settings_path()
{
	const String config_dir = EditorPaths::get_config_dir();
	int minor = VLTR_VERSION_MINOR;
	String filename;

	do {
		if (VLTR_VERSION_MAJOR == 4 && minor < 3) {
			// Minor version is used since 4.3, so special case to load older settings.
			filename = vformat("editor_settings-%d.tres", VLTR_VERSION_MAJOR);
			minor = -1;
		}
		else {
			filename = vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, minor);
			minor--;
		}
	} while (minor >= 0 && !FileAccess::exists(config_dir.path_join(filename)));
	return config_dir.path_join(filename);
}

String EditorSettings::get_newest_settings_path()
{
	const String config_file_name =
		vformat("editor_settings-%d.%d.tres", VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR);
	return EditorPaths::get_config_dir().path_join(config_file_name);
}

void EditorSettings::init_shortcuts()
{
	ED_SHORTCUT("editor/open_search", TTRC("Focus Search/Filter Bar"),
		KeyModifierMask::CMD_OR_CTRL | Key::F);
}

void EditorSettings::save()
{
	if (!_data_initialized) {
		return;
	}

	changed_settings.clear();
	print_verbose("EditorSettings: Save OK!");
}

PackedStringArray EditorSettings::get_changed_settings()
{
	PackedStringArray arr;
	if (!_data_initialized) {
		return arr;
	}
	for (const String& setting : changed_settings) {
		arr.push_back(setting);
	}

	return arr;
}

bool EditorSettings::check_changed_settings_in_group(const String& p_setting_prefix)
{
	if (!_data_initialized) {
		return false;
	}
	for (const String& setting : changed_settings) {
		if (setting.begins_with(p_setting_prefix)) {
			return true;
		}
	}

	return false;
}

void EditorSettings::mark_setting_changed(const String& p_setting)
{
	if (!_data_initialized) {
		return;
	}
	changed_settings.insert(p_setting);
}

void EditorSettings::set_optimize_save(bool p_optimize)
{
	if (_data_initialized) {
		optimize_save = p_optimize;
	}
}

// Properties

// Metadata

void EditorSettings::save_project_metadata()
{
	if (!_data_initialized || !project_metadata_dirty) {
		return;
	}
	const String path = _get_project_metadata_path();
	Error err = project_metadata->save(path);
	ERR_FAIL_COND_MSG(err != OK, "Cannot save project metadata to file '" + path + "'.");
	project_metadata_dirty = false;
}

void EditorSettings::set_favorites_bind(const Vector<String>& p_favorites)
{
	if (!_data_initialized) {
		return;
	}
	favorites = p_favorites;
	String favorites_file;
	if (Engine::is_project_manager_hint()) {
		favorites_file = EditorPaths::get_config_dir().path_join("favorite_dirs");
	}
	else {
		favorites_file =
			EditorPaths::get_project_settings_dir().path_join("favorites");
	}
	Ref<FileAccess> f = FileAccess::open(favorites_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < favorites.size(); i++) {
			f->store_line(favorites[i]);
		}
	}
}

Vector<String> EditorSettings::get_favorites()
{
	return _data_initialized ? favorites : Vector<String>();
}

Vector<String> EditorSettings::get_favorite_folders()
{
	Vector<String> folder_favorites;
	if (!_data_initialized) {
		return folder_favorites;
	}
	folder_favorites.resize(favorites.size());
	String* folder_write = folder_favorites.ptrw();

	int i = 0;
	for (const String& fav : favorites) {
		if (fav.ends_with("/")) {
			folder_write[i] = fav;
			i++;
		}
	}
	folder_favorites.resize(i);
	return folder_favorites;
}

HashMap<String, PackedStringArray> EditorSettings::get_favorite_properties()
{
	return _data_initialized ? HashMap<String, PackedStringArray>(favorite_properties)
				: HashMap<String, PackedStringArray>();
}

void EditorSettings::set_recent_dirs(const Vector<String>& p_recent_dirs, bool p_update_file_dialog)
{
	if (p_update_file_dialog) {
		FileDialog::set_recent_list(p_recent_dirs);
	}
	set_recent_dirs_bind(p_recent_dirs);
}

void EditorSettings::set_recent_dirs_bind(const Vector<String>& p_recent_dirs)
{
	if (!_data_initialized) {
		return;
	}
	recent_dirs = p_recent_dirs;
	String recent_dirs_file;
	if (Engine::is_project_manager_hint()) {
		recent_dirs_file = EditorPaths::get_config_dir().path_join("recent_dirs");
	}
	else {
		recent_dirs_file =
			EditorPaths::get_project_settings_dir().path_join("recent_dirs");
	}
	Ref<FileAccess> f = FileAccess::open(recent_dirs_file, FileAccess::WRITE);
	if (f.is_valid()) {
		for (int i = 0; i < recent_dirs.size(); i++) {
			f->store_line(recent_dirs[i]);
		}
	}
}

Vector<String> EditorSettings::get_recent_dirs()
{
	return _data_initialized ? recent_dirs : Vector<String>();
}

HashMap<String, Color> EditorSettings::get_godot2_text_editor_theme()
{
	// Godot 2 is only a dark theme; it doesn't have a light theme counterpart.
	HashMap<String, Color> colors;
	colors["text_editor/theme/highlighting/symbol_color"] = Color(0.73, 0.87, 1.0);
	colors["text_editor/theme/highlighting/keyword_color"] = Color(1.0, 1.0, 0.7);
	colors["text_editor/theme/highlighting/control_flow_keyword_color"] = Color(1.0, 0.85, 0.7);
	colors["text_editor/theme/highlighting/base_type_color"] = Color(0.64, 1.0, 0.83);
	colors["text_editor/theme/highlighting/engine_type_color"] = Color(0.51, 0.83, 1.0);
	colors["text_editor/theme/highlighting/user_type_color"] = Color(0.42, 0.67, 0.93);
	colors["text_editor/theme/highlighting/comment_color"] = Color(0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/doc_comment_color"] = Color(0.5, 0.6, 0.7);
	colors["text_editor/theme/highlighting/string_color"] = Color(0.94, 0.43, 0.75);
	colors["text_editor/theme/highlighting/string_placeholder_color"] = Color(1, 0.75, 0.4);
	colors["text_editor/theme/highlighting/background_color"] = Color(0.13, 0.12, 0.15);
	colors["text_editor/theme/highlighting/completion_background_color"] = Color(0.17, 0.16, 0.2);
	colors["text_editor/theme/highlighting/completion_selected_color"] = Color(0.26, 0.26, 0.27);
	colors["text_editor/theme/highlighting/completion_existing_color"] =
		Color(0.87, 0.87, 0.87, 0.13);
	colors["text_editor/theme/highlighting/completion_scroll_color"] = Color(1, 1, 1, 0.29);
	colors["text_editor/theme/highlighting/completion_scroll_hovered_color"] = Color(1, 1, 1, 0.4);
	colors["text_editor/theme/highlighting/completion_font_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/text_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/line_number_color"] = Color(0.67, 0.67, 0.67, 0.4);
	colors["text_editor/theme/highlighting/safe_line_number_color"] = Color(0.67, 0.78, 0.67, 0.6);
	colors["text_editor/theme/highlighting/caret_color"] = Color(0.67, 0.67, 0.67);
	colors["text_editor/theme/highlighting/caret_background_color"] = Color(0, 0, 0);
	colors["text_editor/theme/highlighting/text_selected_color"] = Color(0, 0, 0, 0);
	colors["text_editor/theme/highlighting/selection_color"] = Color(0.41, 0.61, 0.91, 0.35);
	colors["text_editor/theme/highlighting/brace_mismatch_color"] = Color(1, 0.2, 0.2);
	colors["text_editor/theme/highlighting/current_line_color"] = Color(0.3, 0.5, 0.8, 0.15);
	colors["text_editor/theme/highlighting/line_length_guideline_color"] =
		Color(0.3, 0.5, 0.8, 0.1);
	colors["text_editor/theme/highlighting/word_highlighted_color"] = Color(0.8, 0.9, 0.9, 0.15);
	colors["text_editor/theme/highlighting/number_color"] = Color(0.92, 0.58, 0.2);
	colors["text_editor/theme/highlighting/function_color"] = Color(0.4, 0.64, 0.81);
	colors["text_editor/theme/highlighting/member_variable_color"] = Color(0.9, 0.31, 0.35);
	colors["text_editor/theme/highlighting/mark_color"] = Color(1.0, 0.4, 0.4, 0.4);
	colors["text_editor/theme/highlighting/warning_color"] = Color(1.0, 0.8, 0.4, 0.1);
	colors["text_editor/theme/highlighting/bookmark_color"] = Color(0.08, 0.49, 0.98);
	colors["text_editor/theme/highlighting/breakpoint_color"] = Color(0.9, 0.29, 0.3);
	colors["text_editor/theme/highlighting/executing_line_color"] = Color(0.98, 0.89, 0.27);
	colors["text_editor/theme/highlighting/code_folding_color"] = Color(0.8, 0.8, 0.8, 0.8);
	colors["text_editor/theme/highlighting/folded_code_region_color"] =
		Color(0.68, 0.46, 0.77, 0.2);
	colors["text_editor/theme/highlighting/search_result_color"] = Color(0.05, 0.25, 0.05, 1);
	colors["text_editor/theme/highlighting/search_result_border_color"] =
		Color(0.41, 0.61, 0.91, 0.38);
	colors["text_editor/theme/highlighting/gdscript/function_definition_color"] =
		Color(0.4, 0.9, 1.0);

	colors["text_editor/theme/highlighting/gdscript/global_function_color"] =
		Color(0.64, 0.64, 0.96);
	colors["text_editor/theme/highlighting/gdscript/node_path_color"] = Color(0.72, 0.77, 0.49);
	colors["text_editor/theme/highlighting/gdscript/node_reference_color"] =
		Color(0.39, 0.76, 0.35);
	colors["text_editor/theme/highlighting/gdscript/annotation_color"] = Color(1.0, 0.7, 0.45);
	colors["text_editor/theme/highlighting/gdscript/string_name_color"] = Color(1.0, 0.76, 0.65);
	colors["text_editor/theme/highlighting/comment_markers/critical_color"] =
		Color(0.77, 0.35, 0.35);
	colors["text_editor/theme/highlighting/comment_markers/warning_color"] =
		Color(0.72, 0.61, 0.48);
	colors["text_editor/theme/highlighting/comment_markers/notice_color"] = Color(0.56, 0.67, 0.51);
	return colors;
}

bool EditorSettings::is_default_text_editor_theme(const String& p_theme_name)
{
	return p_theme_name == "default" || p_theme_name == "godot 2" || p_theme_name == "custom";
}

Vector<String> EditorSettings::get_script_templates(
	const String& p_extension, const String& p_custom_path)
{
	Vector<String> templates;
	String template_dir = EditorPaths::get_script_templates_dir();
	if (!p_custom_path.is_empty()) {
		template_dir = p_custom_path;
	}
	Ref<DirAccess> d = DirAccess::open(template_dir);
	if (d.is_valid()) {
		d->list_dir_begin();
		String file = d->get_next();
		while (!file.is_empty()) {
			if (file.get_extension() == p_extension) {
				templates.push_back(file.get_basename());
			}
			file = d->get_next();
		}
		d->list_dir_end();
	}
	return templates;
}

String EditorSettings::get_editor_layouts_config()
{
	return EditorPaths::get_config_dir().path_join("editor_layouts.cfg");
}

float EditorSettings::get_auto_display_scale()
{
#ifdef LINUXBSD_ENABLED
	if (DisplayServer::get_name() == "Wayland") {
		float main_window_scale = DisplayServer::screen_get_scale(
			DisplayServerEnums::SCREEN_OF_MAIN_WINDOW);

		if (DisplayServer::get_screen_count() == 1 ||
			Math::fract(main_window_scale) != 0) {
			// If we have a single screen or the screen of the window is fractional, all
			// bets are off. At this point, let's just return the current's window scale,
			// which is special-cased to the scale of `DisplayServerEnums::SCREEN_OF_MAIN_WINDOW`.
			return main_window_scale;
		}

		// If the above branch didn't fire, fractional scaling isn't going to work
		// properly anyways (we're need the ability to change the UI scale at runtime).
		// At this point it's more convenient to "supersample" like we do with other
		// platforms, hoping that the user is only using integer-scaled screens.
		return DisplayServer::screen_get_max_scale();
	}
#endif

#if defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
	return DisplayServer::screen_get_max_scale();
#else
	const int screen = DisplayServer::window_get_current_screen();

	if (DisplayServer::screen_get_size(screen) == Vector2i()) {
		// Invalid screen size, skip.
		return 1.0;
	}

#if defined(WINDOWS_ENABLED)
	return DisplayServer::screen_get_dpi(screen) / 96.0;
#else
	// Use the smallest dimension to use a correct display scale on portrait displays.
	const int smallest_dimension = MIN(DisplayServer::screen_get_size(screen).x,
		DisplayServer::screen_get_size(screen).y);
	if (DisplayServer::screen_get_dpi(screen) >= 192 &&
		smallest_dimension >= 1400) {
		// hiDPI display.
		return 2.0;
	}
	else if (smallest_dimension >= 1700) {
		// Likely a hiDPI display, but we aren't certain due to the returned DPI.
		// Use an intermediate scale to handle this situation.
		return 1.5;
	}
	else if (smallest_dimension <= 800) {
		// Small loDPI display. Use a smaller display scale so that editor elements fit more easily.
		// Icons won't look great, but this is better than having editor elements overflow from its
		// window.
		return 0.75;
	}
	return 1.0;
#endif // defined(WINDOWS_ENABLED)

#endif // defined(MACOS_ENABLED) || defined(ANDROID_ENABLED)
}

// Shortcuts

void EditorSettings::_add_shortcut_default(const String& p_path, const Ref<Shortcut>& p_shortcut)
{
	if (_data_initialized) {
		shortcuts[p_path] = p_shortcut;
	}
}

void EditorSettings::remove_shortcut(const String& p_path)
{
	if (_data_initialized) {
		shortcuts.erase(p_path);
	}
}

bool EditorSettings::is_shortcut(const String& p_path, const InputEvent& p_event)
{
	if (!_data_initialized) {
		return false;
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator E = shortcuts.find(p_path);
	ERR_FAIL_COND_V_MSG(!E, false, "Unknown Shortcut: " + p_path + ".");

	return E->value->matches_event(p_event);
}

bool EditorSettings::has_shortcut(const String& p_path)
{
	return get_shortcut(p_path).is_valid();
}

Ref<Shortcut> EditorSettings::get_shortcut(const String& p_path)
{
	if (!_data_initialized) {
		return Ref<Shortcut>();
	}
	HashMap<String, Ref<Shortcut>>::ConstIterator SC = shortcuts.find(p_path);
	if (SC) {
		return SC->value;
	}

	// If no shortcut with the provided name is found in the list, check the built-in shortcuts.
	// Use the first item in the action list for the shortcut event, since a shortcut can only have
	// 1 linked event.

	Ref<Shortcut> sc;
	HashMap<String, List<InputEvent>>::ConstIterator builtin_override =
		builtin_action_overrides.find(p_path);
	if (builtin_override) {
		sc.instantiate();
		sc->set_events_list(&builtin_override->value);
		sc->set_name(InputMap::get_builtin_display_name(p_path));
	}

	// If there was no override, check the default builtins to see if it has an InputEvent for the
	// provided name.
	if (sc.is_null()) {
		HashMap<String, List<InputEvent>>::ConstIterator builtin_default =
			InputMap::get_builtins_with_feature_overrides_applied().find(p_path);
		if (builtin_default) {
			sc.instantiate();
			sc->set_events_list(&builtin_default->value);
			sc->set_name(InputMap::get_builtin_display_name(p_path));
		}
	}

	if (sc.is_valid()) {
		// Add the shortcut to the list.
		shortcuts[p_path] = sc;
		return sc;
	}

	return Ref<Shortcut>();
}

Vector<String> EditorSettings::_get_shortcut_list()
{
	List<String> shortcut_list;
	get_shortcut_list(&shortcut_list);
	Vector<String> ret;
	for (const String& shortcut : shortcut_list) {
		ret.push_back(shortcut);
	}
	return ret;
}

void EditorSettings::get_shortcut_list(List<String>* r_shortcuts)
{
	if (!_data_initialized) {
		return;
	}
	for (const KeyValue<String, Ref<Shortcut>>& E : shortcuts) {
		r_shortcuts->push_back(E.key);
	}
}

Ref<Shortcut> ED_GET_SHORTCUT(const String& p_path)
{
	ERR_FAIL_COND_V_MSG(
		!EditorSettings::is_initialized(), nullptr, "EditorSettings not instantiated yet.");

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);

	ERR_FAIL_COND_V_MSG(sc.is_null(), sc, "Used ED_GET_SHORTCUT with invalid shortcut: " + p_path);

	return sc;
}

void ED_SHORTCUT_OVERRIDE(
	const String& p_path, const String& p_feature, Key p_keycode, bool p_physical)
{
	if (!EditorSettings::is_initialized()) {
		return;
	}

	Ref<Shortcut> sc = EditorSettings::get_shortcut(p_path);
	ERR_FAIL_COND_MSG(sc.is_null(), "Used ED_SHORTCUT_OVERRIDE with invalid shortcut: " + p_path);

	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);

	ED_SHORTCUT_OVERRIDE_ARRAY(p_path, p_feature, arr, p_physical);
}

Ref<Shortcut> ED_SHORTCUT(
	const String& p_path, const String& p_name, Key p_keycode, bool p_physical)
{
	PackedInt32Array arr;
	arr.push_back((int32_t)p_keycode);
	return ED_SHORTCUT_ARRAY(p_path, p_name, arr, p_physical);
}

void EditorSettings::_rename_setting(const String& p_old_name, const String& p_new_name) {}

void EditorSettings::erase(const String& p_setting) {}

bool EditorSettings::has_setting(const String& p_setting) { return false; }

String EditorSettings::get_language() { return String(); }

void EditorSettings::set_favorites(const Vector<String>& p_favorites, bool p_update_file_dialog) {}

void EditorSettings::set_favorite_properties(
	const HashMap<String, PackedStringArray>& p_favorite_properties)
{
}

void EditorSettings::notify_changes() {}

void ED_SHORTCUT_OVERRIDE_ARRAY(const String& p_path, const String& p_feature,
	const PackedInt32Array& p_keycodes, bool p_physical)
{
}

Ref<Shortcut> ED_SHORTCUT_ARRAY(
	const String& p_path, const String& p_name, const PackedInt32Array& p_keycodes, bool p_physical)
{
	Ref<Shortcut> s = memnew(Shortcut);
	return s;
}

#include "servers/display/display_server.h"

float EditorScale::_scale = 1.0f;

void EditorScale::set_scale(float p_scale) {
	_scale = p_scale;
}

float EditorScale::get_scale() {
	return _scale;
}

#include "servers/display/display_server.h"

#include "main/splash.gen.h"
#include "editor/translations/editor_translations.gen.h"
#include "main/splash.gen.h"
#include "editor/translations/property_translations.gen.h"

Vector<String> get_editor_locales() {
	Vector<String> locales;

	for (const EditorTranslationList *etl = _editor_translations; etl->data; etl++) {
		const String &locale = etl->lang;
		locales.push_back(locale);
	}

	return locales;
}

static void _load(const Ref<TranslationDomain> p_domain, const String &p_locale, const EditorTranslationList *p_etl) {
	for (const EditorTranslationList *etl = p_etl; etl->data; etl++) {
		if (etl->lang == p_locale) {
			LocalVector<uint8_t> data;
			data.resize_uninitialized(etl->uncomp_size);
			const int64_t ret = Compression::decompress(data.ptr(), etl->uncomp_size, etl->data, etl->comp_size, Compression::MODE_DEFLATE);
			ERR_FAIL_COND_MSG(ret == -1, "Compressed file is corrupt.");

			Ref<FileAccessMemory> fa;
			fa.instantiate();
			fa->open_custom(data.ptr(), data.size());

			Ref<Translation> tr = ResourceLoader::load_translation(fa);
			if (tr.is_valid()) {
				tr->set_locale(etl->lang);
				p_domain->add_translation(tr);
				break;
			}
		}
	}
}

void load_editor_translations(const String &p_locale) {
	Ref<TranslationDomain> domain;

	domain = TranslationServer::get_editor_domain();
	domain->clear();
	_load(domain, p_locale, _editor_translations);
	_load(domain, p_locale, _extractable_translations);

	domain = TranslationServer::get_property_domain();
	domain->clear();
	_load(domain, p_locale, _property_translations);
}

void load_doc_translations(const String &p_locale) {
	const Ref<TranslationDomain> domain = TranslationServer::get_doc_domain();
	domain->clear();
	_load(domain, p_locale, _doc_translations);
}

Vector<Vector<String>> get_extractable_message_list() {
	Vector<Vector<String>> list;

	for (const EditorTranslationList *etl = _extractable_translations; etl->data; etl++) {
		if (strcmp(etl->lang, "source")) {
			continue;
		}

		LocalVector<uint8_t> data;
		data.resize_uninitialized(etl->uncomp_size);
		const int64_t ret = Compression::decompress(data.ptr(), etl->uncomp_size, etl->data, etl->comp_size, Compression::MODE_DEFLATE);
		ERR_FAIL_COND_V_MSG(ret == -1, list, "Compressed file is corrupt.");

		Ref<FileAccessMemory> fa;
		fa.instantiate();
		fa->open_custom(data.ptr(), data.size());

		// Taken from TranslationLoaderPO, modified to work specifically with POTs.
		{
			const String path = fa->get_path();

			fa->seek(0);

			enum Status {
				STATUS_NONE,
				STATUS_READING_ID,
				STATUS_READING_STRING,
				STATUS_READING_CONTEXT,
				STATUS_READING_PLURAL,
			};

			Status status = STATUS_NONE;

			String msg_id;
			String msg_id_plural;
			String msg_context;

			int line = 1;
			bool entered_context = false;
			bool is_eof = false;

			while (!is_eof) {
				String l = fa->get_line().strip_edges();
				is_eof = fa->eof_reached();

				// If we reached last line and it's not a content line, break, otherwise let processing that last loop.
				if (is_eof && l.is_empty()) {
					if (status == STATUS_READING_ID || status == STATUS_READING_CONTEXT || status == STATUS_READING_PLURAL) {
						ERR_FAIL_V_MSG(Vector<Vector<String>>(), "Unexpected EOF while reading POT file at: " + path + ":" + itos(line));
					} else {
						break;
					}
				}

				if (l.begins_with("msgctxt")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_STRING && status != STATUS_READING_PLURAL, Vector<Vector<String>>(),
							"Unexpected 'msgctxt', was expecting 'msgid_plural' or 'msgstr' before 'msgctxt' while parsing: " + path + ":" + itos(line));

					// In POT files, "msgctxt" appears before "msgid". If we encounter a "msgctxt", we add what we have read
					// and set "entered_context" to true to prevent adding twice.
					if (!msg_id.is_empty()) {
						Vector<String> msgs;
						msgs.push_back(msg_id);
						msgs.push_back(msg_context);
						msgs.push_back(msg_id_plural);
						list.push_back(msgs);
					}
					msg_context = "";
					l = l.substr(7).strip_edges();
					status = STATUS_READING_CONTEXT;
					entered_context = true;
				}

				if (l.begins_with("msgid_plural")) {
					if (status != STATUS_READING_ID) {
						ERR_FAIL_V_MSG(Vector<Vector<String>>(), "Unexpected 'msgid_plural', was expecting 'msgid' before 'msgid_plural' while parsing: " + path + ":" + itos(line));
					}
					l = l.substr(12).strip_edges();
					status = STATUS_READING_PLURAL;
				} else if (l.begins_with("msgid")) {
					ERR_FAIL_COND_V_MSG(status == STATUS_READING_ID, Vector<Vector<String>>(), "Unexpected 'msgid', was expecting 'msgstr' while parsing: " + path + ":" + itos(line));

					if (!msg_id.is_empty() && !entered_context) {
						Vector<String> msgs;
						msgs.push_back(msg_id);
						msgs.push_back(msg_context);
						msgs.push_back(msg_id_plural);
						list.push_back(msgs);
					}

					l = l.substr(5).strip_edges();
					status = STATUS_READING_ID;
					// If we did not encounter msgctxt, we reset context to empty to reset it.
					if (!entered_context) {
						msg_context = "";
					}
					msg_id = "";
					msg_id_plural = "";
					entered_context = false;
				}

				if (l.begins_with("msgstr[")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_PLURAL, Vector<Vector<String>>(),
							"Unexpected 'msgstr[]', was expecting 'msgid_plural' before 'msgstr[]' while parsing: " + path + ":" + itos(line));
					l = l.substr(9).strip_edges();
				} else if (l.begins_with("msgstr")) {
					ERR_FAIL_COND_V_MSG(status != STATUS_READING_ID, Vector<Vector<String>>(),
							"Unexpected 'msgstr', was expecting 'msgid' before 'msgstr' while parsing: " + path + ":" + itos(line));
					l = l.substr(6).strip_edges();
					status = STATUS_READING_STRING;
				}

				if (l.is_empty() || l.begins_with("#")) {
					line++;
					continue; // Nothing to read or comment.
				}

				ERR_FAIL_COND_V_MSG(!l.begins_with("\"") || status == STATUS_NONE, Vector<Vector<String>>(), "Invalid line '" + l + "' while parsing: " + path + ":" + itos(line));

				l = l.substr(1);
				// Find final quote, ignoring escaped ones (\").
				// The escape_next logic is necessary to properly parse things like \\"
				// where the backslash is the one being escaped, not the quote.
				int end_pos = -1;
				bool escape_next = false;
				for (int i = 0; i < l.length(); i++) {
					if (l[i] == '\\' && !escape_next) {
						escape_next = true;
						continue;
					}

					if (l[i] == '"' && !escape_next) {
						end_pos = i;
						break;
					}

					escape_next = false;
				}

				ERR_FAIL_COND_V_MSG(end_pos == -1, Vector<Vector<String>>(), "Expected '\"' at end of message while parsing: " + path + ":" + itos(line));

				l = l.substr(0, end_pos);
				l = l.c_unescape();

				if (status == STATUS_READING_ID) {
					msg_id += l;
				} else if (status == STATUS_READING_CONTEXT) {
					msg_context += l;
				} else if (status == STATUS_READING_PLURAL) {
					msg_id_plural += l;
				}

				line++;
			}
		}
	}

	return list;
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

int EditorFileSystem::nb_files_total = 0;
EditorFileSystem::ScannedDirectory* EditorFileSystem::first_scan_root_dir = nullptr;

// the name is the version, to keep compatibility with different versions of Godot
#define CACHE_FILE_NAME "filesystem_cache10"

int EditorFileSystemDirectory::find_file_index(const String& p_file) const
{
	for (int i = 0; i < files.size(); i++) {
		if (std::get<0>(*(files[i])) == p_file) {
			return i;
		}
	}
	return -1;
}

int EditorFileSystemDirectory::find_dir_index(const String& p_dir) const
{
	for (int i = 0; i < subdirs.size(); i++) {
		if (subdirs[i]->name == p_dir) {
			return i;
		}
	}

	return -1;
}

void EditorFileSystemDirectory::force_update()
{
	// We set modified_time to 0 to force `EditorFileSystem::_scan_fs_changes` to search changes in
	// the directory
	modified_time = 0;
}

int EditorFileSystemDirectory::get_subdir_count() const { return subdirs.size(); }

EditorFileSystemDirectory* EditorFileSystemDirectory::get_subdir(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, subdirs.size(), nullptr);
	return subdirs[p_idx];
}

int EditorFileSystemDirectory::get_file_count() const { return files.size(); }

String EditorFileSystemDirectory::get_file(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");

	return std::get<0>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_path() const
{
	int parents = 0;
	const EditorFileSystemDirectory* efd = this;
	// Determine the level of nesting.
	while (efd->parent) {
		parents++;
		efd = efd->parent;
	}

	if (parents == 0) {
		return "res://";
	}

	// Using PackedStringArray, because the path is built in reverse order.
	PackedStringArray path_bits;
	// Allocate an array based on nesting. It will store path bits.
	path_bits.resize(parents + 2); // Last String is empty, so paths end with /.
	String* path_write = path_bits.ptrw();
	path_write[0] = "res:/";

	efd = this;
	for (int i = parents; i > 0; i--) {
		path_write[i] = efd->name;
		efd = efd->parent;
	}
	return String("/").join(path_bits);
}

String EditorFileSystemDirectory::get_file_path(int p_idx) const
{
	return get_path().path_join(get_file(p_idx));
}

ResourceUID::ID EditorFileSystemDirectory::get_file_uid(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), ResourceUID::INVALID_ID);
	return std::get<3>(*(files[p_idx]));
}

Vector<String> EditorFileSystemDirectory::get_file_deps(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), Vector<String>());
	Vector<String> deps;

	for (int i = 0; i < std::get<10>(*(files[p_idx])).size(); i++) {
		String dep = std::get<10>(*(files[p_idx]))[i];
		int sep_idx = dep.find("::"); // may contain type information, unwanted
		if (sep_idx != -1) {
			dep = dep.substr(0, sep_idx);
		}
		ResourceUID::ID uid = ResourceUID::text_to_id(dep);
		if (uid != ResourceUID::INVALID_ID) {
			// return proper dependency resource from uid
			if (ResourceUID::has_id(uid)) {
				dep = ResourceUID::get_id_path(uid);
			}
			else {
				continue;
			}
		}
		deps.push_back(dep);
	}
	return deps;
}

bool EditorFileSystemDirectory::get_file_import_is_valid(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), false);
	return std::get<8>(*(files[p_idx]));
}

uint64_t EditorFileSystemDirectory::get_file_modified_time(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), 0);
	return std::get<4>(*(files[p_idx]));
}

uint64_t EditorFileSystemDirectory::get_file_import_modified_time(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), 0);
	return std::get<5>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_file_script_class_name(int) const { return String(); }
String EditorFileSystemDirectory::get_file_script_class_extends(int) const { return String(); }
String EditorFileSystemDirectory::get_file_script_class_icon_path(int) const { return String(); }
String EditorFileSystemDirectory::get_file_icon_path(int) const { return String(); }

String EditorFileSystemDirectory::get_file_type(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");
	return std::get<1>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_file_resource_script_class(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, files.size(), "");
	return std::get<2>(*(files[p_idx]));
}

String EditorFileSystemDirectory::get_name() { return name; }

EditorFileSystemDirectory* EditorFileSystemDirectory::get_parent() { return parent; }

EditorFileSystemDirectory::EditorFileSystemDirectory()
{
	modified_time = 0;
	parent = nullptr;
}

EditorFileSystemDirectory::~EditorFileSystemDirectory()
{
	for (EditorFileSystemDirectory::FileInfo* fi : files) {
		memdelete(fi);
	}

	for (EditorFileSystemDirectory* dir : subdirs) {
		memdelete(dir);
	}
}

EditorFileSystem::ScannedDirectory::~ScannedDirectory()
{
	for (ScannedDirectory* dir : subdirs) {
		memdelete(dir);
	}
}

void EditorFileSystem::_load_first_scan_root_dir()
{
	Ref<DirAccess> d = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	first_scan_root_dir = memnew(ScannedDirectory);
	first_scan_root_dir->full_path = "res://";

	nb_files_total = _scan_new_dir(first_scan_root_dir, d);
}

void EditorFileSystem::scan_for_uid()
{
	// Load file structure into memory.
	_load_first_scan_root_dir();

	// Load extensions for which an .import should exists.
	List<String> extensionsl;
	HashSet<String> import_extensions;
	ResourceFormatImporter::get_recognized_extensions(&extensionsl);
	for (const String& E : extensionsl) {
		import_extensions.insert(E);
	}

	// Scan the file system to load uid.
	_scan_for_uid_directory(first_scan_root_dir, import_extensions);

	// It's done, resetting the callback method to prevent a second scan.
	ResourceUID::scan_for_uid_on_startup = nullptr;
}

void EditorFileSystem::_scan_for_uid_directory(
	const ScannedDirectory* p_scan_dir, const HashSet<String>& p_import_extensions)
{
	for (ScannedDirectory* scan_sub_dir : p_scan_dir->subdirs) {
		_scan_for_uid_directory(scan_sub_dir, p_import_extensions);
	}

	for (const String& scan_file : p_scan_dir->files) {
		const String ext = scan_file.get_extension().to_lower();

		if (ext == "uid" || ext == "import") {
			continue;
		}

		const String path = p_scan_dir->full_path.path_join(scan_file);
		ResourceUID::ID uid = ResourceUID::INVALID_ID;
		if (p_import_extensions.has(ext)) {
			if (FileAccess::exists(path + ".import")) {
				uid = ResourceFormatImporter::get_resource_uid(path);
			}
		}
		else {
			uid = ResourceLoader::get_resource_uid(path);
		}

		if (uid != ResourceUID::INVALID_ID) {
			if (!ResourceUID::has_id(uid)) {
				ResourceUID::add_id(uid, path);
			}
		}
	}
}

void EditorFileSystem::_save_filesystem_cache()
{
	group_file_cache.clear();

	String fscache =
		EditorPaths::get_project_settings_dir().path_join(CACHE_FILE_NAME);

	Ref<FileAccess> f = FileAccess::open(fscache, FileAccess::WRITE);
	ERR_FAIL_COND_MSG(
		f.is_null(), "Cannot create file '" + fscache + "'. Check user write permissions.");

	f->store_line(filesystem_settings_version_for_import);
	_save_filesystem_cache(filesystem, f);
}

bool EditorFileSystem::_is_test_for_reimport_needed(const String& p_path,
	uint64_t p_last_modification_time, uint64_t p_modification_time,
	uint64_t p_last_import_modification_time, uint64_t p_import_modification_time,
	const Vector<String>& p_import_dest_paths)
{
	// The idea here is to trust the cache. If the last modification times in the cache correspond
	// to the last modification times of the files on disk, it means the files have not changed
	// since the last import, and the files in .godot/imported (p_import_dest_paths) should all be
	// valid.
	if (p_last_modification_time != p_modification_time) {
		return true;
	}
	if (p_last_import_modification_time != p_import_modification_time) {
		return true;
	}
	if (reimport_on_missing_imported_files) {
		for (const String& path : p_import_dest_paths) {
			if (!FileAccess::exists(path)) {
				return true;
			}
		}
	}
	return false;
}

int EditorFileSystem::_scan_new_dir(ScannedDirectory* p_dir, Ref<DirAccess>& da)
{
	List<String> dirs;
	List<String> files;

	String cd = da->get_current_dir();

	da->list_dir_begin();
	while (true) {
		String f = da->get_next();
		if (f.is_empty()) {
			break;
		}

		if (da->current_is_hidden()) {
			continue;
		}

		if (da->current_is_dir()) {
			if (f.begins_with(".")) { // Ignore special and . / ..
				continue;
			}

			if (_should_skip_directory(cd.path_join(f))) {
				continue;
			}

			dirs.push_back(f);

		}
		else {
			files.push_back(f);
		}
	}

	da->list_dir_end();

	auto fn_cmp = [](const String& p_a, const String& p_b) { return p_a.filenocasecmp_to(p_b) < 0; };
	dirs.sort_custom<decltype(fn_cmp)>(fn_cmp);
	files.sort_custom<decltype(fn_cmp)>(fn_cmp);

	int nb_files_total_scan = 0;

	for (const String& dir : dirs) {
		if (da->change_dir(dir) == OK) {
			String d = da->get_current_dir();

			if (d == cd || !d.begins_with(cd)) {
				da->change_dir(cd); // avoid recursion
			}
			else {
				ScannedDirectory* sd = memnew(ScannedDirectory);
				sd->name = dir;
				sd->full_path = p_dir->full_path.path_join(sd->name);

				nb_files_total_scan += _scan_new_dir(sd, da);

				p_dir->subdirs.push_back(sd);

				da->change_dir("..");
			}
		}
		else {
			ERR_PRINT("Cannot go into subdir '" + dir + "'.");
		}
	}

	p_dir->files = files;
	nb_files_total_scan += files.size();

	return nb_files_total_scan;
}

void EditorFileSystem::_process_removed_files(const HashSet<String>& p_processed_files) {}

void EditorFileSystem::_delete_internal_files(const String& p_file)
{
	if (FileAccess::exists(p_file + ".import")) {
		List<String> paths;
		ResourceFormatImporter::get_internal_resource_path_list(p_file, &paths);
		Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		for (const String& E : paths) {
			da->remove(E);
		}
		da->remove(p_file + ".import");
	}
	if (FileAccess::exists(p_file + ".uid")) {
		DirAccess::remove_absolute(p_file + ".uid");
	}
}

int EditorFileSystem::_insert_actions_delete_files_directory(EditorFileSystemDirectory* p_dir)
{
	int nb_files = 0;
	nb_files += p_dir->files.size();

	for (EditorFileSystemDirectory* sub_dir : p_dir->subdirs) {
		nb_files += _insert_actions_delete_files_directory(sub_dir);
	}

	return nb_files;
}

String EditorFileSystem::_get_file_by_class_name(EditorFileSystemDirectory* p_dir,
	const String& p_class_name, EditorFileSystemDirectory::FileInfo*& r_file_info)
{
	if (p_class_name.is_empty() && !p_dir->files.is_empty()) {
		r_file_info = p_dir->files[0];
		return p_dir->get_path().path_join(std::get<0>(*(r_file_info)));
	}
	r_file_info = nullptr;
	return "";
}

bool EditorFileSystem::is_scanning()
{
	return EditorFileSystem::instance->_impl_is_scanning();
}

bool EditorFileSystem::_impl_is_scanning() const
{ return scanning || scanning_changes || first_scan; }

float EditorFileSystem::get_scanning_progress() const { return scan_total; }

EditorFileSystemDirectory* EditorFileSystem::get_filesystem()
{
	return EditorFileSystem::instance->_impl_get_filesystem();
}

EditorFileSystemDirectory* EditorFileSystem::_impl_get_filesystem()
{ return filesystem; }

void EditorFileSystem::_save_filesystem_cache(
	EditorFileSystemDirectory* p_dir, Ref<FileAccess> p_file)
{
	if (!p_dir) {
		return; // none
	}
	p_file->store_line("::" + p_dir->get_path() + "::" + String::num_int64(p_dir->modified_time));

	for (int i = 0; i < p_dir->files.size(); i++) {
		const EditorFileSystemDirectory::FileInfo* file_info = p_dir->files[i];
		if (!std::get<9>(*(file_info)).is_empty()) {
			group_file_cache.insert(std::get<9>(*(file_info)));
		}

		String type = std::get<1>(*(file_info));
		if (!std::get<2>(*(file_info)).is_empty()) {
			type += "/" + String(std::get<2>(*(file_info)));
		}

		PackedStringArray cache_string;
		cache_string.append(std::get<0>(*(file_info)));
		cache_string.append(type);
		cache_string.append(itos(std::get<3>(*(file_info))));
		cache_string.append(itos(std::get<4>(*(file_info))));
		cache_string.append(itos(std::get<5>(*(file_info))));
		cache_string.append(itos(std::get<8>(*(file_info))));
		cache_string.append(std::get<9>(*(file_info)));
		cache_string.append(String("<>").join({String(), String(), String(), "0", "0",
			std::get<6>(*(file_info)), String("<*>").join(std::get<7>(*(file_info)))}));
		cache_string.append(String("<>").join(std::get<10>(*(file_info))));

		p_file->store_line(String("::").join(cache_string));
	}

	for (int i = 0; i < p_dir->subdirs.size(); i++) {
		_save_filesystem_cache(p_dir->subdirs[i], p_file);
	}
}

bool EditorFileSystem::_find_file(
	const String& p_file, EditorFileSystemDirectory** r_d, int& r_file_pos) const
{
	// todo make faster

	if (!filesystem || scanning) {
		return false;
	}

	String f = ProjectSettings::localize_path(p_file);
	if (!f.begins_with("res://")) {
		return false;
	}
	f = f.substr(6);
	f = f.replace_char('\\', '/');

	Vector<String> path = f.split("/");

	if (path.is_empty()) {
		return false;
	}
	const String file = path[path.size() - 1];
	const String file_lower = file.to_lower();
	path.resize(path.size() - 1);

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	EditorFileSystemDirectory* fs = filesystem;

	for (const String& path_bit : path) {
		if (path_bit.begins_with(".")) {
			return false;
		}
		const String path_bit_lower = path_bit.to_lower();

		int idx = -1;
		for (int j = 0; j < fs->get_subdir_count(); j++) {
			if (is_case_sensitive) {
				if (fs->get_subdir(j)->get_name() == path_bit) {
					idx = j;
					break;
				}
			}
			else {
				if (fs->get_subdir(j)->get_name().to_lower() == path_bit_lower) {
					idx = j;
					break;
				}
			}
		}

		if (idx == -1) {
			// Only create a missing directory in memory when it exists on disk.
			if (!dir->dir_exists(fs->get_path().path_join(path_bit))) {
				return false;
			}
			EditorFileSystemDirectory* efsd = memnew(EditorFileSystemDirectory);

			efsd->name = path_bit;
			efsd->parent = fs;

			int idx2 = 0;
			for (int j = 0; j < fs->get_subdir_count(); j++) {
				if (efsd->name.filenocasecmp_to(fs->get_subdir(j)->get_name()) < 0) {
					break;
				}
				idx2++;
			}

			if (idx2 == fs->get_subdir_count()) {
				fs->subdirs.push_back(efsd);
			}
			else {
				fs->subdirs.insert(idx2, efsd);
			}
			fs = efsd;
		}
		else {
			fs = fs->get_subdir(idx);
		}
	}

	int cpos = -1;
	for (int i = 0; i < fs->files.size(); i++) {
		if (is_case_sensitive) {
			if (std::get<0>(*(fs->files[i])) == file) {
				cpos = i;
				break;
			}
		}
		else {
			if (std::get<0>(*(fs->files[i])).to_lower() == file_lower) {
				cpos = i;
				break;
			}
		}
	}

	r_file_pos = cpos;
	*r_d = fs;

	return cpos != -1;
}

String EditorFileSystem::get_file_type(const String& p_file)
{
	return EditorFileSystem::instance->_impl_get_file_type(p_file);
}

String EditorFileSystem::_impl_get_file_type(const String& p_file) const
{
	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;

	if (!_find_file(p_file, &fs, cpos)) {
		return "";
	}

	return std::get<1>(*(fs->files[cpos]));
}

EditorFileSystemDirectory* EditorFileSystem::find_file(const String& p_file, int* r_index)
{
	return EditorFileSystem::instance->_impl_find_file(p_file, r_index);
}

EditorFileSystemDirectory* EditorFileSystem::_impl_find_file(const String& p_file, int* r_index) const
{
	if (!filesystem || scanning) {
		return nullptr;
	}

	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;
	if (!_find_file(p_file, &fs, cpos)) {
		return nullptr;
	}

	if (r_index) {
		*r_index = cpos;
	}

	return fs;
}

ResourceUID::ID EditorFileSystem::get_file_uid(const String& p_path)
{
	return EditorFileSystem::instance->_impl_get_file_uid(p_path);
}

ResourceUID::ID EditorFileSystem::_impl_get_file_uid(const String& p_path) const
{
	int file_idx;
	EditorFileSystemDirectory* directory = find_file(p_path, &file_idx);

	if (!directory) {
		return ResourceUID::INVALID_ID;
	}
	return std::get<3>(*(directory->files[file_idx]));
}

EditorFileSystemDirectory* EditorFileSystem::get_filesystem_path(const String& p_path)
{
	return EditorFileSystem::instance->_impl_get_filesystem_path(p_path);
}

EditorFileSystemDirectory* EditorFileSystem::_impl_get_filesystem_path(const String& p_path)
{
	if (!filesystem || scanning) {
		return nullptr;
	}

	String f = ProjectSettings::localize_path(p_path);

	if (!f.begins_with("res://")) {
		return nullptr;
	}

	f = f.substr(6);
	f = f.replace_char('\\', '/');
	if (f.is_empty()) {
		return filesystem;
	}

	if (f.ends_with("/")) {
		f = f.substr(0, f.length() - 1);
	}

	Vector<String> path = f.split("/");

	if (path.is_empty()) {
		return nullptr;
	}

	EditorFileSystemDirectory* fs = filesystem;

	for (int i = 0; i < path.size(); i++) {
		int idx = -1;
		for (int j = 0; j < fs->get_subdir_count(); j++) {
			if (fs->get_subdir(j)->get_name() == path[i]) {
				idx = j;
				break;
			}
		}

		if (idx == -1) {
			return nullptr;
		}
		else {
			fs = fs->get_subdir(idx);
		}
	}

	return fs;
}

void EditorFileSystem::_save_late_updated_files()
{
	// files that already existed, and were modified, need re-scanning for dependencies upon project
	// restart. This is done via saving this special file
	String fscache =
		EditorPaths::get_project_settings_dir().path_join("filesystem_update4");
	Ref<FileAccess> f = FileAccess::open(fscache, FileAccess::WRITE);
	ERR_FAIL_COND_MSG(
		f.is_null(), "Cannot create file '" + fscache + "'. Check user write permissions.");
	for (const String& E : late_update_files) {
		f->store_line(E);
	}
}

Vector<String> EditorFileSystem::_get_dependencies(const String& p_path)
{
	// Avoid error spam on first opening of a not yet imported project by treating the following
	// situation as a benign one, not letting the file open error happen: the resource is of an
	// importable type but it has not been imported yet.
	if (ResourceFormatImporter::recognize_path(p_path)) {
		const String& internal_path =
			ResourceFormatImporter::get_internal_resource_path(p_path);
		if (!internal_path.is_empty() &&
			!FileAccess::exists(
				internal_path)) { // If path is empty (error), keep the code flow to the error.
			return Vector<String>();
		}
	}

	List<String> deps;
	ResourceLoader::get_dependencies(p_path, &deps);

	Vector<String> ret;
	for (const String& E : deps) {
		ret.push_back(E);
	}

	return ret;
}

void EditorFileSystem::_queue_update_scene_groups(const String& p_path)
{
	MutexLock update_scene_lock(update_scene_mutex);
	update_scene_paths.insert(p_path);
}

void EditorFileSystem::_get_all_scenes(EditorFileSystemDirectory* p_dir, HashSet<String>& r_list)
{
	for (int i = 0; i < p_dir->get_file_count(); i++) {
		if (p_dir->get_file_type(i) == SNAME("PackedScene")) {
			r_list.insert(p_dir->get_file_path(i));
		}
	}

	for (int i = 0; i < p_dir->get_subdir_count(); i++) {
		_get_all_scenes(p_dir->get_subdir(i), r_list);
	}
}

HashSet<String> EditorFileSystem::get_valid_extensions() const
{
	return HashSet<String>(valid_extensions);
}

void EditorFileSystem::_find_group_files(EditorFileSystemDirectory* efd,
	HashMap<String, Vector<String>>& group_files, HashSet<String>& groups_to_reimport)
{
	int fc = efd->files.size();
	const EditorFileSystemDirectory::FileInfo* const* files = efd->files.ptr();
	for (int i = 0; i < fc; i++) {
		if (groups_to_reimport.has(std::get<9>(*(files[i])))) {
			if (!group_files.has(std::get<9>(*(files[i])))) {
				group_files[std::get<9>(*(files[i]))] = Vector<String>();
			}
			group_files[std::get<9>(*(files[i]))].push_back(efd->get_file_path(i));
		}
	}

	for (int i = 0; i < efd->get_subdir_count(); i++) {
		_find_group_files(efd->get_subdir(i), group_files, groups_to_reimport);
	}
}

bool EditorFileSystem::_should_skip_directory(const String& p_path)
{
	String project_data_path = ProjectSettings::get_project_data_path();
	if (p_path == project_data_path || p_path.begins_with(project_data_path + "/")) {
		return true;
	}

	if (FileAccess::exists(p_path.path_join("project.vltr"))) {
		// Skip if another project inside this.
		if (!EditorFileSystem::is_initialized() || EditorFileSystem::doing_first_scan()) {
			WARN_PRINT_ONCE(vformat(
				"Detected another project.vltr at %s. The folder will be ignored.", p_path));
		}
		return true;
	}

	if (FileAccess::exists(p_path.path_join(".gdignore"))) {
		// Skip if a `.gdignore` file is inside this.
		return true;
	}

	return false;
}

bool EditorFileSystem::is_group_file(const String& p_path) const
{
	return group_file_cache.has(p_path);
}

ResourceUID::ID EditorFileSystem::_resource_saver_get_resource_id_for_path(
	const String& p_path, bool p_generate)
{
	if (!p_path.is_resource_file() ||
		p_path.begins_with(ProjectSettings::get_project_data_path())) {
		// Saved externally (configuration file) or internal file, do not assign an ID.
		return ResourceUID::INVALID_ID;
	}

	EditorFileSystemDirectory* fs = nullptr;
	int cpos = -1;

	if (!EditorFileSystem::instance->_find_file(p_path, &fs, cpos)) {
		// Fallback to ResourceLoader if filesystem cache fails (can happen during scanning etc.).
		ResourceUID::ID fallback = ResourceLoader::get_resource_uid(p_path);
		if (fallback != ResourceUID::INVALID_ID) {
			return fallback;
		}

		if (p_generate) {
			return ResourceUID::create_id_for_path(
				p_path); // Just create a new one, we will be notified of save anyway and fetch the
						 // right UID at that time, to keep things simple.
		}
		else {
			return ResourceUID::INVALID_ID;
		}
	}
	else if (std::get<3>(*(fs->files[cpos])) != ResourceUID::INVALID_ID) {
		return std::get<3>(*(fs->files[cpos]));
	}
	else if (p_generate) {
		return ResourceUID::create_id_for_path(
			p_path); // Just create a new one, we will be notified of save anyway and fetch the
					 // right UID at that time, to keep things simple.
	}
	else {
		return ResourceUID::INVALID_ID;
	}
}

bool EditorFileSystem::_can_import_file(const String& p_file)
{
	for (const String& F : import_extensions) {
		if (p_file.right(F.length()).nocasecmp_to(F) == 0) {
			return true;
		}
	}

	return false;
}

EditorFileSystem::~EditorFileSystem()
{
	memdelete(filesystem);
	filesystem = nullptr;
	ResourceSaver::set_get_resource_id_for_path(nullptr);
}

bool EditorFileSystem::_scan_extensions() { return true; }

#ifdef CACHE_FILE_NAME
#undef CACHE_FILE_NAME
#endif

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

bool EditorPaths::are_paths_valid() { return _initialized ? paths_valid : false; }

String EditorPaths::get_data_dir() { return _initialized ? data_dir : String(); }

String EditorPaths::get_config_dir() { return _initialized ? config_dir : String(); }

String EditorPaths::get_cache_dir() { return _initialized ? cache_dir : String(); }

String EditorPaths::get_temp_dir() { return _initialized ? temp_dir : String(); }

String EditorPaths::get_project_data_dir() { return _initialized ? project_data_dir : String(); }

bool EditorPaths::is_self_contained() { return _initialized ? self_contained : false; }

String EditorPaths::get_self_contained_file()
{
	return _initialized ? self_contained_file : String();
}

String EditorPaths::get_export_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_data_dir().path_join(export_templates_folder);
}

String EditorPaths::get_debug_keystore_path()
{
#ifdef ANDROID_ENABLED
	return "assets://keystores/debug.keystore";
#else
	return get_data_dir().path_join("keystores/debug.keystore");
#endif
}

// This returns paths like "res://.godot/editor".
String EditorPaths::get_project_settings_dir()
{
	return get_project_data_dir().path_join("editor");
}

String EditorPaths::get_text_editor_themes_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(text_editor_themes_folder);
}

String EditorPaths::get_script_templates_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(script_templates_folder);
}

String EditorPaths::get_feature_profiles_dir()
{
	ERR_FAIL_COND_V(!_initialized, String());
	return get_config_dir().path_join(feature_profiles_folder);
}

void EditorPaths::finalize()
{
	if (!_initialized) {
		return;
	}
	paths_valid = false;
	self_contained = false;
	data_dir = String();
	config_dir = String();
	cache_dir = String();
	temp_dir = String();
	project_data_dir = String();
	self_contained_file = String();
	export_templates_folder = String();
	text_editor_themes_folder = String();
	script_templates_folder = String();
	feature_profiles_folder = String();
	_initialized = false;
}

void EditorPaths::initialize()
{
	ERR_FAIL_COND(_initialized);
	_initialized = true;
	paths_valid = false;
	self_contained = false;
	export_templates_folder = "export_templates";
	text_editor_themes_folder = "text_editor_themes";
	script_templates_folder = "script_templates";
	feature_profiles_folder = "feature_profiles";

	project_data_dir = ProjectSettings::get_project_data_path();

	// Self-contained mode if a `._sc_` or `_sc_` file is present in executable dir.
	String exe_path = OS::get_executable_path().get_base_dir();
	Ref<DirAccess> d = DirAccess::create_for_path(exe_path);
	if (d->file_exists(exe_path + "/._sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/._sc_";
	}
	else if (d->file_exists(exe_path + "/_sc_")) {
		self_contained = true;
		self_contained_file = exe_path + "/_sc_";
	}

	// On macOS, look outside .app bundle, since .app bundle is read-only.
	// Note: This will not work if Gatekeeper path randomization is active.
	if (OS::has_feature("macos") && exe_path.ends_with("MacOS") &&
		exe_path.path_join("..").simplify_path().ends_with("Contents")) {
		exe_path = exe_path.path_join("../../..").simplify_path();
		d = DirAccess::create_for_path(exe_path);
		if (d->file_exists(exe_path + "/._sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/._sc_";
		}
		else if (d->file_exists(exe_path + "/_sc_")) {
			self_contained = true;
			self_contained_file = exe_path + "/_sc_";
		}
	}

	String data_path;
	String config_path;
	String cache_path;

	if (self_contained) {
		// editor is self contained, all in same folder
		data_path = exe_path;
		data_dir = data_path.path_join("editor_data");
		config_path = exe_path;
		config_dir = data_dir;
		cache_path = exe_path;
		cache_dir = data_dir.path_join("cache");
		temp_dir = data_dir.path_join("temp");
	}
	else {
		// Typically XDG_DATA_HOME or %APPDATA%.
		data_path = OS::get_data_path();
		data_dir = data_path.path_join(OS::get_godot_dir_name());
		// Can be different from data_path e.g. on Linux or macOS.
		config_path = OS::get_config_path();
		config_dir = config_path.path_join(OS::get_godot_dir_name());
		// Can be different from above paths, otherwise a subfolder of data_dir.
		cache_path = OS::get_cache_path();
		if (cache_path == data_path) {
			cache_dir = data_dir.path_join("cache");
		}
		else {
			cache_dir = cache_path.path_join(OS::get_godot_dir_name());
		}
		temp_dir = OS::get_temp_path();
	}

	paths_valid =
		(!data_path.is_empty() && !config_path.is_empty() && !cache_path.is_empty());
	ERR_FAIL_COND_MSG(!paths_valid, "Editor data, config, or cache paths are invalid.");

	// Validate or create each dir and its relevant subdirectories.

	Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	// Data dir.
	{
		if (dir->change_dir(data_dir) != OK) {
			dir->make_dir_recursive(data_dir);
			if (dir->change_dir(data_dir) != OK) {
				ERR_PRINT("Could not create editor data directory: " + data_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(export_templates_folder)) {
			dir->make_dir(export_templates_folder);
		}
	}

	// Config dir.
	{
		if (dir->change_dir(config_dir) != OK) {
			dir->make_dir_recursive(config_dir);
			if (dir->change_dir(config_dir) != OK) {
				ERR_PRINT("Could not create editor config directory: " + config_dir);
				paths_valid = false;
			}
		}

		if (!dir->dir_exists(text_editor_themes_folder)) {
			dir->make_dir(text_editor_themes_folder);
		}
		if (!dir->dir_exists(script_templates_folder)) {
			dir->make_dir(script_templates_folder);
		}
		if (!dir->dir_exists(feature_profiles_folder)) {
			dir->make_dir(feature_profiles_folder);
		}
	}

	// Cache dir.
	{
		if (dir->change_dir(cache_dir) != OK) {
			dir->make_dir_recursive(cache_dir);
			if (dir->change_dir(cache_dir) != OK) {
				ERR_PRINT("Could not create editor cache directory: " + cache_dir);
				paths_valid = false;
			}
		}
	}

	// Temporary dir.
	{
		if (dir->change_dir(temp_dir) != OK) {
			dir->make_dir_recursive(temp_dir);
			if (dir->change_dir(temp_dir) != OK) {
				ERR_PRINT("Could not create editor temporary directory: " + temp_dir);
				paths_valid = false;
			}
		}
	}

	// Validate or create project-specific editor data dir,
	// including shader cache subdir.
	if (Engine::is_project_manager_hint() ||
		(Main::is_cmdline_tool() && !ProjectSettings::is_project_loaded())) {
		// Nothing to create, use shared editor data dir for shader cache.
		Engine::set_shader_cache_path(data_dir);
	}
	else {
		Ref<DirAccess> dir_res = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		if (dir_res->change_dir(project_data_dir) != OK) {
			dir_res->make_dir_recursive(project_data_dir);
			if (dir_res->change_dir(project_data_dir) != OK) {
				ERR_PRINT("Could not create project data directory (" + project_data_dir +
						  ") in: " + dir_res->get_current_dir());
				paths_valid = false;
			}
		}

		// Check that the project data directory `.gdignore` file exists.
		String project_data_gdignore_file_path = project_data_dir.path_join(".gdignore");
		if (!FileAccess::exists(project_data_gdignore_file_path)) {
			// Add an empty .gdignore file to avoid scan.
			Ref<FileAccess> f =
				FileAccess::open(project_data_gdignore_file_path, FileAccess::WRITE);
			if (f.is_valid()) {
				f->store_line("");
			}
			else {
				ERR_PRINT("Failed to create file " + project_data_gdignore_file_path.quote() + ".");
			}
		}

		Engine::set_shader_cache_path(project_data_dir);

		// Editor metadata dir.
		if (!dir_res->dir_exists("editor")) {
			dir_res->make_dir("editor");
		}
		// Imported assets dir.
		String imported_files_path = ProjectSettings::get_imported_files_path();
		if (!dir_res->dir_exists(imported_files_path)) {
			dir_res->make_dir(imported_files_path);
		}
	}
}

#include "core/templates/list.h"

#if defined(TOOLS_ENABLED)
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

const String ResourceImporterScene::material_extension[3] = {".tres", ".res", ".material"};

String ResourceImporterScene::get_importer_name() const
{
	// For compatibility with 4.2 and earlier we need to keep the "scene" and "animation_library"
	// names. However this is arbitrary so for new import types we can use any string.
	if (_scene_import_type == "PackedScene") {
		return "scene";
	}
	else if (_scene_import_type == "AnimationLibrary") {
		return "animation_library";
	}
	return _scene_import_type;
}

String ResourceImporterScene::get_visible_name() const
{
	// This is displayed on the UI. Friendly names here are nice but not vital, so fall back to the
	// type.
	if (_scene_import_type == "PackedScene") {
		return "Scene";
	}
	else if (_scene_import_type == "ArrayMesh") {
		return "Single Mesh";
	}
	return _scene_import_type.capitalize();
}

void ResourceImporterScene::get_recognized_extensions(List<String>* p_extensions) const
{
	get_scene_importer_extensions(p_extensions);
}

String ResourceImporterScene::get_save_extension() const
{
	if (_scene_import_type == "PackedScene") {
		return "scn";
	}
	return "res";
}

String ResourceImporterScene::get_resource_type() const { return _scene_import_type; }

int ResourceImporterScene::get_format_version() const { return 1; }

int ResourceImporterScene::get_preset_count() const { return 0; }

String ResourceImporterScene::get_preset_name(int p_idx) const { return String(); }

static bool _teststr(const String& p_what, const String& p_str)
{
	String what = p_what;

	// Remove trailing spaces and numbers, some apps like blender add ".number" to duplicates
	// (dot is replaced with _ as invalid character) so also compensate for this.
	while (what.length() && (is_digit(what[what.length() - 1]) || what[what.length() - 1] <= 32 ||
								what[what.length() - 1] == '_')) {
		what = what.substr(0, what.length() - 1);
	}

	if (what.containsn("$" + p_str)) { // Blender and other stuff.
		return true;
	}
	if (what.to_lower().ends_with(
			"-" + p_str)) { // collada only supports "_" and "-" besides letters
		return true;
	}
	if (what.to_lower().ends_with(
			"_" + p_str)) { // collada only supports "_" and "-" besides letters
		return true;
	}
	return false;
}

static String _fixstr(const String& p_what, const String& p_str)
{
	String what = p_what;

	// Remove trailing spaces and numbers, some apps like blender add ".number" to duplicates
	// (dot is replaced with _ as invalid character) so also compensate for this.
	while (what.length() && (is_digit(what[what.length() - 1]) || what[what.length() - 1] <= 32 ||
								what[what.length() - 1] == '_')) {
		what = what.substr(0, what.length() - 1);
	}

	String end = p_what.substr(what.length());

	if (what.containsn("$" + p_str)) { // Blender and other stuff.
		return what.replace("$" + p_str, "") + end;
	}
	if (what.to_lower().ends_with(
			"-" + p_str)) { // collada only supports "_" and "-" besides letters
		return what.substr(0, what.length() - (p_str.length() + 1)) + end;
	}
	if (what.to_lower().ends_with(
			"_" + p_str)) { // collada only supports "_" and "-" besides letters
		return what.substr(0, what.length() - (p_str.length() + 1)) + end;
	}
	return what;
}

static void _pre_gen_shape_list(
	Ref<ImporterMesh>& mesh, Vector<Ref<Shape3D>>& r_shape_list, bool p_convex)
{
	ERR_FAIL_COND_MSG(mesh.is_null(), "Cannot generate shape list with null mesh value.");
	if (!p_convex) {
		Ref<Shape3D> shape = mesh->create_trimesh_shape();
		r_shape_list.push_back(shape);
	}
	else {
		Vector<Ref<Shape3D>> cd;
		cd.push_back(mesh->create_convex_shape(true,
			/*Passing false, otherwise VHACD will be used to simplify (Decompose) the Mesh.*/
			false));
		if (cd.size()) {
			for (int i = 0; i < cd.size(); i++) {
				r_shape_list.push_back(cd[i]);
			}
		}
	}
}


void _rescale_skin(Vector3 p_scale, Ref<Skin> p_skin)
{
	// MESH and SKIN data divide, to compensate for object position multiplying.
	for (int i = 0; i < p_skin->get_bind_count(); i++) {
		Transform3D transform = p_skin->get_bind_pose(i);
		p_skin->set_bind_pose(i, Transform3D(transform.basis, p_scale * transform.origin));
	}
}

void ResourceImporterScene::_optimize_animations(
	AnimationPlayer* anim, float p_max_vel_error, float p_max_ang_error, int p_prc_error)
{
	LocalVector<String> anim_names;
	anim->get_animation_list(&anim_names);
	for (const String& E : anim_names) {
		Ref<Animation> a = anim->get_animation(E);
		a->optimize(p_max_vel_error, p_max_ang_error, p_prc_error);
	}
}

void ResourceImporterScene::_compress_animations(AnimationPlayer* anim, int p_page_size_kb)
{
	LocalVector<String> anim_names;
	anim->get_animation_list(&anim_names);
	for (const String& E : anim_names) {
		Ref<Animation> a = anim->get_animation(E);
		a->compress(p_page_size_kb * 1024);
	}
}

void ResourceImporterScene::_replace_owner(Node* p_node, Node* p_scene, Node* p_new_owner)
{
	if (p_node != p_new_owner && p_node->get_owner() == p_scene) {
		p_node->set_owner(p_new_owner);
	}

	for (int i = 0; i < p_node->get_child_count(); i++) {
		Node* n = p_node->get_child(i);
		_replace_owner(n, p_scene, p_new_owner);
	}
}

void ResourceImporterScene::_add_shapes(Node* p_node, const Vector<Ref<Shape3D>>& p_shapes)
{
	for (const Ref<Shape3D>& E : p_shapes) {
		CollisionShape3D* cshape = memnew(CollisionShape3D);
		cshape->set_shape(E);
		p_node->add_child(cshape, true);

		cshape->set_owner(p_node->get_owner());
	}
}

Vector<Ref<EditorSceneFormatImporter>> ResourceImporterScene::scene_importers;

bool ResourceImporterScene::has_advanced_options() const { return false; }

void ResourceImporterScene::show_advanced_options(const String& p_path) {}

ResourceImporterScene::ResourceImporterScene(const String& p_scene_import_type)
{
	_scene_import_type = p_scene_import_type;
}

void ResourceImporterScene::add_scene_importer(
	Ref<EditorSceneFormatImporter> p_importer, bool p_first_priority)
{
	ERR_FAIL_COND(p_importer.is_null());
	if (p_first_priority) {
		scene_importers.insert(0, p_importer);
	}
	else {
		scene_importers.push_back(p_importer);
	}
}

void ResourceImporterScene::remove_scene_importer(Ref<EditorSceneFormatImporter> p_importer)
{
	scene_importers.erase(p_importer);
}

void ResourceImporterScene::clean_up_importer_plugins()
{
	scene_importers.clear();
}

void ResourceImporterScene::get_scene_importer_extensions(List<String>* p_extensions)
{
	for (Ref<EditorSceneFormatImporter> importer_elem : scene_importers) {
		importer_elem->get_extensions(p_extensions);
	}
}

void EditorSceneFormatImporter::get_extensions(List<String>* r_extensions) const
{
	if (is_fbx) {
		r_extensions->push_back("fbx");
	}
	else {
		r_extensions->push_back("gltf");
		r_extensions->push_back("glb");
	}
}

#include "servers/display/display_server.h"


#include "servers/display/display_server.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "editor/import/atlas_import_failed.xpm"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void ResourceImporterTexture::_texture_reimport_roughness(const Ref<CompressedTexture2D>& p_tex,
	const String&, RSE::TextureDetectRoughnessChannel)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::_texture_reimport_3d(const Ref<CompressedTexture2D>& p_tex)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::_texture_reimport_normal(const Ref<CompressedTexture2D>& p_tex)
{
	ERR_FAIL_COND(p_tex.is_null());
}

void ResourceImporterTexture::set_mode(Mode p_mode)
{
	switch (p_mode) {
	case MODE_2D_ARRAY:
		target = TARGET_LAYERED_2D_ARRAY;
		break;
	case MODE_CUBEMAP:
		target = TARGET_CUBEMAP;
		break;
	case MODE_CUBEMAP_ARRAY:
		target = TARGET_CUBEMAP_ARRAY;
		break;
	case MODE_3D:
		target = TARGET_TEXTURE_3D;
		break;
	}
}

ResourceImporterTexture::Mode ResourceImporterTexture::_get_layered_mode() const
{
	switch (target) {
	case TARGET_LAYERED_2D_ARRAY:
		return MODE_2D_ARRAY;
	case TARGET_CUBEMAP:
		return MODE_CUBEMAP;
	case TARGET_CUBEMAP_ARRAY:
		return MODE_CUBEMAP_ARRAY;
	case TARGET_TEXTURE_3D:
		return MODE_3D;
	default:
		return MODE_CUBEMAP;
	}
}

String ResourceImporterTexture::get_importer_name() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "texture";
	case TARGET_LAYERED_2D_ARRAY:
		return "2d_array_texture";
	case TARGET_CUBEMAP:
		return "cubemap_texture";
	case TARGET_CUBEMAP_ARRAY:
		return "cubemap_array_texture";
	case TARGET_TEXTURE_3D:
		return "3d_texture";
	case TARGET_TEXTURE_ATLAS:
		return "texture_atlas";
	case TARGET_IMAGE:
		return "image";
	case TARGET_BITMAP:
		return "bitmap";
	case TARGET_SVG:
		return "svg";
	}
	ERR_FAIL_V(String());
}

String ResourceImporterTexture::get_visible_name() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "Texture2D";
	case TARGET_LAYERED_2D_ARRAY:
		return "Texture2DArray";
	case TARGET_CUBEMAP:
		return "Cubemap";
	case TARGET_CUBEMAP_ARRAY:
		return "CubemapArray";
	case TARGET_TEXTURE_3D:
		return "Texture3D";
	case TARGET_TEXTURE_ATLAS:
		return "TextureAtlas";
	case TARGET_IMAGE:
		return "Image";
	case TARGET_BITMAP:
		return "BitMap";
	case TARGET_SVG:
		return "ImageTexture";
	}
	ERR_FAIL_V(String());
}

void ResourceImporterTexture::get_recognized_extensions(List<String>* p_extensions) const
{
	if (!p_extensions) {
		return;
	}
	if (target == TARGET_SVG) {
		p_extensions->push_back("svg");
		return;
	}
	ImageLoader::get_recognized_extensions(p_extensions);
}

String ResourceImporterTexture::get_save_extension() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "ctex";
	case TARGET_LAYERED_2D_ARRAY:
		return "ctexarray";
	case TARGET_CUBEMAP:
		return "ccube";
	case TARGET_CUBEMAP_ARRAY:
		return "ccubearray";
	case TARGET_TEXTURE_3D:
		return "ctex3d";
	case TARGET_TEXTURE_ATLAS:
		return "res";
	case TARGET_IMAGE:
		return "image";
	case TARGET_BITMAP:
		return "res";
	case TARGET_SVG:
		return "dpitex";
	}
	ERR_FAIL_V(String());
}

String ResourceImporterTexture::get_resource_type() const
{
	switch (target) {
	case TARGET_TEXTURE_2D:
		return "CompressedTexture2D";
	case TARGET_LAYERED_2D_ARRAY:
	case TARGET_CUBEMAP:
	case TARGET_CUBEMAP_ARRAY:
		return "CompressedTextureLayered";
	case TARGET_TEXTURE_3D:
		return "CompressedTexture3D";
	case TARGET_TEXTURE_ATLAS:
		return "Texture2D";
	case TARGET_IMAGE:
		return "Image";
	case TARGET_BITMAP:
		return "BitMap";
	case TARGET_SVG:
		return "ImageTexture";
	}
	ERR_FAIL_V(String());
}

int ResourceImporterTexture::get_preset_count() const
{
	if (target == TARGET_TEXTURE_2D) {
		return 3;
	}
	return 0;
}

String ResourceImporterTexture::get_preset_name(int p_idx) const
{
	if (target == TARGET_TEXTURE_2D && p_idx >= 0 && p_idx < 3) {
		static const char* preset_names[] = {
			TTRC("2D/3D (Auto-Detect)"),
			TTRC("2D"),
			TTRC("3D"),
		};

		return TTRGET(preset_names[p_idx]);
	}
	return String();
}

String ResourceImporterTexture::get_option_group_file() const
{
	if (target == TARGET_TEXTURE_ATLAS) {
		return "atlas_file";
	}
	return String();
}

void ResourceImporterTexture::_remap_channels(Ref<Image>& r_image, ChannelRemap p_options[4])
{
	ERR_FAIL_COND(r_image->is_compressed());

	// Currently HDR inverted remapping is not allowed.
	bool attempted_hdr_inverted = false;
	if (r_image->get_format() >= Image::FORMAT_RF &&
		r_image->get_format() <= Image::FORMAT_RGBE9995) {
		// Formats which can hold HDR data cannot be inverted the same way as unsigned normalized
		// ones (1.0 - channel).
		for (int i = 0; i < 4; i++) {
			switch (p_options[i]) {
			case REMAP_INV_R:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_R;
				break;
			case REMAP_INV_G:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_G;
				break;
			case REMAP_INV_B:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_B;
				break;
			case REMAP_INV_A:
				attempted_hdr_inverted = true;
				p_options[i] = REMAP_A;
				break;
			default:
				break;
			}
		}
	}

	if (attempted_hdr_inverted) {
		WARN_PRINT("Attempted to use an inverted channel remap on an HDR image. The remap has been "
				   "changed to its uninverted equivalent.");
	}

	// Optimization: Set the remap from 'unused' to either 0 or 1 to avoid repeated checks in the
	// conversion loop.
	for (int i = 0; i < 4; i++) {
		if (p_options[i] == REMAP_UNUSED) {
			p_options[i] = i == 3 ? REMAP_1 : REMAP_0;
		}
	}

	// Expand the image's channel count in the event that the current set of channels doesn't allow
	// for the desired remap.
	const Image::Format original_format = r_image->get_format();
	const uint32_t channel_mask = Image::get_format_component_mask(original_format);

	// Whether a channel is supported by the format itself.
	const bool has_channel_r = channel_mask & 0x1;
	const bool has_channel_g = channel_mask & 0x2;
	const bool has_channel_b = channel_mask & 0x4;
	const bool has_channel_a = channel_mask & 0x8;

	// Whether a certain channel needs to be remapped.
	const bool remap_r =
		p_options[0] != REMAP_R ? !(!has_channel_r && p_options[0] == REMAP_0) : false;
	const bool remap_g =
		p_options[1] != REMAP_G ? !(!has_channel_g && p_options[1] == REMAP_0) : false;
	const bool remap_b =
		p_options[2] != REMAP_B ? !(!has_channel_b && p_options[2] == REMAP_0) : false;
	const bool remap_a =
		p_options[3] != REMAP_A ? !(!has_channel_a && p_options[3] == REMAP_1) : false;

	if (!(remap_r || remap_g || remap_b || remap_a)) {
		// Default color map, do nothing.
		return;
	}

	// Whether a certain channel set is needed, either from the source or the remap.
	const bool needs_rg = remap_g || has_channel_g;
	const bool needs_rgb = remap_b || has_channel_b;
	const bool needs_rgba = remap_a || has_channel_a;

	bool could_not_expand = false;
	switch (original_format) {
	case Image::FORMAT_R8:
	case Image::FORMAT_RG8:
	case Image::FORMAT_RGB8: {
		// Convert to either RGBA8, RGB8 or RG8.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBA8);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGB8);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RG8);
		}
	} break;
	case Image::FORMAT_RH:
	case Image::FORMAT_RGH:
	case Image::FORMAT_RGBH: {
		// Convert to either RGBAH, RGBH or RGH.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBAH);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGBH);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RGH);
		}
	} break;
	case Image::FORMAT_RF:
	case Image::FORMAT_RGF:
	case Image::FORMAT_RGBF: {
		// Convert to either RGBAF, RGBF or RGF.
		if (needs_rgba) {
			r_image->convert(Image::FORMAT_RGBAF);
		}
		else if (needs_rgb) {
			r_image->convert(Image::FORMAT_RGBF);
		}
		else if (needs_rg) {
			r_image->convert(Image::FORMAT_RGF);
		}
	} break;
	case Image::FORMAT_L8: {
		const bool uniform_rgb = (p_options[0] == p_options[1] && p_options[1] == p_options[2]) ||
								 !(remap_r || remap_g || remap_b);
		if (uniform_rgb) {
			// Uniform RGB.
			if (needs_rgba) {
				r_image->convert(Image::FORMAT_LA8);
			}
		}
		else {
			// Non-uniform RGB.
			if (needs_rgba) {
				r_image->convert(Image::FORMAT_RGBA8);
			}
			else {
				r_image->convert(Image::FORMAT_RGB8);
			}
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_LA8: {
		const bool uniform_rgb = (p_options[0] == p_options[1] && p_options[1] == p_options[2]) ||
								 !(remap_r || remap_g || remap_b);
		if (!uniform_rgb) {
			// Non-uniform RGB.
			r_image->convert(Image::FORMAT_RGBA8);
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_RGB565: {
		if (needs_rgba) {
			// RGB565 doesn't have an alpha expansion, convert to RGBA8.
			r_image->convert(Image::FORMAT_RGBA8);
			could_not_expand = true;
		}
	} break;
	case Image::FORMAT_RGBE9995: {
		if (needs_rgba) {
			// RGB9995 doesn't have an alpha expansion, convert to RGBAH.
			r_image->convert(Image::FORMAT_RGBAH);
			could_not_expand = true;
		}
	} break;

	default: {
	} break;
	}

	if (could_not_expand) {
		WARN_PRINT(vformat("Unable to expand image format %s's channels (the target format does "
						   "not exist), converting to %s as a fallback.",
			Image::get_format_name(original_format),
			Image::get_format_name(r_image->get_format())));
	}

	// Remap the channels.
	for (int x = 0; x < r_image->get_width(); x++) {
		for (int y = 0; y < r_image->get_height(); y++) {
			Color src = r_image->get_pixel(x, y);
			Color dst;

			for (int i = 0; i < 4; i++) {
				switch (p_options[i]) {
				case REMAP_R:
					dst[i] = src.r;
					break;
				case REMAP_G:
					dst[i] = src.g;
					break;
				case REMAP_B:
					dst[i] = src.b;
					break;
				case REMAP_A:
					dst[i] = src.a;
					break;

				case REMAP_INV_R:
					dst[i] = 1.0f - src.r;
					break;
				case REMAP_INV_G:
					dst[i] = 1.0f - src.g;
					break;
				case REMAP_INV_B:
					dst[i] = 1.0f - src.b;
					break;
				case REMAP_INV_A:
					dst[i] = 1.0f - src.a;
					break;

				case REMAP_0:
					dst[i] = 0.0f;
					break;
				case REMAP_1:
					dst[i] = 1.0f;
					break;

				default:
					break;
				}
			}

			r_image->set_pixel(x, y, dst);
		}
	}
}

void ResourceImporterTexture::_invert_y_channel(Ref<Image>& r_image)
{
	// Inverting the green channel can be used to flip a normal map's direction.
	// There's no standard when it comes to normal map Y direction, so this is
	// sometimes needed when using a normal map exported from another program.
	// See <http://wiki.polycount.com/wiki/Normal_Map_Technical_Details#Common_Swizzle_Coordinates>.
	const int height = r_image->get_height();
	const int width = r_image->get_width();

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			const Color color = r_image->get_pixel(i, j);
			r_image->set_pixel(i, j, Color(color.r, 1 - color.g, color.b, color.a));
		}
	}
}

void ResourceImporterTexture::_clamp_hdr_exposure(Ref<Image>& r_image)
{
	// Clamp HDR exposure following Filament's tonemapping formula.
	// This can be used to reduce fireflies in environment maps or reduce the influence
	// of the sun from an HDRI panorama on environment lighting (when a DirectionalLight3D is used
	// instead).
	const int height = r_image->get_height();
	const int width = r_image->get_width();

	// These values are chosen arbitrarily and seem to produce good results with 4,096 samples.
	const float linear = 4096.0;
	const float compressed = 16384.0;

	for (int i = 0; i < width; i++) {
		for (int j = 0; j < height; j++) {
			const Color color = r_image->get_pixel(i, j);
			const float luma = color.get_luminance();

			Color clamped_color;
			if (luma <= linear) {
				clamped_color = color;
			}
			else {
				clamped_color =
					(color / luma) * ((linear * linear - compressed * luma) /
										 (2 * linear - compressed - luma));
			}

			r_image->set_pixel(i, j, clamped_color);
		}
	}
}

void ResourceImporterTexture::_save_tex(Vector<Ref<Image>> p_images, const String& p_to_path,
	int p_compress_mode, float p_lossy, const Image::BasisUniversalPackerParams& p_basisu_params,
	Image::CompressMode p_vram_compression, Image::CompressProfile p_vram_compression_profile,
	Image::CompressSource p_csource, Image::UsedChannels used_channels, bool p_mipmaps,
	bool p_force_po2, Image::BPTCFormat p_bptc_format)
{
	Vector<Ref<Image>> mipmap_images; // for 3D
	Mode layered_mode = _get_layered_mode();

	if (layered_mode == MODE_3D) {
		// 3D saves in its own way

		for (int i = 0; i < p_images.size(); i++) {
			if (p_images.write[i]->has_mipmaps()) {
				p_images.write[i]->clear_mipmaps();
			}

			if (p_force_po2) {
				p_images.write[i]->resize_to_po2();
			}
		}

		if (p_mipmaps) {
			Vector<Ref<Image>> parent_images = p_images;
			// create 3D mipmaps, this is horrible, though not used very often
			int w = p_images[0]->get_width();
			int h = p_images[0]->get_height();
			int d = p_images.size();

			while (w > 1 || h > 1 || d > 1) {
				Vector<Ref<Image>> mipmaps;
				int mm_w = MAX(1, w >> 1);
				int mm_h = MAX(1, h >> 1);
				int mm_d = MAX(1, d >> 1);

				for (int i = 0; i < mm_d; i++) {
					Ref<Image> mm =
						Image::create_empty(mm_w, mm_h, false, p_images[0]->get_format());
					Vector3 pos;
					pos.z = float(i) * float(d) / float(mm_d) + 0.5;
					for (int x = 0; x < mm_w; x++) {
						for (int y = 0; y < mm_h; y++) {
							pos.x = float(x) * float(w) / float(mm_w) + 0.5;
							pos.y = float(y) * float(h) / float(mm_h) + 0.5;

							Vector3i posi = Vector3i(pos);
							Vector3 fract = pos - Vector3(posi);
							Vector3i posi_n = posi;
							if (posi_n.x < w - 1) {
								posi_n.x++;
							}
							if (posi_n.y < h - 1) {
								posi_n.y++;
							}
							if (posi_n.z < d - 1) {
								posi_n.z++;
							}

							Color c000 = parent_images[posi.z]->get_pixel(posi.x, posi.y);
							Color c100 = parent_images[posi.z]->get_pixel(posi_n.x, posi.y);
							Color c010 = parent_images[posi.z]->get_pixel(posi.x, posi_n.y);
							Color c110 = parent_images[posi.z]->get_pixel(posi_n.x, posi_n.y);
							Color c001 = parent_images[posi_n.z]->get_pixel(posi.x, posi.y);
							Color c101 = parent_images[posi_n.z]->get_pixel(posi_n.x, posi.y);
							Color c011 = parent_images[posi_n.z]->get_pixel(posi.x, posi_n.y);
							Color c111 = parent_images[posi_n.z]->get_pixel(posi_n.x, posi_n.y);

							Color cx00 = c000.lerp(c100, fract.x);
							Color cx01 = c001.lerp(c101, fract.x);
							Color cx10 = c010.lerp(c110, fract.x);
							Color cx11 = c011.lerp(c111, fract.x);

							Color cy0 = cx00.lerp(cx10, fract.y);
							Color cy1 = cx01.lerp(cx11, fract.y);

							Color cz = cy0.lerp(cy1, fract.z);

							mm->set_pixel(x, y, cz);
						}
					}

					mipmaps.push_back(mm);
				}

				w = mm_w;
				h = mm_h;
				d = mm_d;

				mipmap_images.append_array(mipmaps);
				parent_images = mipmaps;
			}
		}
	}
	else {
		for (int i = 0; i < p_images.size(); i++) {
			if (p_force_po2) {
				p_images.write[i]->resize_to_po2();
			}

			if (p_mipmaps) {
				p_images.write[i]->generate_mipmaps(p_csource == Image::COMPRESS_SOURCE_NORMAL);
			}
			else {
				p_images.write[i]->clear_mipmaps();
			}
		}
	}

	Ref<FileAccess> f = FileAccess::open(p_to_path, FileAccess::WRITE);
	f->store_8('G');
	f->store_8('S');
	f->store_8('T');
	f->store_8('L');

	f->store_32(CompressedTextureLayered::FORMAT_VERSION);
	f->store_32(p_images.size()); // For 2d layers or 3d depth.
	f->store_32(layered_mode);
	f->store_32(0);

	f->store_32(0);
	f->store_32(mipmap_images.size()); // Adjust the amount of mipmaps.
	f->store_32(0);
	f->store_32(0);

	if ((p_compress_mode == COMPRESS_LOSSLESS || p_compress_mode == COMPRESS_LOSSY) &&
		p_images[0]->get_format() >= Image::FORMAT_RF) {
		p_compress_mode = COMPRESS_VRAM_UNCOMPRESSED; // These can't go as lossy.
	}

	for (int i = 0; i < p_images.size(); i++) {
		ResourceImporterTexture::save_to_ctex_format(f, p_images[i],
			ResourceImporterTexture::CompressMode(p_compress_mode), used_channels,
			p_vram_compression, p_vram_compression_profile, p_lossy, p_basisu_params,
			p_bptc_format);
	}

	for (int i = 0; i < mipmap_images.size(); i++) {
		ResourceImporterTexture::save_to_ctex_format(f, mipmap_images[i],
			ResourceImporterTexture::CompressMode(p_compress_mode), used_channels,
			p_vram_compression, p_vram_compression_profile, p_lossy, p_basisu_params,
			p_bptc_format);
	}
}

// FIXME: Rasterization has issues, see
// https://github.com/godotengine/godot/issues/68350#issuecomment-1305610290
[[maybe_unused]] static void _plot_triangle(Vector2i* p_vertices, const Vector2i& p_offset,
	bool p_transposed, Ref<Image> p_image, const Ref<Image>& p_src_image)
{
	int width = p_image->get_width();
	int height = p_image->get_height();
	int src_width = p_src_image->get_width();
	int src_height = p_src_image->get_height();

	int x[3];
	int y[3];

	for (int j = 0; j < 3; j++) {
		x[j] = p_vertices[j].x;
		y[j] = p_vertices[j].y;
	}

	// sort the points vertically
	if (y[1] > y[2]) {
		SWAP(x[1], x[2]);
		SWAP(y[1], y[2]);
	}
	if (y[0] > y[1]) {
		SWAP(x[0], x[1]);
		SWAP(y[0], y[1]);
	}
	if (y[1] > y[2]) {
		SWAP(x[1], x[2]);
		SWAP(y[1], y[2]);
	}

	double dx_far = double(x[2] - x[0]) / (y[2] - y[0] + 1);
	double dx_upper = double(x[1] - x[0]) / (y[1] - y[0] + 1);
	double dx_low = double(x[2] - x[1]) / (y[2] - y[1] + 1);
	double xf = x[0];
	double xt = x[0] + dx_upper; // if y[0] == y[1], special case
	int max_y = MIN(y[2], p_transposed ? (width - p_offset.x - 1) : (height - p_offset.y - 1));
	for (int yi = y[0]; yi < max_y; yi++) {
		if (yi >= 0) {
			for (int xi = (xf > 0 ? int(xf) : 0); xi < (xt <= src_width ? xt : src_width); xi++) {
				int px = xi, py = yi;
				int sx = px, sy = py;
				sx = CLAMP(sx, 0, src_width - 1);
				sy = CLAMP(sy, 0, src_height - 1);
				Color color = p_src_image->get_pixel(sx, sy);
				if (p_transposed) {
					SWAP(px, py);
				}
				px += p_offset.x;
				py += p_offset.y;

				// may have been cropped, so don't blit what is not visible?
				if (px < 0 || px >= width) {
					continue;
				}
				if (py < 0 || py >= height) {
					continue;
				}
				p_image->set_pixel(px, py, color);
			}

			for (int xi = (xf < src_width ? int(xf) : src_width - 1); xi >= (xt > 0 ? xt : 0);
				 xi--) {
				int px = xi, py = yi;
				int sx = px, sy = py;
				sx = CLAMP(sx, 0, src_width - 1);
				sy = CLAMP(sy, 0, src_height - 1);
				Color color = p_src_image->get_pixel(sx, sy);
				if (p_transposed) {
					SWAP(px, py);
				}
				px += p_offset.x;
				py += p_offset.y;

				// may have been cropped, so don't blit what is not visible?
				if (px < 0 || px >= width) {
					continue;
				}
				if (py < 0 || py >= height) {
					continue;
				}
				p_image->set_pixel(px, py, color);
			}
		}
		xf += dx_far;
		if (yi < y[1]) {
			xt += dx_upper;
		}
		else {
			xt += dx_low;
		}
	}
}

const char* ResourceImporterTexture::compression_formats[] = {"s3tc_bptc", "etc2_astc", nullptr};

ResourceImporterTexture::ResourceImporterTexture(bool p_singleton) :
	ResourceImporterTexture(TARGET_TEXTURE_2D, p_singleton)
{
}

ResourceImporterTexture::ResourceImporterTexture(ImportTarget p_target, bool p_singleton) :
	target(p_target)
{
	if (p_singleton) {
		singleton = this;
	}
	if (target == TARGET_TEXTURE_2D) {
		CompressedTexture2D::request_3d_callback = _texture_reimport_3d;
		CompressedTexture2D::request_roughness_callback = _texture_reimport_roughness;
		CompressedTexture2D::request_normal_callback = _texture_reimport_normal;
	}
}

ResourceImporterTexture::~ResourceImporterTexture()
{
	if (singleton == this) {
		singleton = nullptr;
	}
}

void ResourceImporterTexture::save_to_ctex_format(Ref<FileAccess> f, const Ref<Image>& p_image,
	CompressMode p_compress_mode, Image::UsedChannels p_channels,
	Image::CompressMode p_compress_format, Image::CompressProfile p_compress_profile,
	float p_lossy_quality, const Image::BasisUniversalPackerParams& p_basisu_params,
	Image::BPTCFormat p_bptc_format)
{
}

String ResourceImporterTexture::get_import_settings_string() const { return String(); }

#endif // defined(TOOLS_ENABLED)
#endif // TOOLS_ENABLED

#ifdef TOOLS_ENABLED
inline void register_android_exporter() {}
inline void register_ios_exporter() {}
inline void register_linuxbsd_exporter() {}
inline void register_macos_exporter() {}
inline void register_visionos_exporter() {}
inline void register_web_exporter() {}
inline void register_windows_exporter() {}
inline void register_android_exporter_types() {}
inline void register_ios_exporter_types() {}
inline void register_linuxbsd_exporter_types() {}
inline void register_macos_exporter_types() {}
inline void register_visionos_exporter_types() {}
inline void register_web_exporter_types() {}
inline void register_windows_exporter_types() {}
#define DEFINE_EDITOR_EXPORTERS_AND_TRANSLATIONS
#include "main/splash.gen.h"
#endif

#include "core/version_generated.gen.h"

#if defined(MODULE_LIGHTMAPPER_RD_ENABLED)
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

class RenderingDevice;
class RDShaderFile;

struct Lightmapper::RDState
{

	using MeshInstance = Pair<MeshData, Pair<int, Vector2i>>;

	struct Light
	{
		float position[3] = {};
		uint32_t type = LIGHT_TYPE_DIRECTIONAL;
		float direction[3] = {};
		float energy = 0.0;
		float color[3] = {};
		float size = 0.0;
		float range = 0.0;
		float attenuation = 0.0;
		float cos_spot_angle = 0.0;
		float inv_spot_attenuation = 0.0;
		float indirect_energy = 0.0;
		float shadow_blur = 0.0;
		uint32_t static_bake = 0;
		uint32_t pad = 0;
		float area_width[4] = {};
		float area_height[4] = {};
		float area_texture_rect[4] = {};

		bool operator<(const Light& p_light) const { return type < p_light.type; }
	};

	struct Vertex
	{
		float position[3] = {};
		float normal_z = 0.0;
		float uv[2] = {};
		float normal_xy[2] = {};

		bool operator==(const Vertex& p_vtx) const
		{
			return (position[0] == p_vtx.position[0]) && (position[1] == p_vtx.position[1]) &&
				   (position[2] == p_vtx.position[2]) && (uv[0] == p_vtx.uv[0]) &&
				   (uv[1] == p_vtx.uv[1]) && (normal_xy[0] == p_vtx.normal_xy[0]) &&
				   (normal_xy[1] == p_vtx.normal_xy[1]) && (normal_z == p_vtx.normal_z);
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(position[0]);
			h = hash_murmur3_one_float(position[1], h);
			h = hash_murmur3_one_float(position[2], h);
			h = hash_murmur3_one_float(uv[0], h);
			h = hash_murmur3_one_float(uv[1], h);
			h = hash_murmur3_one_float(normal_xy[0], h);
			h = hash_murmur3_one_float(normal_xy[1], h);
			h = hash_murmur3_one_float(normal_z, h);
			return hash_fmix32(h);
		}
	};

	struct Edge
	{
		Vector3 a;
		Vector3 b;
		Vector3 na;
		Vector3 nb;

		bool operator==(const Edge& p_seam) const
		{
			return a == p_seam.a && b == p_seam.b && na == p_seam.na && nb == p_seam.nb;
		}

		Edge() {}

		Edge(const Vector3& p_a, const Vector3& p_b, const Vector3& p_na, const Vector3& p_nb)
		{
			a = p_a;
			b = p_b;
			na = p_na;
			nb = p_nb;
		}

		_FORCE_INLINE_ uint32_t hash() const
		{
			uint32_t h = hash_murmur3_one_float(a.x);
			h = hash_murmur3_one_float(a.y, h);
			h = hash_murmur3_one_float(a.z, h);
			h = hash_murmur3_one_float(b.x, h);
			h = hash_murmur3_one_float(b.y, h);
			h = hash_murmur3_one_float(b.z, h);
			return h;
		}
	};

	using Probe = std::array<float, 4>;

	Vector<Probe> probe_positions;


	using EdgeUV2 = std::tuple<Vector2, Vector2, Vector2i, bool>;

	using Seam = Pair<Pair<Vector2i, Vector2i>, uint32_t>;


	struct Triangle
	{
		uint32_t indices[3] = {};
		uint32_t slice = 0;
		float min_bounds[3] = {};
		uint32_t cull_mode = 0;
		float max_bounds[3] = {};
		float pad1 = 0.0;

		bool operator<(const Triangle& p_triangle) const { return slice < p_triangle.slice; }
	};

	struct ClusterAABB
	{
		float min_bounds[3];
		float pad0 = 0.0f;
		float max_bounds[3];
		float pad1 = 0.0f;
	};

	Vector<MeshInstance> mesh_instances;

	Vector<Light> lights;

	int area_light_atlas_mipmap_count = 0;
	Vector2i area_light_atlas_size;
	PackedByteArray area_light_atlas_data;

	using TriangleSort = Pair<Pair<uint32_t, uint32_t>, AABB>;

	void _plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
		const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
		LocalVector<TriangleSort>& triangles, uint32_t p_grid_size);
	void _sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
		uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
		LocalVector<ClusterAABB>& p_cluster_aabb);



	struct PushConstant
	{
		uint32_t atlas_slice = 0;
		uint32_t ray_count = 0;
		uint32_t ray_from = 0;
		uint32_t ray_to = 0;
		uint32_t region_ofs[2] = {};
		uint32_t probe_count = 0;
		uint32_t denoiser_range = 0;
	};

	Vector<Ref<Image>> lightmap_textures;
	Vector<Ref<Image>> shadowmask_textures;
	Vector<Color> probe_values;



	BakeError _blit_meshes_into_atlas(int p_max_texture_size, int p_denoiser_range,
		Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images, AABB& bounds,
		Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size, int atlas_slices,
		AABB& bounds, int grid_size, uint32_t p_cluster_size, Vector<Probe>& probe_positions,
		GenerateProbes p_generate_probes, Vector<int>& slice_triangle_count,
		Vector<int>& slice_seam_count, RID& vertex_buffer, RID& triangle_buffer, RID& lights_buffer,
		RID& r_triangle_indices_buffer, RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer,
		RID& probe_positions_buffer, RID& grid_texture, RID& seams_buffer,
		BakeStepFunc p_step_function, void* p_bake_userdata);
	void _raster_geometry(RenderingDevice* rd, Size2i atlas_size, int atlas_slices, int grid_size,
		AABB bounds, float p_bias, Vector<int> slice_triangle_count, RID position_tex,
		RID unocclude_tex, RID normal_tex, RID raster_depth_buffer, RID rasterize_shader,
		RID raster_base_uniform);

	BakeError _dilate(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);
	BakeError _denoise(RenderingDevice* p_rd, Ref<RDShaderFile>& p_compute_shader,
		const RID& p_compute_base_uniform_set, PushConstant& p_push_constant,
		RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex, RID p_unocclude_tex,
		float p_denoiser_strength, int p_denoiser_range, const Size2i& p_atlas_size,
		int p_atlas_slices, bool p_bake_sh, BakeStepFunc p_step_function, void* p_bake_userdata);
	BakeError _pack_l1(RenderingDevice* rd, Ref<RDShaderFile>& compute_shader,
		RID& compute_base_uniform_set, PushConstant& push_constant, RID& source_light_tex,
		RID& dest_light_tex, const Size2i& atlas_size, int atlas_slices);

	Error _store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
		const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask);
	Ref<Image> _read_pfm(const String& p_name, bool p_shadowmask);
	BakeError _denoise_oidn(RenderingDevice* p_rd, RID p_source_light_tex, RID p_source_normal_tex,
		RID p_dest_light_tex, const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh,
		bool p_shadowmask, const String& p_exe);
};

#define DEFINE_RD_SHADERS_GEN
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

// uncomment this if you want to see textures from all the process saved
// #define DEBUG_TEXTURES

Ref<Lightmapper> Lightmapper::create()
{
	return Ref<Lightmapper>(memnew(Lightmapper));
}

Lightmapper::Lightmapper()
{
	rd_state = memnew(RDState);
}

Lightmapper::~Lightmapper()
{
	memdelete(rd_state);
	rd_state = nullptr;
}

void Lightmapper::add_mesh(const MeshData& p_mesh)
{
	ERR_FAIL_COND(std::get<4>(p_mesh).is_null() || std::get<4>(p_mesh)->is_empty());
	ERR_FAIL_COND(std::get<5>(p_mesh).is_null() || std::get<5>(p_mesh)->is_empty());
	ERR_FAIL_COND(std::get<4>(p_mesh)->get_width() != std::get<5>(p_mesh)->get_width());
	ERR_FAIL_COND(std::get<4>(p_mesh)->get_height() != std::get<5>(p_mesh)->get_height());
	ERR_FAIL_COND(std::get<0>(p_mesh).is_empty());
	RDState::MeshInstance mi;
	mi.first = p_mesh;
	rd_state->mesh_instances.push_back(mi);
}

void Lightmapper::add_directional_light(const String& p_name, bool p_static,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_angular_distance, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_DIRECTIONAL;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = Math::tan(Math::deg_to_rad(p_angular_distance));
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_omni_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Color& p_color, float p_energy, float p_indirect_energy, float p_range,
	float p_attenuation, float p_size, float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_OMNI;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_spot_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, float p_spot_angle, float p_spot_attenuation, float p_size,
	float p_shadow_blur)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_SPOT;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.cos_spot_angle = Math::cos(Math::deg_to_rad(p_spot_angle));
	l.inv_spot_attenuation = 1.0f / p_spot_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light(const String& p_name, bool p_static, const Vector3& p_position,
	const Vector3& p_direction, const Color& p_color, float p_energy, float p_indirect_energy,
	float p_range, float p_attenuation, const Vector3& p_area_width, const Vector3& p_area_height,
	float p_size, float p_shadow_blur, const Rect2& p_texture_rect, float p_max_mipmap)
{
	RDState::Light l;
	l.type = LIGHT_TYPE_AREA;
	l.position[0] = p_position.x;
	l.position[1] = p_position.y;
	l.position[2] = p_position.z;
	l.direction[0] = p_direction.x;
	l.direction[1] = p_direction.y;
	l.direction[2] = p_direction.z;
	l.area_width[0] = p_area_width.x;
	l.area_width[1] = p_area_width.y;
	l.area_width[2] = p_area_width.z;
	l.area_height[0] = p_area_height.x;
	l.area_height[1] = p_area_height.y;
	l.area_height[2] = p_area_height.z;
	l.range = p_range;
	l.attenuation = p_attenuation;
	l.color[0] = p_color.r;
	l.color[1] = p_color.g;
	l.color[2] = p_color.b;
	l.energy = p_energy;
	l.indirect_energy = p_indirect_energy;
	l.static_bake = p_static;
	l.size = p_size;
	l.shadow_blur = p_shadow_blur;

	if (Renderer::get_current_rendering_method() == "gl_compatibility") {
		l.area_texture_rect[0] = 0.0;
		l.area_texture_rect[1] = 0.0;
		l.area_texture_rect[2] = 0.0;
		l.area_texture_rect[3] = 0.0;
	}
	else {
		l.area_texture_rect[0] = p_texture_rect.position.x;
		l.area_texture_rect[1] = p_texture_rect.position.y;
		l.area_texture_rect[2] = p_texture_rect.size.x;
		l.area_texture_rect[3] = p_texture_rect.size.y;
	}
	l.cos_spot_angle = p_max_mipmap;
	rd_state->lights.push_back(l);

}

void Lightmapper::add_area_light_atlas(
	const Vector2i& p_size, int p_mipmap_count, const PackedByteArray& p_atlas_data)
{
	rd_state->area_light_atlas_mipmap_count = p_mipmap_count;
	rd_state->area_light_atlas_size = p_size;
	rd_state->area_light_atlas_data = p_atlas_data;
}

void Lightmapper::add_probe(const Vector3& p_position)
{
	rd_state->probe_positions.push_back({p_position.x, p_position.y, p_position.z, 0.0f});
}

void Lightmapper::RDState::_plot_triangle_into_triangle_index_list(int p_size, const Vector3i& p_ofs,
	const AABB& p_bounds, const Vector3 p_points[3], uint32_t p_triangle_index,
	LocalVector<TriangleSort>& p_triangles_sort, uint32_t p_grid_size)
{
	int half_size = p_size / 2;

	for (int i = 0; i < 8; i++) {
		AABB aabb = p_bounds;
		aabb.size *= 0.5;
		Vector3i n = p_ofs;

		if (i & 1) {
			aabb.position.x += aabb.size.x;
			n.x += half_size;
		}
		if (i & 2) {
			aabb.position.y += aabb.size.y;
			n.y += half_size;
		}
		if (i & 4) {
			aabb.position.z += aabb.size.z;
			n.z += half_size;
		}

		{
			Vector3 qsize = aabb.size * 0.5; // quarter size, for fast aabb test

			if (!Geometry3D::triangle_box_overlap(aabb.position + qsize, qsize, p_points)) {
				// does not fit in child, go on
				continue;
			}
		}

		if (half_size == 1) {
			// got to the end
			TriangleSort ts;
			ts.first.first = n.x + (n.y * p_grid_size) + (n.z * p_grid_size * p_grid_size);
			ts.first.second = p_triangle_index;
			ts.second.position = p_points[0];
			ts.second.size = Vector3();
			ts.second.expand_to(p_points[1]);
			ts.second.expand_to(p_points[2]);
			p_triangles_sort.push_back(ts);
		}
		else {
			_plot_triangle_into_triangle_index_list(
				half_size, n, aabb, p_points, p_triangle_index, p_triangles_sort, p_grid_size);
		}
	}
}

void Lightmapper::RDState::_sort_triangle_clusters(uint32_t p_cluster_size, uint32_t p_cluster_index,
	uint32_t p_index_start, uint32_t p_count, LocalVector<TriangleSort>& p_triangle_sort,
	LocalVector<ClusterAABB>& p_cluster_aabb)
{
	if (p_count == 0) {
		return;
	}

	// Compute AABB for all triangles in the range.
	AABB cluster_aabb = p_triangle_sort[p_index_start].second;
	for (uint32_t i = 1; i < p_count; i++) {
		cluster_aabb.merge_with(p_triangle_sort[p_index_start + i].second);
	}

	if (p_count > p_cluster_size) {
		int longest_axis_index = cluster_aabb.get_longest_axis_index();
		DEV_ASSERT(longest_axis_index >= 0 && longest_axis_index < 3 && "Invalid axis returned by AABB.");
		auto axis_cmp = [longest_axis_index](const TriangleSort& p_a, const TriangleSort& p_b) {
			return p_a.second.get_center()[longest_axis_index] < p_b.second.get_center()[longest_axis_index];
		};
		SortArray<TriangleSort, decltype(axis_cmp)> triangle_sorter{axis_cmp};
		triangle_sorter.sort(&p_triangle_sort[p_index_start], p_count);

		uint32_t left_cluster_count = Math::next_power_of_2(p_count / 2);
		left_cluster_count = MAX(left_cluster_count, p_cluster_size);
		left_cluster_count = MIN(left_cluster_count, p_count);
		_sort_triangle_clusters(p_cluster_size, p_cluster_index, p_index_start, left_cluster_count,
			p_triangle_sort, p_cluster_aabb);

		if (left_cluster_count < p_count) {
			uint32_t cluster_index_right = p_cluster_index + (left_cluster_count / p_cluster_size);
			_sort_triangle_clusters(p_cluster_size, cluster_index_right,
				p_index_start + left_cluster_count, p_count - left_cluster_count, p_triangle_sort,
				p_cluster_aabb);
		}
	}
	else {
		ClusterAABB& aabb = p_cluster_aabb[p_cluster_index];
		Vector3 aabb_end = cluster_aabb.get_end();
		aabb.min_bounds[0] = cluster_aabb.position.x;
		aabb.min_bounds[1] = cluster_aabb.position.y;
		aabb.min_bounds[2] = cluster_aabb.position.z;
		aabb.max_bounds[0] = aabb_end.x;
		aabb.max_bounds[1] = aabb_end.y;
		aabb.max_bounds[2] = aabb_end.z;
	}
}

Lightmapper::BakeError Lightmapper::RDState::_blit_meshes_into_atlas(int p_max_texture_size,
	int p_denoiser_range, Vector<Ref<Image>>& albedo_images, Vector<Ref<Image>>& emission_images,
	AABB& bounds, Size2i& atlas_size, int& atlas_slices, float p_supersampling_factor,
	BakeStepFunc p_step_function, void* p_bake_userdata)
{
	Vector<Size2i> sizes;

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		Size2i s = Size2i(std::get<4>(mi.first)->get_width(), std::get<4>(mi.first)->get_height());
		sizes.push_back(s);
		atlas_size =
			atlas_size.max(s + Size2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor);
	}

	int max = Math::nearest_power_of_2_templated(atlas_size.width);
	max = MAX(max, Math::nearest_power_of_2_templated(atlas_size.height));

	if (max > p_max_texture_size) {
		return BAKE_ERROR_TEXTURE_EXCEEDS_MAX_SIZE;
	}

	if (p_step_function) {
		if (p_step_function(0.1, RTR("Determining optimal atlas size"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	atlas_size = Size2i(max, max);

	Size2i best_atlas_size;
	int best_atlas_slices = 0;
	int best_atlas_memory = 0x7FFFFFFF;
	Vector<Vector3i> best_atlas_offsets;

	// Determine best texture array atlas size by bruteforce fitting.
	while (atlas_size.x <= p_max_texture_size && atlas_size.y <= p_max_texture_size) {
		Vector<Vector2i> source_sizes;
		Vector<int> source_indices;
		source_sizes.resize(sizes.size());
		source_indices.resize(sizes.size());
		for (int i = 0; i < source_indices.size(); i++) {
			// Add padding between lightmaps.
			// Scale the padding if the lightmap will be downsampled at the end of the baking
			// process Otherwise the padding would be insufficient.
			source_sizes.write[i] =
				sizes[i] + Vector2i(2, 2).maxi(p_denoiser_range) * p_supersampling_factor;
			source_indices.write[i] = i;
		}
		Vector<Vector3i> atlas_offsets;
		atlas_offsets.resize(source_sizes.size());

		// Ensure the sizes can all fit into a single atlas layer.
		// This should always happen, and this check is only in place to prevent an infinite loop.
		for (int i = 0; i < source_sizes.size(); i++) {
			if (source_sizes[i] > atlas_size) {
				return BAKE_ERROR_ATLAS_TOO_SMALL;
			}
		}

		int slices = 0;

		while (source_sizes.size() > 0) {
			Vector<Vector3i> offsets = Geometry2D::partial_pack_rects(source_sizes, atlas_size);
			Vector<int> new_indices;
			Vector<Vector2i> new_sources;
			for (int i = 0; i < offsets.size(); i++) {
				Vector3i ofs = offsets[i];
				int sidx = source_indices[i];
				if (ofs.z > 0) {
					// valid
					ofs.z = slices;
					atlas_offsets.write[sidx] =
						ofs + Vector3i(1, 1, 0); // Center lightmap in the reserved oversized region
				}
				else {
					new_indices.push_back(sidx);
					new_sources.push_back(source_sizes[i]);
				}
			}

			source_sizes = new_sources;
			source_indices = new_indices;
			slices++;
		}

		int mem_used = atlas_size.x * atlas_size.y * slices;
		if (mem_used < best_atlas_memory) {
			best_atlas_size = atlas_size;
			best_atlas_offsets = atlas_offsets;
			best_atlas_slices = slices;
			best_atlas_memory = mem_used;
		}

		if (atlas_size.width == atlas_size.height) {
			atlas_size.width *= 2;
		}
		else {
			atlas_size.height *= 2;
		}
	}
	atlas_size = best_atlas_size;
	atlas_slices = best_atlas_slices;

	// apply the offsets and slice to all images, and also blit albedo and emission
	albedo_images.resize(atlas_slices);
	emission_images.resize(atlas_slices);

	if (p_step_function) {
		if (p_step_function(0.2, RTR("Blitting albedo and emission"), p_bake_userdata, true)) {
			return BAKE_ERROR_USER_ABORTED;
		}
	}

	for (int i = 0; i < atlas_slices; i++) {
		Ref<Image> albedo =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBA8);
		albedo->set_as_black();
		albedo_images.write[i] = albedo;

		Ref<Image> emission =
			Image::create_empty(atlas_size.width, atlas_size.height, false, Image::FORMAT_RGBAH);
		emission->set_as_black();
		emission_images.write[i] = emission;
	}

	// assign uv positions

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		MeshInstance& mi = mesh_instances.write[m_i];
		mi.second.second.x = best_atlas_offsets[m_i].x;
		mi.second.second.y = best_atlas_offsets[m_i].y;
		mi.second.first = best_atlas_offsets[m_i].z;
		albedo_images.write[mi.second.first]->blit_rect(std::get<4>(mi.first),
			Rect2i(Vector2i(), std::get<4>(mi.first)->get_size()), mi.second.second);
		emission_images.write[mi.second.first]->blit_rect(std::get<5>(mi.first),
			Rect2(Vector2i(), std::get<5>(mi.first)->get_size()), mi.second.second);
	}

	return BAKE_OK;
}

void Lightmapper::RDState::_create_acceleration_structures(RenderingDevice* rd, Size2i atlas_size,
	int atlas_slices, AABB& bounds, int grid_size, uint32_t p_cluster_size,
	Vector<Probe>& p_probe_positions, GenerateProbes p_generate_probes,
	Vector<int>& slice_triangle_count, Vector<int>& slice_seam_count, RID& vertex_buffer,
	RID& triangle_buffer, RID& lights_buffer, RID& r_triangle_indices_buffer,
	RID& r_cluster_indices_buffer, RID& r_cluster_aabbs_buffer, RID& probe_positions_buffer,
	RID& grid_texture, RID& seams_buffer, BakeStepFunc p_step_function, void* p_bake_userdata)
{
	HashMap<Vertex, uint32_t> vertex_map;

	// fill triangles array and vertex array
	LocalVector<Triangle> triangles;
	LocalVector<Vertex> vertex_array;
	LocalVector<Seam> seams;

	slice_triangle_count.resize(atlas_slices);
	slice_seam_count.resize(atlas_slices);

	for (int i = 0; i < atlas_slices; i++) {
		slice_triangle_count.write[i] = 0;
		slice_seam_count.write[i] = 0;
	}

	bounds = AABB();

	for (int m_i = 0; m_i < mesh_instances.size(); m_i++) {
		if (p_step_function) {
			float p = float(m_i + 1) / MAX(1, mesh_instances.size()) * 0.1;
			p_step_function(0.3 + p,
				vformat(RTR("Plotting mesh into acceleration structure %d/%d"), m_i + 1,
					mesh_instances.size()),
				p_bake_userdata, false);
		}

		HashMap<Edge, EdgeUV2> edges;

		MeshInstance& mi = mesh_instances.write[m_i];

		Vector2 uv_scale =
			Vector2(std::get<4>(mi.first)->get_width(), std::get<4>(mi.first)->get_height()) /
			Vector2(atlas_size);
		Vector2 uv_offset = Vector2(mi.second.second) / Vector2(atlas_size);
		if (m_i == 0) {
			bounds.position = std::get<0>(mi.first)[0];
		}

		for (int i = 0; i < std::get<0>(mi.first).size(); i += 3) {
			Vector3 vtxs[3] = {std::get<0>(mi.first)[i + 0], std::get<0>(mi.first)[i + 1], std::get<0>(mi.first)[i + 2]};
			Vector2 uvs[3] = {std::get<1>(mi.first)[i + 0] * uv_scale + uv_offset,
				std::get<1>(mi.first)[i + 1] * uv_scale + uv_offset,
				std::get<1>(mi.first)[i + 2] * uv_scale + uv_offset};
			Vector3 normal[3] = {
				std::get<2>(mi.first)[i + 0], std::get<2>(mi.first)[i + 1], std::get<2>(mi.first)[i + 2]};

			AABB taabb;
			Triangle t;
			t.slice = mi.second.first;
			for (int k = 0; k < 3; k++) {
				bounds.expand_to(vtxs[k]);

				Vertex v;
				v.position[0] = vtxs[k].x;
				v.position[1] = vtxs[k].y;
				v.position[2] = vtxs[k].z;
				v.uv[0] = uvs[k].x;
				v.uv[1] = uvs[k].y;
				v.normal_xy[0] = normal[k].x;
				v.normal_xy[1] = normal[k].y;
				v.normal_z = normal[k].z;

				uint32_t* indexptr = vertex_map.getptr(v);

				if (indexptr) {
					t.indices[k] = *indexptr;
				}
				else {
					uint32_t new_index = vertex_map.size();
					t.indices[k] = new_index;
					vertex_map[v] = new_index;
					vertex_array.push_back(v);
				}

				if (k == 0) {
					taabb.position = vtxs[k];
				}
				else {
					taabb.expand_to(vtxs[k]);
				}
			}

			// compute seams that will need to be blended later
			for (int k = 0; k < 3; k++) {
				int n = (k + 1) % 3;

				Edge edge(vtxs[k], vtxs[n], normal[k], normal[n]);
				Vector2i edge_indices(t.indices[k], t.indices[n]);
				EdgeUV2 uv2(uvs[k], uvs[n], edge_indices, false);

				if (edge.b == edge.a) {
					continue; // degenerate, somehow
				}
				if (edge.b < edge.a) {
					SWAP(edge.a, edge.b);
					SWAP(edge.na, edge.nb);
					SWAP(std::get<0>(uv2), std::get<1>(uv2));
					SWAP(std::get<2>(uv2).x, std::get<2>(uv2).y);
					SWAP(edge_indices.x, edge_indices.y);
				}

				EdgeUV2* euv2 = edges.getptr(edge);
				if (!euv2) {
					edges[edge] = uv2;
				}
				else {
					if (std::get<0>(*euv2) == std::get<0>(uv2) && std::get<1>(*euv2) == std::get<1>(uv2)) {
						continue; // seam shared UV space, no need to blend
					}
					if (std::get<3>(*euv2)) {
						continue; // bad geometry
					}

					Seam seam = {{edge_indices, std::get<2>(*euv2)}, uint32_t(mi.second.first)};
					seams.push_back(seam);
					slice_seam_count.write[mi.second.first]++;
					std::get<3>(*euv2) = true;
				}
			}

			t.min_bounds[0] = taabb.position.x;
			t.min_bounds[1] = taabb.position.y;
			t.min_bounds[2] = taabb.position.z;
			t.max_bounds[0] = taabb.position.x + MAX(taabb.size.x, 0.0001);
			t.max_bounds[1] = taabb.position.y + MAX(taabb.size.y, 0.0001);
			t.max_bounds[2] = taabb.position.z + MAX(taabb.size.z, 0.0001);

			t.cull_mode = RSE::CULL_MODE_BACK;

			RID material = std::get<3>(mi.first)[i];
			if (material.is_valid()) {
				t.cull_mode = RendererRD::MaterialStorage::material_get_cull_mode(material);
			}
			t.pad1 = 0; // make valgrind not complain
			triangles.push_back(t);
			slice_triangle_count.write[t.slice]++;
		}
	}

	// also consider probe positions for bounds
	for (int i = 0; i < p_probe_positions.size(); i++) {
		Vector3 pp(p_probe_positions[i][0], p_probe_positions[i][1],
			p_probe_positions[i][2]);
		bounds.expand_to(pp);
	}
	bounds.grow_by(0.1); // grow a bit to avoid numerical error

	triangles.sort(); // sort by slice
	{ auto seam_cmp = [](const Seam& x, const Seam& y) { return x.second < y.second; }; SortArray<Seam, decltype(seam_cmp)>{seam_cmp}.sort(seams.ptr(), seams.size()); }

	if (p_step_function) {
		p_step_function(0.4, RTR("Optimizing acceleration structure"), p_bake_userdata, true);
	}

	// fill list of triangles in grid
	LocalVector<TriangleSort> triangle_sort;
	for (uint32_t i = 0; i < triangles.size(); i++) {
		const Triangle& t = triangles[i];
		Vector3 face[3] = {
			Vector3(vertex_array[t.indices[0]].position[0], vertex_array[t.indices[0]].position[1],
				vertex_array[t.indices[0]].position[2]),
			Vector3(vertex_array[t.indices[1]].position[0], vertex_array[t.indices[1]].position[1],
				vertex_array[t.indices[1]].position[2]),
			Vector3(vertex_array[t.indices[2]].position[0], vertex_array[t.indices[2]].position[1],
				vertex_array[t.indices[2]].position[2])};
		_plot_triangle_into_triangle_index_list(
			grid_size, Vector3i(), bounds, face, i, triangle_sort, grid_size);
	}
	// sort it
	auto cell_cmp = [](const TriangleSort& p_a, const TriangleSort& p_b) { return p_a.first.first < p_b.first.first; };
	SortArray<TriangleSort, decltype(cell_cmp)>{cell_cmp}.sort(triangle_sort.ptr(), triangle_sort.size());

	LocalVector<uint32_t> cluster_indices;
	LocalVector<ClusterAABB> cluster_aabbs;
	Vector<uint32_t> triangle_indices;
	triangle_indices.resize(triangle_sort.size());
	Vector<uint32_t> grid_indices;
	grid_indices.resize(grid_size * grid_size * grid_size * 2);
	memset(grid_indices.ptrw(), 0, grid_indices.size() * sizeof(uint32_t));

	{
		// Fill grid with cell indices.
		uint32_t last_cell = 0xFFFFFFFF;
		uint32_t* giw = grid_indices.ptrw();
		uint32_t cluster_count = 0;
		uint32_t solid_cell_count = 0;
		for (uint32_t i = 0; i < triangle_sort.size(); i++) {
			uint32_t cell = triangle_sort[i].first.first;
			if (cell != last_cell) {
				giw[cell * 2 + 1] = solid_cell_count;
				solid_cell_count++;
			}

			if ((giw[cell * 2] % p_cluster_size) == 0) {
				// Add an extra cluster every time the triangle counter reaches a multiple of the
				// cluster size.
				cluster_count++;
			}

			giw[cell * 2]++;
			last_cell = cell;
		}

		// Build fixed-size triangle clusters for all the cells to speed up the traversal. A cell
		// can hold multiple clusters that each contain a fixed amount of triangles and an AABB. The
		// tracer will check against the AABBs first to know whether it needs to visit the cell's
		// triangles.
		//
		// The building algorithm will divide the triangles recursively contained inside each cell,
		// sorting by the longest axis of the AABB on each step.
		//
		// - If the amount of triangles is less or equal to the cluster size, the AABB will be
		// stored and the algorithm stops.
		//
		// - The division by two is increased to the next power of two of half the amount of
		// triangles (with cluster size as the minimum value) to
		//   ensure the first half always fills the cluster.

		cluster_indices.resize(solid_cell_count * 2);
		cluster_aabbs.resize(cluster_count);

		uint32_t i = 0;
		uint32_t cluster_index = 0;
		uint32_t solid_cell_index = 0;
		uint32_t* tiw = triangle_indices.ptrw();
		while (i < triangle_sort.size()) {
			cluster_indices[solid_cell_index * 2] = cluster_index;
			cluster_indices[solid_cell_index * 2 + 1] = i;

			uint32_t cell = triangle_sort[i].first.first;
			uint32_t triangle_count = giw[cell * 2];
			uint32_t cell_cluster_count = (triangle_count + p_cluster_size - 1) / p_cluster_size;
			_sort_triangle_clusters(
				p_cluster_size, cluster_index, i, triangle_count, triangle_sort, cluster_aabbs);

			for (uint32_t j = 0; j < triangle_count; j++) {
				tiw[i + j] = triangle_sort[i + j].first.second;
			}

			i += triangle_count;
			cluster_index += cell_cluster_count;
			solid_cell_index++;
		}
	}
#if 0
	for (int i = 0; i < grid_size; i++) {
		for (int j = 0; j < grid_size; j++) {
			for (int k = 0; k < grid_size; k++) {
				uint32_t index = i * (grid_size * grid_size) + j * grid_size + k;
				grid_indices.write[index * 2] = float(i) / grid_size * 255;
				grid_indices.write[index * 2 + 1] = float(j) / grid_size * 255;
			}
		}
	}
#endif

#if 0
	for (int i = 0; i < grid_size; i++) {
		Vector<uint8_t> grid_usage;
		grid_usage.resize(grid_size * grid_size);
		for (int j = 0; j < grid_usage.size(); j++) {
			uint32_t ofs = i * grid_size * grid_size + j;
			uint32_t count = grid_indices[ofs * 2];
			grid_usage.write[j] = count > 0 ? 255 : 0;
		}

		Ref<Image> img = Image::create_from_data(grid_size, grid_size, false, Image::FORMAT_L8, grid_usage);
		img->save_png("res://grid_layer_" + itos(1000 + i).substr(1, 3) + ".png");
	}
#endif

	/*****************************/
	/*** CREATE GPU STRUCTURES ***/
	/*****************************/

	lights.sort();

	Vector<Vector2i> seam_buffer_vec;
	seam_buffer_vec.resize(seams.size() * 2);
	for (uint32_t i = 0; i < seams.size(); i++) {
		seam_buffer_vec.write[i * 2 + 0] = seams[i].first.first;
		seam_buffer_vec.write[i * 2 + 1] = seams[i].first.second;
	}

	{ // buffers
		vertex_buffer = rd->storage_buffer_create(
			vertex_array.size() * sizeof(Vertex), vertex_array.span().reinterpret<uint8_t>());

		triangle_buffer = rd->storage_buffer_create(
			triangles.size() * sizeof(Triangle), triangles.span().reinterpret<uint8_t>());

		r_triangle_indices_buffer =
			rd->storage_buffer_create(triangle_indices.size() * sizeof(uint32_t),
				triangle_indices.span().reinterpret<uint8_t>());

		r_cluster_indices_buffer =
			rd->storage_buffer_create(cluster_indices.size() * sizeof(uint32_t),
				cluster_indices.span().reinterpret<uint8_t>());

		r_cluster_aabbs_buffer =
			rd->storage_buffer_create(cluster_aabbs.size() * sizeof(ClusterAABB),
				cluster_aabbs.span().reinterpret<uint8_t>());

		// Even when there are no lights, the buffer must exist.
		static const Light empty_lights[1];
		Span<uint8_t> lb =
			(lights.is_empty() ? Span(empty_lights) : lights.span()).reinterpret<uint8_t>();
		lights_buffer = rd->storage_buffer_create(lb.size(), lb);

		// Even when there are no seams, the buffer must exist.
		static const Vector2i empty_seams[2] = {};
		Span<uint8_t> sb = (seam_buffer_vec.is_empty() ? Span(empty_seams) : seam_buffer_vec.span())
							   .reinterpret<uint8_t>();
		seams_buffer = rd->storage_buffer_create(sb.size(), sb);

		// Even when there are no probes, the buffer must exist.
		static const Probe empty_probes[1] = {};
		Span<uint8_t> pb =
			(p_probe_positions.is_empty() ? Span(empty_probes) : p_probe_positions.span())
				.reinterpret<uint8_t>();
		probe_positions_buffer = rd->storage_buffer_create(pb.size(), pb);
	}

	{ // grid

		RDC::TextureFormat tf;
		tf.width = grid_size;
		tf.height = grid_size;
		tf.depth = grid_size;
		tf.texture_type = RDC::TEXTURE_TYPE_3D;
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

		Vector<Vector<uint8_t>> texdata;
		texdata.resize(1);
		// grid and indices
		tf.format = RDC::DATA_FORMAT_R32G32_UINT;
		texdata.write[0] = grid_indices.to_byte_array();
		grid_texture = rd->texture_create(tf, RDD::TextureView(), texdata);
	}
}

static Vector<RD::Uniform> dilate_or_denoise_common_uniforms(
	RID& p_source_light_tex, RID& p_dest_light_tex)
{
	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 0;
		u.append_id(p_dest_light_tex);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 1;
		u.append_id(p_source_light_tex);
		uniforms.push_back(u);
	}

	return uniforms;
}

Error Lightmapper::RDState::_store_pfm(RenderingDevice* p_rd, RID p_atlas_tex, int p_index,
	const Size2i& p_atlas_size, const String& p_name, bool p_shadowmask)
{
	Vector<uint8_t> data = p_rd->texture_get_data(p_atlas_tex, p_index);
	Ref<Image> img = Image::create_from_data(p_atlas_size.width, p_atlas_size.height, false,
		p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH, data);
	img->convert(Image::FORMAT_RGBF);
	Vector<uint8_t> data_float = img->get_data();

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save PFN at path: '%s'.", p_name));
	file->store_line("PF");
	file->store_line(vformat("%d %d", img->get_width(), img->get_height()));
	file->store_line("-1.0");
	file->store_buffer(data_float);
	file->close();

	return OK;
}

Ref<Image> Lightmapper::RDState::_read_pfm(const String& p_name, bool p_shadowmask)
{
	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(p_name, FileAccess::READ, &err);
	ERR_FAIL_COND_V_MSG(err, Ref<Image>(), vformat("Can't load PFM at path: '%s'.", p_name));
	ERR_FAIL_COND_V(file->get_line() != "PF", Ref<Image>());

	Vector<String> new_size = file->get_line().split(" ");
	ERR_FAIL_COND_V(new_size.size() != 2, Ref<Image>());
	int new_width = new_size[0].to_int();
	int new_height = new_size[1].to_int();

	float endian = file->get_line().to_float();
	Vector<uint8_t> new_data = file->get_buffer(file->get_length() - file->get_position());
	file->close();

	if (unlikely(endian > 0.0)) {
		uint32_t count = new_data.size() / 4;
		uint16_t* dst = (uint16_t*)new_data.ptrw();
		for (uint32_t j = 0; j < count; j++) {
			dst[j * 4] = BSWAP32(dst[j * 4]);
		}
	}
	Ref<Image> img =
		Image::create_from_data(new_width, new_height, false, Image::FORMAT_RGBF, new_data);
	img->convert(p_shadowmask ? Image::FORMAT_RGBA8 : Image::FORMAT_RGBAH);
	return img;
}

Lightmapper::BakeError Lightmapper::RDState::_denoise_oidn(RenderingDevice* p_rd,
	RID p_source_light_tex, RID p_source_normal_tex, RID p_dest_light_tex,
	const Size2i& p_atlas_size, int p_atlas_slices, bool p_bake_sh, bool p_shadowmask,
	const String& p_exe)
{
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);

	for (int i = 0; i < p_atlas_slices; i++) {
		String fname_norm_in =
			EditorPaths::get_cache_dir().path_join(vformat("temp_norm_%d.pfm", i));
		_store_pfm(p_rd, p_source_normal_tex, i, p_atlas_size, fname_norm_in, false);

		for (int j = 0; j < (p_bake_sh ? 4 : 1); j++) {
			int index = i * (p_bake_sh ? 4 : 1) + j;
			String fname_light_in = EditorPaths::get_cache_dir().path_join(
				vformat("temp_light_%d.pfm", index));
			String fname_out = EditorPaths::get_cache_dir().path_join(
				vformat("temp_denoised_%d.pfm", index));

			_store_pfm(p_rd, p_source_light_tex, index, p_atlas_size, fname_light_in, p_shadowmask);

			List<String> args;
			args.push_back("--device");
			args.push_back("default");

			args.push_back("--filter");
			args.push_back("RTLightmap");

			args.push_back(p_shadowmask ? "--ldr" : "--hdr");
			args.push_back(fname_light_in);

			args.push_back("--nrm");
			args.push_back(fname_norm_in);

			args.push_back("--output");
			args.push_back(fname_out);

			String str;
			int exitcode = 0;

			Error err = OS::execute(p_exe, args, &str, &exitcode, true);

			da->remove(fname_light_in);

			if (err != OK || exitcode != 0) {
				da->remove(fname_out);
				print_verbose(str);
				ERR_FAIL_V_MSG(BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES,
					vformat("OIDN denoiser failed, return code: %d", exitcode));
			}

			Ref<Image> img = _read_pfm(fname_out, p_shadowmask);
			da->remove(fname_out);

			ERR_FAIL_COND_V(img.is_null(), BAKE_ERROR_LIGHTMAP_CANT_PRE_BAKE_MESHES);

			Vector<uint8_t> old_data = p_rd->texture_get_data(p_source_light_tex, index);
			Vector<uint8_t> new_data = img->get_data();
			img.unref(); // Avoid copy on write.

			uint32_t count = old_data.size() / 2;
			const uint16_t* src = (const uint16_t*)old_data.ptr();
			uint16_t* dst = (uint16_t*)new_data.ptrw();
			for (uint32_t k = 0; k < count; k += 4) {
				dst[k + 3] = src[k + 3];
			}

			p_rd->texture_update(p_dest_light_tex, index, new_data);
		}
		da->remove(fname_norm_in);
	}
	return BAKE_OK;
}

int Lightmapper::get_bake_texture_count() const { return rd_state->lightmap_textures.size(); }

Ref<Image> Lightmapper::get_bake_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->lightmap_textures.size(), Ref<Image>());
	return rd_state->lightmap_textures[p_index];
}

int Lightmapper::get_shadowmask_texture_count() const
{
	return rd_state->shadowmask_textures.size();
}

Ref<Image> Lightmapper::get_shadowmask_texture(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, rd_state->shadowmask_textures.size(), Ref<Image>());
	return rd_state->shadowmask_textures[p_index];
}

int Lightmapper::get_bake_mesh_count() const { return rd_state->mesh_instances.size(); }

Rect2 Lightmapper::get_bake_mesh_uv_scale(int p_index) const
{
	ERR_FAIL_COND_V(rd_state->lightmap_textures.is_empty(), Rect2());
	Rect2 uv_ofs;
	Vector2 atlas_size = Vector2(
		rd_state->lightmap_textures[0]->get_width(), rd_state->lightmap_textures[0]->get_height());
	uv_ofs.position = Vector2(rd_state->mesh_instances[p_index].second.second) / atlas_size;
	uv_ofs.size = Vector2(std::get<4>(rd_state->mesh_instances[p_index].first)->get_width(),
					  std::get<4>(rd_state->mesh_instances[p_index].first)->get_height()) /
				  atlas_size;
	return uv_ofs;
}

int Lightmapper::get_bake_probe_count() const { return rd_state->probe_positions.size(); }

Vector<Color> Lightmapper::get_bake_probe_sh(int p_probe) const
{
	ERR_FAIL_INDEX_V(p_probe, rd_state->probe_positions.size(), Vector<Color>());
	Vector<Color> ret;
	ret.resize(9);
	memcpy(ret.ptrw(), &rd_state->probe_values[p_probe * 9], sizeof(Color) * 9);
	return ret;
}

Lightmapper::BakeError Lightmapper::bake(Lightmapper::BakeQuality p_quality, bool p_use_denoiser,
	float p_denoiser_strength, int p_denoiser_range, int p_bounces, float p_bounce_indirect_energy,
	float p_bias, int p_max_texture_size, bool p_bake_sh, bool p_texture_based,
	bool p_generate_atlas, Lightmapper::GenerateProbes p_generate_probes,
	const Ref<Image>& p_environment_panorama, const Basis& p_environment_transform,
	BakeStepFunc p_step_function, void* p_step_userdata, float p_exposure_normalization,
	float p_supersampling_factor)
{
	return Lightmapper::BAKE_OK;
}

int Lightmapper::get_bake_mesh_texture_slice(int p_slice) const { return 0; }

Vector3 Lightmapper::get_bake_probe_point(int p_probe) const { return Vector3(); }

void uninitialize_lightmapper_rd_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void initialize_lightmapper_rd_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_LIGHTMAPPER_RD_ENABLED)

#if defined(MODULE_XATLAS_UNWRAP_ENABLED)
#include "servers/display/display_server.h"

#include <xatlas.h>

#include <cstring>

extern bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y);

bool xatlas_mesh_lightmap_unwrap_callback(float p_texel_size, const float *p_vertices, const float *p_normals, int p_vertex_count, const int *p_indices, int p_index_count, const uint8_t *p_cache_data, bool *r_use_cache, uint8_t **r_mesh_cache, int *r_mesh_cache_size, float **r_uv, int **r_vertex, int *r_vertex_count, int **r_index, int *r_index_count, int *r_size_hint_x, int *r_size_hint_y) {
	CryptoCore::HashContext ctx = CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5);
	CryptoCore::hash_ctx_start(ctx);

	CryptoCore::hash_ctx_update(ctx, (unsigned char *)&p_texel_size, sizeof(float));
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_indices, sizeof(int) * p_index_count);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_vertices, sizeof(float) * p_vertex_count * 3);
	CryptoCore::hash_ctx_update(ctx, (unsigned char *)p_normals, sizeof(float) * p_vertex_count * 3);

	unsigned char hash[16];
	CryptoCore::hash_ctx_finish(ctx, hash);
	CryptoCore::hash_ctx_free(ctx);

	bool cached = false;
	unsigned int cache_idx = 0;

	*r_mesh_cache = nullptr;
	*r_mesh_cache_size = 0;

	if (p_cache_data) {
		//Check if hash is in cache data
		int *cache_data = (int *)p_cache_data;
		int n_entries = cache_data[0];
		unsigned int read_idx = 1;
		for (int i = 0; i < n_entries; ++i) {
			if (memcmp(&cache_data[read_idx], hash, 16) == 0) {
				cached = true;
				cache_idx = read_idx;
				break;
			}

			read_idx += 4; // hash
			read_idx += 2; // size hint

			int vertex_count = cache_data[read_idx];
			read_idx += 1; // vertex count
			read_idx += vertex_count; // vertex
			read_idx += vertex_count * 2; // uvs

			int index_count = cache_data[read_idx];
			read_idx += 1; // index count
			read_idx += index_count; // indices
		}
	}

	if (cached) {
		int *cache_data = (int *)p_cache_data;

		cache_idx += 4;

		// Load size
		*r_size_hint_x = cache_data[cache_idx];
		*r_size_hint_y = cache_data[cache_idx + 1];
		cache_idx += 2;

		// Load vertices
		*r_vertex_count = cache_data[cache_idx];
		cache_idx++;
		*r_vertex = &cache_data[cache_idx];
		cache_idx += *r_vertex_count;

		// Load UVs
		*r_uv = (float *)&cache_data[cache_idx];
		cache_idx += *r_vertex_count * 2;

		// Load indices
		*r_index_count = cache_data[cache_idx];
		cache_idx++;
		*r_index = &cache_data[cache_idx];
	} else {
		// set up input mesh
		xatlas::MeshDecl input_mesh;
		input_mesh.indexData = p_indices;
		input_mesh.indexCount = p_index_count;
		input_mesh.indexFormat = xatlas::IndexFormat::UInt32;

		input_mesh.vertexCount = p_vertex_count;
		input_mesh.vertexPositionData = p_vertices;
		input_mesh.vertexPositionStride = sizeof(float) * 3;
		input_mesh.vertexNormalData = p_normals;
		input_mesh.vertexNormalStride = sizeof(uint32_t) * 3;
		input_mesh.vertexUvData = nullptr;
		input_mesh.vertexUvStride = 0;

		xatlas::ChartOptions chart_options;
		chart_options.fixWinding = true;

		ERR_FAIL_COND_V_MSG(p_texel_size <= 0.0f, false, "Texel size must be greater than 0.");

		xatlas::PackOptions pack_options;
		pack_options.padding = 1;
		pack_options.maxChartSize = 4094; // Lightmap atlassing needs 2 for padding between meshes, so 4096-2
		pack_options.blockAlign = true;
		pack_options.texelsPerUnit = 1.0 / p_texel_size;

		xatlas::Atlas *atlas = xatlas::Create();

		xatlas::AddMeshError err = xatlas::AddMesh(atlas, input_mesh, 1);
		ERR_FAIL_COND_V_MSG(err != xatlas::AddMeshError::Success, false, xatlas::StringForEnum(err));

		xatlas::Generate(atlas, chart_options, pack_options);

		*r_size_hint_x = atlas->width;
		*r_size_hint_y = atlas->height;

		float w = *r_size_hint_x;
		float h = *r_size_hint_y;

		if (w == 0 || h == 0) {
			xatlas::Destroy(atlas);
			return false; //could not bake because there is no area
		}

		const xatlas::Mesh &output = atlas->meshes[0];

		*r_vertex = (int *)memalloc(sizeof(int) * output.vertexCount);
		ERR_FAIL_NULL_V_MSG(*r_vertex, false, "Out of memory.");
		*r_uv = (float *)memalloc(sizeof(float) * output.vertexCount * 2);
		ERR_FAIL_NULL_V_MSG(*r_uv, false, "Out of memory.");
		*r_index = (int *)memalloc(sizeof(int) * output.indexCount);
		ERR_FAIL_NULL_V_MSG(*r_index, false, "Out of memory.");

		float max_x = 0;
		float max_y = 0;
		for (uint32_t i = 0; i < output.vertexCount; i++) {
			(*r_vertex)[i] = output.vertexArray[i].xref;
			(*r_uv)[i * 2 + 0] = output.vertexArray[i].uv[0] / w;
			(*r_uv)[i * 2 + 1] = output.vertexArray[i].uv[1] / h;
			max_x = MAX(max_x, output.vertexArray[i].uv[0]);
			max_y = MAX(max_y, output.vertexArray[i].uv[1]);
		}

		*r_vertex_count = output.vertexCount;

		for (uint32_t i = 0; i < output.indexCount; i++) {
			(*r_index)[i] = output.indexArray[i];
		}

		*r_index_count = output.indexCount;

		xatlas::Destroy(atlas);
	}

	if (*r_use_cache) {
		// Build cache data for current mesh

		unsigned int new_cache_size = 4 + 2 + 1 + *r_vertex_count + (*r_vertex_count * 2) + 1 + *r_index_count; // hash + size hint + vertex_count + vertices + uvs + index_count + indices
		new_cache_size *= sizeof(int);
		int *new_cache_data = (int *)memalloc(new_cache_size);
		unsigned int new_cache_idx = 0;

		// hash
		memcpy(&new_cache_data[new_cache_idx], hash, 16);
		new_cache_idx += 4;

		// size hint
		new_cache_data[new_cache_idx] = *r_size_hint_x;
		new_cache_data[new_cache_idx + 1] = *r_size_hint_y;
		new_cache_idx += 2;

		// vertex count
		new_cache_data[new_cache_idx] = *r_vertex_count;
		new_cache_idx++;

		// vertices
		memcpy(&new_cache_data[new_cache_idx], *r_vertex, sizeof(int) * (*r_vertex_count));
		new_cache_idx += *r_vertex_count;

		// uvs
		memcpy(&new_cache_data[new_cache_idx], *r_uv, sizeof(float) * (*r_vertex_count) * 2);
		new_cache_idx += *r_vertex_count * 2;

		// index count
		new_cache_data[new_cache_idx] = *r_index_count;
		new_cache_idx++;

		// indices
		memcpy(&new_cache_data[new_cache_idx], *r_index, sizeof(int) * (*r_index_count));

		// Return cache data to the caller
		*r_mesh_cache = (uint8_t *)new_cache_data;
		*r_mesh_cache_size = new_cache_size;
	}

	*r_use_cache = cached; // Return whether cache was used.

	return true;
}

void initialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	array_mesh_lightmap_unwrap_callback = xatlas_mesh_lightmap_unwrap_callback;
}

void uninitialize_xatlas_unwrap_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_XATLAS_UNWRAP_ENABLED)

#if defined(MODULE_BETSY_ENABLED)
#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
static unsigned char stb__OMatch5[256][2] = {
	{ 0, 0 },
	{ 0, 0 },
	{ 0, 1 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 0 },
	{ 0, 4 },
	{ 2, 1 },
	{ 2, 1 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 1, 5 },
	{ 3, 2 },
	{ 3, 2 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 4, 1 },
	{ 4, 2 },
	{ 4, 2 },
	{ 4, 2 },
	{ 3, 5 },
	{ 5, 1 },
	{ 5, 1 },
	{ 5, 2 },
	{ 4, 4 },
	{ 5, 3 },
	{ 5, 3 },
	{ 5, 3 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 2 },
	{ 6, 3 },
	{ 5, 5 },
	{ 6, 4 },
	{ 6, 4 },
	{ 4, 8 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 3 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 4 },
	{ 7, 5 },
	{ 5, 9 },
	{ 7, 6 },
	{ 7, 6 },
	{ 8, 4 },
	{ 8, 4 },
	{ 8, 5 },
	{ 8, 5 },
	{ 8, 6 },
	{ 8, 6 },
	{ 8, 6 },
	{ 7, 9 },
	{ 9, 5 },
	{ 9, 5 },
	{ 9, 6 },
	{ 8, 8 },
	{ 9, 7 },
	{ 9, 7 },
	{ 9, 7 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 6 },
	{ 10, 7 },
	{ 9, 9 },
	{ 10, 8 },
	{ 10, 8 },
	{ 8, 12 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 7 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 8 },
	{ 11, 9 },
	{ 9, 13 },
	{ 11, 10 },
	{ 11, 10 },
	{ 12, 8 },
	{ 12, 8 },
	{ 12, 9 },
	{ 12, 9 },
	{ 12, 10 },
	{ 12, 10 },
	{ 12, 10 },
	{ 11, 13 },
	{ 13, 9 },
	{ 13, 9 },
	{ 13, 10 },
	{ 12, 12 },
	{ 13, 11 },
	{ 13, 11 },
	{ 13, 11 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 10 },
	{ 14, 11 },
	{ 13, 13 },
	{ 14, 12 },
	{ 14, 12 },
	{ 12, 16 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 11 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 12 },
	{ 15, 13 },
	{ 13, 17 },
	{ 15, 14 },
	{ 15, 14 },
	{ 16, 12 },
	{ 16, 12 },
	{ 16, 13 },
	{ 16, 13 },
	{ 16, 14 },
	{ 16, 14 },
	{ 16, 14 },
	{ 15, 17 },
	{ 17, 13 },
	{ 17, 13 },
	{ 17, 14 },
	{ 16, 16 },
	{ 17, 15 },
	{ 17, 15 },
	{ 17, 15 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 14 },
	{ 18, 15 },
	{ 17, 17 },
	{ 18, 16 },
	{ 18, 16 },
	{ 16, 20 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 15 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 16 },
	{ 19, 17 },
	{ 17, 21 },
	{ 19, 18 },
	{ 19, 18 },
	{ 20, 16 },
	{ 20, 16 },
	{ 20, 17 },
	{ 20, 17 },
	{ 20, 18 },
	{ 20, 18 },
	{ 20, 18 },
	{ 19, 21 },
	{ 21, 17 },
	{ 21, 17 },
	{ 21, 18 },
	{ 20, 20 },
	{ 21, 19 },
	{ 21, 19 },
	{ 21, 19 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 18 },
	{ 22, 19 },
	{ 21, 21 },
	{ 22, 20 },
	{ 22, 20 },
	{ 20, 24 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 19 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 20 },
	{ 23, 21 },
	{ 21, 25 },
	{ 23, 22 },
	{ 23, 22 },
	{ 24, 20 },
	{ 24, 20 },
	{ 24, 21 },
	{ 24, 21 },
	{ 24, 22 },
	{ 24, 22 },
	{ 24, 22 },
	{ 23, 25 },
	{ 25, 21 },
	{ 25, 21 },
	{ 25, 22 },
	{ 24, 24 },
	{ 25, 23 },
	{ 25, 23 },
	{ 25, 23 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 22 },
	{ 26, 23 },
	{ 25, 25 },
	{ 26, 24 },
	{ 26, 24 },
	{ 24, 28 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 23 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 24 },
	{ 27, 25 },
	{ 25, 29 },
	{ 27, 26 },
	{ 27, 26 },
	{ 28, 24 },
	{ 28, 24 },
	{ 28, 25 },
	{ 28, 25 },
	{ 28, 26 },
	{ 28, 26 },
	{ 28, 26 },
	{ 27, 29 },
	{ 29, 25 },
	{ 29, 25 },
	{ 29, 26 },
	{ 28, 28 },
	{ 29, 27 },
	{ 29, 27 },
	{ 29, 27 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 26 },
	{ 30, 27 },
	{ 29, 29 },
	{ 30, 28 },
	{ 30, 28 },
	{ 30, 28 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 27 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 28 },
	{ 31, 29 },
	{ 31, 29 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 30 },
	{ 31, 31 },
	{ 31, 31 },
};

static unsigned char stb__OMatch6[256][2] = {
	{ 0, 0 },
	{ 0, 1 },
	{ 1, 0 },
	{ 1, 0 },
	{ 1, 1 },
	{ 2, 0 },
	{ 2, 1 },
	{ 3, 0 },
	{ 3, 0 },
	{ 3, 1 },
	{ 4, 0 },
	{ 4, 0 },
	{ 4, 1 },
	{ 5, 0 },
	{ 5, 1 },
	{ 6, 0 },
	{ 6, 0 },
	{ 6, 1 },
	{ 7, 0 },
	{ 7, 0 },
	{ 7, 1 },
	{ 8, 0 },
	{ 8, 1 },
	{ 8, 1 },
	{ 8, 2 },
	{ 9, 1 },
	{ 9, 2 },
	{ 9, 2 },
	{ 9, 3 },
	{ 10, 2 },
	{ 10, 3 },
	{ 10, 3 },
	{ 10, 4 },
	{ 11, 3 },
	{ 11, 4 },
	{ 11, 4 },
	{ 11, 5 },
	{ 12, 4 },
	{ 12, 5 },
	{ 12, 5 },
	{ 12, 6 },
	{ 13, 5 },
	{ 13, 6 },
	{ 8, 16 },
	{ 13, 7 },
	{ 14, 6 },
	{ 14, 7 },
	{ 9, 17 },
	{ 14, 8 },
	{ 15, 7 },
	{ 15, 8 },
	{ 11, 16 },
	{ 15, 9 },
	{ 15, 10 },
	{ 16, 8 },
	{ 16, 9 },
	{ 16, 10 },
	{ 15, 13 },
	{ 17, 9 },
	{ 17, 10 },
	{ 17, 11 },
	{ 15, 16 },
	{ 18, 10 },
	{ 18, 11 },
	{ 18, 12 },
	{ 16, 16 },
	{ 19, 11 },
	{ 19, 12 },
	{ 19, 13 },
	{ 17, 17 },
	{ 20, 12 },
	{ 20, 13 },
	{ 20, 14 },
	{ 19, 16 },
	{ 21, 13 },
	{ 21, 14 },
	{ 21, 15 },
	{ 20, 17 },
	{ 22, 14 },
	{ 22, 15 },
	{ 25, 10 },
	{ 22, 16 },
	{ 23, 15 },
	{ 23, 16 },
	{ 26, 11 },
	{ 23, 17 },
	{ 24, 16 },
	{ 24, 17 },
	{ 27, 12 },
	{ 24, 18 },
	{ 25, 17 },
	{ 25, 18 },
	{ 28, 13 },
	{ 25, 19 },
	{ 26, 18 },
	{ 26, 19 },
	{ 29, 14 },
	{ 26, 20 },
	{ 27, 19 },
	{ 27, 20 },
	{ 30, 15 },
	{ 27, 21 },
	{ 28, 20 },
	{ 28, 21 },
	{ 28, 21 },
	{ 28, 22 },
	{ 29, 21 },
	{ 29, 22 },
	{ 24, 32 },
	{ 29, 23 },
	{ 30, 22 },
	{ 30, 23 },
	{ 25, 33 },
	{ 30, 24 },
	{ 31, 23 },
	{ 31, 24 },
	{ 27, 32 },
	{ 31, 25 },
	{ 31, 26 },
	{ 32, 24 },
	{ 32, 25 },
	{ 32, 26 },
	{ 31, 29 },
	{ 33, 25 },
	{ 33, 26 },
	{ 33, 27 },
	{ 31, 32 },
	{ 34, 26 },
	{ 34, 27 },
	{ 34, 28 },
	{ 32, 32 },
	{ 35, 27 },
	{ 35, 28 },
	{ 35, 29 },
	{ 33, 33 },
	{ 36, 28 },
	{ 36, 29 },
	{ 36, 30 },
	{ 35, 32 },
	{ 37, 29 },
	{ 37, 30 },
	{ 37, 31 },
	{ 36, 33 },
	{ 38, 30 },
	{ 38, 31 },
	{ 41, 26 },
	{ 38, 32 },
	{ 39, 31 },
	{ 39, 32 },
	{ 42, 27 },
	{ 39, 33 },
	{ 40, 32 },
	{ 40, 33 },
	{ 43, 28 },
	{ 40, 34 },
	{ 41, 33 },
	{ 41, 34 },
	{ 44, 29 },
	{ 41, 35 },
	{ 42, 34 },
	{ 42, 35 },
	{ 45, 30 },
	{ 42, 36 },
	{ 43, 35 },
	{ 43, 36 },
	{ 46, 31 },
	{ 43, 37 },
	{ 44, 36 },
	{ 44, 37 },
	{ 44, 37 },
	{ 44, 38 },
	{ 45, 37 },
	{ 45, 38 },
	{ 40, 48 },
	{ 45, 39 },
	{ 46, 38 },
	{ 46, 39 },
	{ 41, 49 },
	{ 46, 40 },
	{ 47, 39 },
	{ 47, 40 },
	{ 43, 48 },
	{ 47, 41 },
	{ 47, 42 },
	{ 48, 40 },
	{ 48, 41 },
	{ 48, 42 },
	{ 47, 45 },
	{ 49, 41 },
	{ 49, 42 },
	{ 49, 43 },
	{ 47, 48 },
	{ 50, 42 },
	{ 50, 43 },
	{ 50, 44 },
	{ 48, 48 },
	{ 51, 43 },
	{ 51, 44 },
	{ 51, 45 },
	{ 49, 49 },
	{ 52, 44 },
	{ 52, 45 },
	{ 52, 46 },
	{ 51, 48 },
	{ 53, 45 },
	{ 53, 46 },
	{ 53, 47 },
	{ 52, 49 },
	{ 54, 46 },
	{ 54, 47 },
	{ 57, 42 },
	{ 54, 48 },
	{ 55, 47 },
	{ 55, 48 },
	{ 58, 43 },
	{ 55, 49 },
	{ 56, 48 },
	{ 56, 49 },
	{ 59, 44 },
	{ 56, 50 },
	{ 57, 49 },
	{ 57, 50 },
	{ 60, 45 },
	{ 57, 51 },
	{ 58, 50 },
	{ 58, 51 },
	{ 61, 46 },
	{ 58, 52 },
	{ 59, 51 },
	{ 59, 52 },
	{ 62, 47 },
	{ 59, 53 },
	{ 60, 52 },
	{ 60, 53 },
	{ 60, 53 },
	{ 60, 54 },
	{ 61, 53 },
	{ 61, 54 },
	{ 61, 54 },
	{ 61, 55 },
	{ 62, 54 },
	{ 62, 55 },
	{ 62, 55 },
	{ 62, 56 },
	{ 63, 55 },
	{ 63, 56 },
	{ 63, 56 },
	{ 63, 57 },
	{ 63, 58 },
	{ 63, 59 },
	{ 63, 59 },
	{ 63, 60 },
	{ 63, 61 },
	{ 63, 62 },
	{ 63, 62 },
	{ 63, 63 },
};

class RDShaderFile;
class RenderingDevice;
class RenderingContextDriver;

enum BetsyFormat
{
	BETSY_FORMAT_BC1,
	BETSY_FORMAT_BC1_DITHER,
	BETSY_FORMAT_BC3,
	BETSY_FORMAT_BC4_SIGNED,
	BETSY_FORMAT_BC4_UNSIGNED,
	BETSY_FORMAT_BC5_SIGNED,
	BETSY_FORMAT_BC5_UNSIGNED,
	BETSY_FORMAT_BC6_SIGNED,
	BETSY_FORMAT_BC6_UNSIGNED,
	BETSY_FORMAT_MAX,
};

enum BetsyShaderType
{
	BETSY_SHADER_BC1_STANDARD,
	BETSY_SHADER_BC1_DITHER,
	BETSY_SHADER_BC4_SIGNED,
	BETSY_SHADER_BC4_UNSIGNED,
	BETSY_SHADER_BC6_SIGNED,
	BETSY_SHADER_BC6_UNSIGNED,
	BETSY_SHADER_ALPHA_STITCH,
	BETSY_SHADER_RGB_TO_RGBA_FLOAT,
	BETSY_SHADER_RGB_TO_RGBA_HALF,
	BETSY_SHADER_RGB_TO_RGBA_UNORM8,
	BETSY_SHADER_RGB_TO_RGBA_UNORM16,
	BETSY_SHADER_MAX,
};





void free_device();

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels);

Error _betsy_compress_bptc(
	Image* r_img, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	(void)p_channels;
	(void)p_bptc_format;
	Image::Format format = r_img->get_format();
	return (format >= Image::FORMAT_RF && format <= Image::FORMAT_RGBE9995) ? OK : ERR_UNAVAILABLE;
}

Error _betsy_compress_s3tc(Image* r_img, Image::UsedChannels p_channels)
{
	(void)r_img;
	switch (p_channels) {
	case Image::USED_CHANNELS_RGB:
	case Image::USED_CHANNELS_L:
	case Image::USED_CHANNELS_RGBA:
	case Image::USED_CHANNELS_LA:
	case Image::USED_CHANNELS_R:
	case Image::USED_CHANNELS_RG:
		return OK;
	default:
		return ERR_UNAVAILABLE;
	}
}

void free_device() {}

void initialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_rd_func = _betsy_compress_bptc;
	Image::_image_compress_bc_rd_func = _betsy_compress_s3tc;
}

void uninitialize_betsy_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	free_device();
}
#endif // defined(MODULE_BETSY_ENABLED)

#if defined(MODULE_CVTT_ENABLED)
#include <ConvectionKernels.h>
#include "servers/display/display_server.h"

void image_compress_cvtt(Image *p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
void image_decompress_cvtt(Image *p_image);

static void _digest_row_task(const uint8_t* in_bytes, uint8_t* out_bytes, int w, int h,
	int y_start, int bytes_per_pixel, bool is_hdr, bool is_signed,
	const cvtt::Options& p_options, const cvtt::BC7EncodingPlan& p_bc7_plan)
{
	int y_end = y_start + 4;

	cvtt::PixelBlockU8 input_blocks_ldr[cvtt::NumParallelBlocks];
	cvtt::PixelBlockF16 input_blocks_hdr[cvtt::NumParallelBlocks];

	for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
		int x_end = x_start + 4 * cvtt::NumParallelBlocks;

		for (int y = y_start; y < y_end; y++) {
			int first_input_element = (y - y_start) * 4;
			const uint8_t* row_start;
			if (y >= h) {
				row_start = in_bytes + (h - 1) * (w * bytes_per_pixel);
			}
			else {
				row_start = in_bytes + y * (w * bytes_per_pixel);
			}

			for (int x = x_start; x < x_end; x++) {
				const uint8_t* pixel_start;
				if (x >= w) {
					pixel_start = row_start + (w - 1) * bytes_per_pixel;
				}
				else {
					pixel_start = row_start + x * bytes_per_pixel;
				}

				int block_index = (x - x_start) / 4;
				int block_element = (x - x_start) % 4 + first_input_element;
				if (is_hdr) {
					memcpy(input_blocks_hdr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
					input_blocks_hdr[block_index].m_pixels[block_element][3] =
						0x3c00; // 1.0 (unused)
				}
				else {
					memcpy(input_blocks_ldr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
				}
			}
		}

		uint8_t output_blocks[16 * cvtt::NumParallelBlocks];

		if (is_hdr) {
			if (is_signed) {
				cvtt::Kernels::EncodeBC6HS(output_blocks, input_blocks_hdr, p_options);
			}
			else {
				cvtt::Kernels::EncodeBC6HU(output_blocks, input_blocks_hdr, p_options);
			}
		}
		else {
			cvtt::Kernels::EncodeBC7(
				output_blocks, input_blocks_ldr, p_options, p_bc7_plan);
		}

		unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
		if (num_real_blocks > cvtt::NumParallelBlocks) {
			num_real_blocks = cvtt::NumParallelBlocks;
		}

		memcpy(out_bytes, output_blocks, 16 * num_real_blocks);
		out_bytes += 16 * num_real_blocks;
	}
}

void image_compress_cvtt(
	Image* p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	uint64_t start_time = OS::get_ticks_msec();

	if (p_image->is_compressed()) {
		return; // do not compress, already compressed
	}

	int w = p_image->get_width();
	int h = p_image->get_height();

	if (w % 4 != 0 || h % 4 != 0) {
		w = w <= 2 ? w : (w + 3) & ~3;
		h = h <= 2 ? h : (h + 3) & ~3;
	}

	bool is_ldr = (p_image->get_format() <= Image::FORMAT_RGBA8);
	bool is_hdr = (p_image->get_format() >= Image::FORMAT_RF) &&
				  (p_image->get_format() <= Image::FORMAT_RGBE9995);

	if (!is_ldr && !is_hdr) {
		return; // Not a usable source format
	}

	cvtt::Options options;
	uint32_t flags = cvtt::Flags::Default;
	flags |= cvtt::Flags::BC7_RespectPunchThrough;
	if (p_channels == Image::USED_CHANNELS_RG) { // guessing this is a normal map
		flags |= cvtt::Flags::Uniform;
	}
	options.flags = flags;

	Image::Format target_format = Image::FORMAT_BPTC_RGBA;

	bool is_signed = false;
	if (is_hdr) {
		if (p_image->get_format() != Image::FORMAT_RGBH) {
			p_image->convert(Image::FORMAT_RGBH);
		}

		switch (p_bptc_format) {
		case Image::BPTC_DETECT:
			is_signed = p_image->detect_signed();
			break;
		case Image::BPTC_FORCE_SIGNED:
			is_signed = true;
			break;
		case Image::BPTC_FORCE_UNSIGNED:
			is_signed = false;
			break;
		}
		target_format = is_signed ? Image::FORMAT_BPTC_RGBF : Image::FORMAT_BPTC_RGBFU;
	}
	else {
		p_image->convert(Image::FORMAT_RGBA8); // still uses RGBA to convert
	}

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count =
		p_image->has_mipmaps() ? Image::get_image_required_mipmaps(w, h, target_format) : 0;
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int64_t dst_ofs = 0;

	int bytes_per_pixel = is_hdr ? 6 : 4;
	cvtt::BC7EncodingPlan bc7_plan;
	cvtt::Kernels::ConfigureBC7EncodingPlanFromQuality(bc7_plan, 5);

	for (int i = 0; i <= mm_count; i++) {
		Vector<uint8_t> in_data;
		int width, height;
		Image::get_image_mipmap_offset_and_dimensions(w, h, target_format, i, width, height);

		int bw = width % 4 != 0 ? width + (4 - width % 4) : width;
		int bh = height % 4 != 0 ? height + (4 - height % 4) : height;

		int64_t src_mip_ofs, src_mip_size;
		int src_mip_w, src_mip_h;
		p_image->get_mipmap_offset_size_and_dimensions(
			i, src_mip_ofs, src_mip_size, src_mip_w, src_mip_h);

		// Pad textures to nearest block by smearing.
		if (width != src_mip_w || height != src_mip_h) {
			const uint8_t* src_mip_read = p_image->ptr() + src_mip_ofs;

			// Reserve the buffer for padded image data.
			int px_size = Image::get_format_pixel_size(p_image->get_format());
			in_data.resize(width * height * px_size);
			uint8_t* ptrw = in_data.ptrw();

			int x = 0, y = 0;
			for (y = 0; y < src_mip_h; y++) {
				for (x = 0; x < src_mip_w; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						src_mip_read + (src_mip_w * y + x) * px_size, px_size);
				}

				// First, smear in x.
				for (; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size, ptrw + (width * y + x - 1) * px_size,
						px_size);
				}
			}

			// Then, smear in y.
			for (; y < height; y++) {
				for (x = 0; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						ptrw + (width * y + x - width) * px_size, px_size);
				}
			}
		}
		else {
			// Create a buffer filled with the source mip layer data.
			in_data.resize(src_mip_size);
			memcpy(in_data.ptrw(), p_image->ptr() + src_mip_ofs, src_mip_size);
		}

		// const uint8_t *in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		for (int y_start = 0; y_start < height; y_start += 4) {
			_digest_row_task(in_data.ptr(), out_bytes, width, height, y_start, bytes_per_pixel,
				is_hdr, is_signed, options, bc7_plan);
			out_bytes += 16 * (bw / 4);
		}

		dst_ofs += Image::get_format_pixels_shifted(target_format, MAX(4, bw) * MAX(4, bh));
	}

	p_image->set_data(w, h, p_image->has_mipmaps(), target_format, data);

	print_verbose(
		vformat("CVTT: Encoding took %d ms.", OS::get_ticks_msec() - start_time));
}

void image_decompress_cvtt(Image* p_image)
{
	Image::Format target_format;
	bool is_signed = false;
	bool is_hdr = false;

	Image::Format input_format = p_image->get_format();

	switch (input_format) {
	case Image::FORMAT_BPTC_RGBA:
		target_format = Image::FORMAT_RGBA8;
		break;
	case Image::FORMAT_BPTC_RGBF:
	case Image::FORMAT_BPTC_RGBFU:
		target_format = Image::FORMAT_RGBH;
		is_signed = (input_format == Image::FORMAT_BPTC_RGBF);
		is_hdr = true;
		break;
	default:
		return; // Invalid input format
	};

	int w = p_image->get_width();
	int h = p_image->get_height();

	const uint8_t* rb = p_image->get_data().ptr();

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count = p_image->get_mipmap_count();
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int bytes_per_pixel = is_hdr ? 6 : 4;

	int64_t dst_ofs = 0;

	for (int i = 0; i <= mm_count; i++) {
		int64_t src_ofs = p_image->get_mipmap_offset(i);

		const uint8_t* in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		cvtt::PixelBlockU8 output_blocks_ldr[cvtt::NumParallelBlocks];
		cvtt::PixelBlockF16 output_blocks_hdr[cvtt::NumParallelBlocks];

		for (int y_start = 0; y_start < h; y_start += 4) {
			int y_end = y_start + 4;

			for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
				uint8_t input_blocks[16 * cvtt::NumParallelBlocks];
				memset(input_blocks, 0, sizeof(input_blocks));

				unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
				if (num_real_blocks > cvtt::NumParallelBlocks) {
					num_real_blocks = cvtt::NumParallelBlocks;
				}

				memcpy(input_blocks, in_bytes, 16 * num_real_blocks);
				in_bytes += 16 * num_real_blocks;

				int x_end = x_start + 4 * num_real_blocks;

				if (is_hdr) {
					if (is_signed) {
						cvtt::Kernels::DecodeBC6HS(output_blocks_hdr, input_blocks);
					}
					else {
						cvtt::Kernels::DecodeBC6HU(output_blocks_hdr, input_blocks);
					}
				}
				else {
					cvtt::Kernels::DecodeBC7(output_blocks_ldr, input_blocks);
				}

				for (int y = y_start; y < y_end; y++) {
					int first_input_element = (y - y_start) * 4;
					uint8_t* row_start;
					if (y >= h) {
						row_start = out_bytes + (h - 1) * (w * bytes_per_pixel);
					}
					else {
						row_start = out_bytes + y * (w * bytes_per_pixel);
					}

					for (int x = x_start; x < x_end; x++) {
						uint8_t* pixel_start;
						if (x >= w) {
							pixel_start = row_start + (w - 1) * bytes_per_pixel;
						}
						else {
							pixel_start = row_start + x * bytes_per_pixel;
						}

						int block_index = (x - x_start) / 4;
						int block_element = (x - x_start) % 4 + first_input_element;
						if (is_hdr) {
							memcpy(pixel_start,
								output_blocks_hdr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
						else {
							memcpy(pixel_start,
								output_blocks_ldr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
					}
				}
			}
		}

		dst_ofs += w * h * bytes_per_pixel;
		w >>= 1;
		h >>= 1;
	}
	p_image->set_data(
		p_image->get_width(), p_image->get_height(), p_image->has_mipmaps(), target_format, data);
}

void initialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_func = image_compress_cvtt;
}

void uninitialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_CVTT_ENABLED)
