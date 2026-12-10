/**************************************************************************/
/*  main_loop.cpp                                                         */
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
namespace EditorUI
{
	bool is_initialized();
	bool is_playing_live();
	void initialize(RID p_viewport_rid, Size2i p_size, const String& p_project_path,
		const String& p_project_name, bool p_start_playing = false);
	void poll(double p_delta = 0.016);
	void stop_play();
	void finalize();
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
	inline constexpr int DEFAULT_WINDOW_WIDTH = 1152;
	inline constexpr int DEFAULT_WINDOW_HEIGHT = 648;
	bool is_initialized();
	void initialize(RID p_viewport_rid, Size2i p_size);
	void poll();
	void finalize();
} // namespace ProjectManager
#if defined(TOOLS_ENABLED) && !defined(NO_EDITOR_SPLASH)
#include "main/splash_editor.gen.h"
#endif
#endif // TOOLS_ENABLED

#if defined(STEAMAPI_ENABLED)
namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker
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
String s_initial_launch_cwd;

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
		DisplayScale::ensure_loaded();
		if (init_custom_scale_found && init_custom_scale > 0.25f) {
			DisplayScale::set_scale(DisplayScale::LAYER_UI_GLOBAL, init_custom_scale, false);
		} else if (init_display_scale_found && init_display_scale >= 1 && init_display_scale <= 6) {
			static const float k_cli_scales[7] = { 1.0f, 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
			DisplayScale::set_scale(DisplayScale::LAYER_UI_GLOBAL, k_cli_scales[init_display_scale], false);
		}
		if ((project_manager || editor) && !force_res) {
			const float ui_scale = DisplayScale::get_ui_scale();
			if (Math::abs(ui_scale - 1.0f) > 0.01f) {
				Size2i target_sz(
					(int)Math::round((float)window_size.x * ui_scale),
					(int)Math::round((float)window_size.y * ui_scale));
				Rect2i scr_rect = DisplayServer::screen_get_usable_rect(init_screen);
				if (scr_rect.size.x > 320 && scr_rect.size.y > 240) {
					target_sz.x = MIN(target_sz.x, (int)Math::round((float)scr_rect.size.x * 0.92f));
					target_sz.y = MIN(target_sz.y, (int)Math::round((float)scr_rect.size.y * 0.90f));
				}
				DisplayServer::window_set_size(target_sz, DisplayServerEnums::MAIN_WINDOW_ID);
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
			const String proj_res = ProjectSettings::get_resource_path();
			if (GameModule::try_autoload_for_project(proj_res, game_lib_path)) {
				root->activate_standalone_viewport(win_size);
				GameModule::initialize_root(root);
				LuaScripting::start_project(proj_res, root, false);
				ran_game_module = true;
			} else if (!game_lib_path.is_empty()) {
				ERR_FAIL_V_MSG(EXIT_FAILURE, "Failed to load --game-lib: " + game_lib_path);
			} else {
				String scene_to_run = game_path.is_empty() ? String("res://main.vscn") : game_path;
				const bool has_vscn = SceneTree::load_vscn_scene(scene_to_run, root) > 0;
				const bool has_lua = LuaScripting::project_has_entry_script(proj_res);
				if (has_vscn || has_lua) {
					root->activate_standalone_viewport(win_size);
					if (ProjectSettings::is_project_loaded()) {
						const VoltaireProjectFile& proj = ProjectSettings::get_project();
						const char* pname = proj.config.project_name;
						if (pname[0] != '\0') {
							root->set_title(String::utf8(pname) + " - Voltaire");
						}
						if ((proj.header.flags & PROJECT_FLAG_USE_3D) == 0 &&
							proj.config.window_width > 0 && proj.config.window_height > 0) {
							root->set_content_scale_size(
								Size2i((int)proj.config.window_width, (int)proj.config.window_height));
							root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_CANVAS_ITEMS);
							root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
						}
					}
					if (has_lua) {
						LuaScripting::start_project(proj_res, root, false);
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
	if (!ProjectManager::is_initialized()
#ifdef TOOLS_ENABLED
		&& !EditorUI::is_initialized()
#endif
		&& DisplayServer::is_initialized()) {
		if (Window* root = SceneTree::get_root()) {
			if (root->get_window_id() == DisplayServerEnums::MAIN_WINDOW_ID) {
				Size2i ds_sz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
				if (ds_sz.x > 0 && ds_sz.y > 0 && ds_sz != root->get_size()) {
					root->activate_standalone_viewport(ds_sz);
				}
			}
		}
	}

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
	LuaScripting::stop_all();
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


#ifdef TOOLS_ENABLED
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

#endif // TOOLS_ENABLED
