/**************************************************************************/
/*  core_crypto_network.cc                                                */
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

#include "core/typedefs.hh"
#include "core/version_generated.gen.h"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/math/math_3d.hh"
#include "core/math/geometry.hh"
#include "core/templates/list.hh"
#include "core/templates/rb_set.hh"
#include "core/templates/hash_map.hh"
#include "core/io/resource.hh"
#include "core/io/ip.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/os/os.hh"

// ---------------------------------------------------------------------------
// Crypto & TLS
// ---------------------------------------------------------------------------

Ref<TLSOptions> TLSOptions::client(
	Ref<X509Certificate> p_trusted_chain, const String& p_common_name_override)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_CLIENT;
	opts->trusted_ca_chain = p_trusted_chain;
	opts->common_name = p_common_name_override;
	return opts;
}

Ref<TLSOptions> TLSOptions::client_unsafe(Ref<X509Certificate> p_trusted_chain)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_CLIENT_UNSAFE;
	opts->trusted_ca_chain = p_trusted_chain;
	return opts;
}

Ref<TLSOptions> TLSOptions::server(Ref<CryptoKey> p_own_key, Ref<X509Certificate> p_own_certificate)
{
	Ref<TLSOptions> opts;
	opts.instantiate();
	opts->mode = MODE_SERVER;
	opts->own_certificate = p_own_certificate;
	opts->private_key = p_own_key;
	return opts;
}

Vector<uint8_t> Crypto::hmac_digest(HashingContext::HashType p_hash_type,
	const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_msg)
{
	Ref<HMACContext> ctx = Ref<HMACContext>(HMACContext::create());
	ERR_FAIL_COND_V_MSG(
		ctx.is_null(), Vector<uint8_t>(), "HMAC is not available without mbedtls module.");
	Error err = ctx->start(p_hash_type, p_key);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	err = ctx->update(p_msg);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return ctx->finish();
}

// Compares two HMACS for equality without leaking timing information in order to prevent timing
// attacks.
// @see:
// https://paragonie.com/blog/2015/11/preventing-timing-attacks-on-string-comparison-with-double-hmac-strategy
bool Crypto::constant_time_compare(
	const Vector<uint8_t>& p_trusted, const Vector<uint8_t>& p_received)
{
	const uint8_t* t = p_trusted.ptr();
	const uint8_t* r = p_received.ptr();
	int tlen = p_trusted.size();
	int rlen = p_received.size();
	// If the lengths are different then nothing else matters.
	if (tlen != rlen) {
		return false;
	}

	uint8_t v = 0;
	for (int i = 0; i < tlen; i++) {
		v |= t[i] ^ r[i];
	}
	return v == 0;
}

#ifndef MODULE_MBEDTLS_ENABLED

CryptoKey* CryptoKey::create(bool p_notify_postinitialize) { return nullptr; }
bool CryptoKey::is_available() { return false; }
Error CryptoKey::load(const String& p_path, bool p_public_only) { return ERR_UNAVAILABLE; }
Error CryptoKey::save(const String& p_path, bool p_public_only) { return ERR_UNAVAILABLE; }
String CryptoKey::save_to_string(bool p_public_only) { return String(); }
Error CryptoKey::load_from_string(const String& p_string_key, bool p_public_only)
{
	return ERR_UNAVAILABLE;
}
bool CryptoKey::is_public_only() const { return true; }
CryptoKey::CryptoKey() {}
CryptoKey::~CryptoKey() {}

X509Certificate* X509Certificate::create(bool p_notify_postinitialize) { return nullptr; }
bool X509Certificate::is_available() { return false; }
Error X509Certificate::load(const String& p_path) { return ERR_UNAVAILABLE; }
Error X509Certificate::load_from_memory(const uint8_t* p_buffer, int p_len)
{
	return ERR_UNAVAILABLE;
}
Error X509Certificate::save(const String& p_path) { return ERR_UNAVAILABLE; }
String X509Certificate::save_to_string() { return String(); }
Error X509Certificate::load_from_string(const String& p_string) { return ERR_UNAVAILABLE; }
X509Certificate::X509Certificate() {}
X509Certificate::~X509Certificate() {}

HMACContext* HMACContext::create(bool p_notify_postinitialize)
{
	ERR_FAIL_V_MSG(nullptr, "HMACContext is not available when the mbedtls module is disabled.");
}
bool HMACContext::is_available() { return false; }
Error HMACContext::start(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_key)
{
	return ERR_UNAVAILABLE;
}
Error HMACContext::update(const Vector<uint8_t>& p_data) { return ERR_UNAVAILABLE; }
Vector<uint8_t> HMACContext::finish() { return Vector<uint8_t>(); }
HMACContext::HMACContext() {}
HMACContext::~HMACContext() {}

Crypto* Crypto::create(bool p_notify_postinitialize)
{
	ERR_FAIL_V_MSG(nullptr, "Crypto is not available when the mbedtls module is disabled.");
}
bool Crypto::is_available() { return false; }
void Crypto::load_default_certificates(const String& p_path) {}
Vector<uint8_t> Crypto::generate_random_bytes(int p_bytes) { return Vector<uint8_t>(); }
Ref<CryptoKey> Crypto::generate_rsa(int p_bytes) { return nullptr; }
Ref<X509Certificate> Crypto::generate_self_signed_certificate(Ref<CryptoKey> p_key,
	const String& p_issuer_name, const String& p_not_before, const String& p_not_after)
{
	return nullptr;
}
Vector<uint8_t> Crypto::sign(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
	Ref<CryptoKey> p_key)
{
	return Vector<uint8_t>();
}
bool Crypto::verify(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
	const Vector<uint8_t>& p_signature, Ref<CryptoKey> p_key)
{
	return false;
}
Vector<uint8_t> Crypto::encrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_plaintext)
{
	return Vector<uint8_t>();
}
Vector<uint8_t> Crypto::decrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_ciphertext)
{
	return Vector<uint8_t>();
}
Crypto::Crypto() {}
Crypto::~Crypto() {}

#endif // !MODULE_MBEDTLS_ENABLED

// ---------------------------------------------------------------------------
// CryptoCore
// ---------------------------------------------------------------------------

#include <mbedtls/base64.h>
#include <psa/crypto.h>

CryptoCore::HashContext CryptoCore::hash_ctx_create(HashAlgorithm p_alg) {
	return HashContext(memalloc_zeroed(sizeof(psa_hash_operation_t)), p_alg);
}

void CryptoCore::hash_ctx_free(HashContext &r_ctx) {
	if (r_ctx.first) {
		psa_hash_abort((psa_hash_operation_t *)r_ctx.first);
		memfree((psa_hash_operation_t *)r_ctx.first);
		r_ctx.first = nullptr;
	}
}

Error CryptoCore::hash_ctx_start(HashContext &r_ctx) {
	psa_algorithm_t psa_alg = PSA_ALG_SHA_256;
	switch (r_ctx.second) {
		case HASH_ALG_MD5:
			psa_alg = PSA_ALG_MD5;
			break;
		case HASH_ALG_SHA1:
			psa_alg = PSA_ALG_SHA_1;
			break;
		case HASH_ALG_SHA256:
			psa_alg = PSA_ALG_SHA_256;
			break;
	}
	int ret = psa_hash_setup((psa_hash_operation_t *)r_ctx.first, psa_alg);
	return ret ? FAILED : OK;
}

Error CryptoCore::hash_ctx_update(HashContext &r_ctx, const uint8_t *p_src, size_t p_len) {
	int ret = psa_hash_update((psa_hash_operation_t *)r_ctx.first, p_src, p_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::hash_ctx_finish(HashContext &r_ctx, unsigned char *r_hash) {
	size_t expected = (r_ctx.second == HASH_ALG_MD5) ? 16 : ((r_ctx.second == HASH_ALG_SHA1) ? 20 : 32);
	size_t size = 0;
	int ret = psa_hash_finish((psa_hash_operation_t *)r_ctx.first, r_hash, expected, &size);
	if (ret) {
		psa_hash_abort((psa_hash_operation_t *)r_ctx.first);
		return FAILED;
	}
	ERR_FAIL_COND_V(size != expected, ERR_BUG);
	return OK;
}

// AES256
CryptoCore::AESContext::AESContext() {
	ctx = memalloc_zeroed(sizeof(psa_cipher_operation_t));
}

CryptoCore::AESContext::~AESContext() {
	psa_cipher_abort((psa_cipher_operation_t *)ctx);
	psa_destroy_key(key_id);
	memfree((psa_cipher_operation_t *)ctx);
}

void CryptoCore::AESContext::reset() {
	psa_cipher_abort((psa_cipher_operation_t *)ctx);
	psa_destroy_key(key_id);
	key_id = PSA_KEY_ID_NULL;
	alg = PSA_ALG_NONE;
}

Error CryptoCore::AESContext::setup(Mode p_mode, Cipher p_cipher, const uint8_t *p_key, size_t p_key_length, const uint8_t *p_iv, size_t p_iv_size) {
	reset();
	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	switch (p_mode) {
		case Mode::NONE:
			return OK;
		case Mode::ENCRYPT:
		case Mode::DECRYPT:
			break;
		default:
			return ERR_INVALID_PARAMETER;
	}
	switch (p_cipher) {
		case Cipher::CBC:
			alg = PSA_ALG_CBC_NO_PADDING;
			break;
		case Cipher::ECB:
			alg = PSA_ALG_ECB_NO_PADDING;
			break;
		case Cipher::CFB:
			alg = PSA_ALG_CFB;
			break;
		default:
			return ERR_INVALID_PARAMETER;
	}
	psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
	psa_set_key_algorithm(&attr, alg);
	psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
	psa_set_key_bits(&attr, p_key_length << 3);
	int ret = psa_import_key(&attr, p_key, p_key_length, &key_id);
	if (ret) {
		return FAILED;
	}
	if (p_mode == Mode::ENCRYPT) {
		ret = psa_cipher_encrypt_setup((psa_cipher_operation_t *)ctx, key_id, alg);
	} else {
		ret = psa_cipher_decrypt_setup((psa_cipher_operation_t *)ctx, key_id, alg);
	}
	if (ret == PSA_SUCCESS && p_iv_size) {
		ret = psa_cipher_set_iv((psa_cipher_operation_t *)ctx, p_iv, p_iv_size);
	}
	if (ret) {
		reset();
		return FAILED;
	}
	return OK;
}

Error CryptoCore::AESContext::update(const uint8_t *p_src, size_t p_src_size, uint8_t *r_dst, size_t p_dst_size) {
	size_t size = 0;
	int ret = psa_cipher_update((psa_cipher_operation_t *)ctx, p_src, p_src_size, r_dst, p_dst_size, &size);
	if (ret) {
		return FAILED;
	}
	ERR_FAIL_COND_V(p_dst_size != size, ERR_BUG);
	return OK;
}

Error CryptoCore::AESContext::finish(uint8_t *r_dst, size_t p_dst_size) {
	size_t size = 0;
	int ret = psa_cipher_finish((psa_cipher_operation_t *)ctx, r_dst, p_dst_size, &size);
	reset();
	if (ret) {
		return FAILED;
	}
	ERR_FAIL_COND_V(p_dst_size != size, ERR_BUG);
	return OK;
}

// CryptoCore
Error CryptoCore::generate_random(uint8_t *r_buffer, size_t p_buffer_len) {
	if (unlikely(!initialized)) {
		// Fall back to raw get_entropy (might affect performance).
		return OS::get_entropy(r_buffer, p_buffer_len);
	}
	int ret = psa_generate_random(r_buffer, p_buffer_len);
	ERR_FAIL_COND_V(ret, FAILED);
	return OK;
}

String CryptoCore::b64_encode_str(const uint8_t *p_src, size_t p_src_len) {
	size_t b64len = p_src_len / 3 * 4 + 4 + 1;
	Vector<uint8_t> b64buff;
	b64buff.resize(b64len);
	uint8_t *w64 = b64buff.ptrw();
	size_t strlen = 0;
	int ret = b64_encode(&w64[0], b64len, &strlen, p_src, p_src_len);
	w64[strlen] = 0;
	return ret ? String() : (const char *)&w64[0];
}

Error CryptoCore::b64_encode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len) {
	int ret = mbedtls_base64_encode(r_dst, p_dst_len, r_len, p_src, p_src_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::b64_decode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len) {
	int ret = mbedtls_base64_decode(r_dst, p_dst_len, r_len, p_src, p_src_len);
	return ret ? FAILED : OK;
}

Error CryptoCore::md5(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[16]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_MD5) != 16, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_MD5, p_src, p_src_len, r_hash, 16, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::sha1(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[20]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_SHA_1) != 20, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_SHA_1, p_src, p_src_len, r_hash, 20, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::sha256(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[32]) {
	ERR_FAIL_COND_V(PSA_HASH_LENGTH(PSA_ALG_SHA_256) != 32, ERR_BUG);
	size_t size = 0;
	int ret = psa_hash_compute(PSA_ALG_SHA_256, p_src, p_src_len, r_hash, 32, &size);
	return ret ? FAILED : OK;
}

Error CryptoCore::encrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]) {
	AESContext ctx;
	Error err = ctx.setup(AESContext::Mode::ENCRYPT, AESContext::Cipher::CFB, p_key, p_key_length, p_iv, 16);
	ERR_FAIL_COND_V(err, err);
	err = ctx.update(p_src, p_length, r_dst, p_length);
	ERR_FAIL_COND_V(err, err);
	err = ctx.finish(nullptr, 0);
	ERR_FAIL_COND_V(err, err);
	return OK;
}

Error CryptoCore::decrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]) {
	AESContext ctx;
	Error err = ctx.setup(AESContext::Mode::DECRYPT, AESContext::Cipher::CFB, p_key, p_key_length, p_iv, 16);
	ERR_FAIL_COND_V(err, err);
	err = ctx.update(p_src, p_length, r_dst, p_length);
	ERR_FAIL_COND_V(err, err);
	err = ctx.finish(nullptr, 0);
	ERR_FAIL_COND_V(err, err);
	return OK;
}

bool CryptoCore::initialized = false;
void CryptoCore::initialize() {
	ERR_FAIL_COND(initialized);
#ifdef GODOT_MBEDTLS_PLATFORM
	godot_mbedtls_platform_init();
#endif

	int status = psa_crypto_init();
	ERR_FAIL_COND_MSG(status != PSA_SUCCESS, "Failed to initialize psa crypto. Cryptographic functions will not work.");
	initialized = true;
}
void CryptoCore::finalize() {
	if (!initialized) {
		return;
	}
	initialized = false;
	mbedtls_psa_crypto_free(); // Not part of PSA for reasons.
#ifdef GODOT_MBEDTLS_PLATFORM
	godot_mbedtls_platform_free();
#endif
}

#ifndef VOLTAIRE_BUILD
extern "C" {
psa_status_t psa_crypto_init(void) { return 0; }
psa_status_t psa_hash_abort(psa_hash_operation_t *operation) { return 0; }
psa_status_t psa_hash_setup(psa_hash_operation_t *operation, psa_algorithm_t alg) { return 0; }
psa_status_t psa_hash_update(psa_hash_operation_t *operation, const uint8_t *input, size_t input_length) { return 0; }
psa_status_t psa_hash_finish(psa_hash_operation_t *operation, uint8_t *hash, size_t hash_size, size_t *hash_length) { return 0; }
psa_status_t psa_hash_compute(psa_algorithm_t alg, const uint8_t *input, size_t input_length, uint8_t *hash, size_t hash_size, size_t *hash_length) { return 0; }
psa_status_t psa_cipher_abort(psa_cipher_operation_t *operation) { return 0; }
psa_status_t psa_destroy_key(psa_key_id_t key) { return 0; }
psa_status_t psa_import_key(const psa_key_attributes_t *attributes, const uint8_t *data, size_t data_length, psa_key_id_t *key) { return 0; }
psa_status_t psa_cipher_decrypt_setup(psa_cipher_operation_t *operation, psa_key_id_t key, psa_algorithm_t alg) { return 0; }
psa_status_t psa_cipher_encrypt_setup(psa_cipher_operation_t *operation, psa_key_id_t key, psa_algorithm_t alg) { return 0; }
psa_status_t psa_cipher_set_iv(psa_cipher_operation_t *operation, const uint8_t *iv, size_t iv_length) { return 0; }
psa_status_t psa_cipher_update(psa_cipher_operation_t *operation, const uint8_t *input, size_t input_length, uint8_t *output, size_t output_size, size_t *output_length) { return 0; }
psa_status_t psa_cipher_finish(psa_cipher_operation_t *operation, uint8_t *output, size_t output_size, size_t *output_length) { return 0; }
psa_status_t psa_generate_random(uint8_t *output, size_t output_size) { return 0; }
void mbedtls_psa_crypto_free(void) {}
int mbedtls_base64_encode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen) { return 0; }
int mbedtls_base64_decode(unsigned char *dst, size_t dlen, size_t *olen, const unsigned char *src, size_t slen) { return 0; }
}
#endif

// ---------------------------------------------------------------------------
// HashingContext & AESContext
// ---------------------------------------------------------------------------

Error HashingContext::start(HashType p_type)
{
	ERR_FAIL_COND_V(ctx != nullptr, ERR_ALREADY_IN_USE);
	_create_ctx(p_type);
	ERR_FAIL_NULL_V(ctx, ERR_UNAVAILABLE);
	return CryptoCore::hash_ctx_start(*static_cast<CryptoCore::HashContext*>(ctx));
}

Error HashingContext::update(const Vector<uint8_t>& p_chunk)
{
	ERR_FAIL_NULL_V(ctx, ERR_UNCONFIGURED);
	size_t len = p_chunk.size();
	ERR_FAIL_COND_V(len == 0, FAILED);
	return CryptoCore::hash_ctx_update(*static_cast<CryptoCore::HashContext*>(ctx), p_chunk.ptr(), len);
}

Vector<uint8_t> HashingContext::finish()
{
	ERR_FAIL_NULL_V(ctx, Vector<uint8_t>());
	Vector<uint8_t> out;
	out.resize(type == HASH_MD5 ? 16 : (type == HASH_SHA1 ? 20 : 32));
	Error err = CryptoCore::hash_ctx_finish(*static_cast<CryptoCore::HashContext*>(ctx), out.ptrw());
	_delete_ctx();
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return out;
}

void HashingContext::_create_ctx(HashType p_type)
{
	type = p_type;
	switch (type) {
	case HASH_MD5:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_MD5)));
		break;
	case HASH_SHA1:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_SHA1)));
		break;
	case HASH_SHA256:
		ctx = memnew(CryptoCore::HashContext(CryptoCore::hash_ctx_create(CryptoCore::HASH_ALG_SHA256)));
		break;
	default:
		ctx = nullptr;
	}
}

void HashingContext::_delete_ctx()
{
	if (ctx) {
		{ CryptoCore::HashContext* hc = static_cast<CryptoCore::HashContext*>(ctx); CryptoCore::hash_ctx_free(*hc); memdelete(hc); }
		ctx = nullptr;
	}
}

HashingContext::~HashingContext()
{
	_delete_ctx();
}

using AESMode = CryptoCore::AESContext::Mode;
using AESCipher = CryptoCore::AESContext::Cipher;

Error AESContext::start(Mode p_mode, const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_iv)
{
	ERR_FAIL_COND_V_MSG(mode != MODE_MAX, ERR_ALREADY_IN_USE,
		"AESContext already started. Call 'finish' before starting a new one.");
	ERR_FAIL_COND_V_MSG(
		p_mode < 0 || p_mode >= MODE_MAX, ERR_INVALID_PARAMETER, "Invalid mode requested.");
	// Key check.
	int key_bits = p_key.size() << 3;
	ERR_FAIL_COND_V_MSG(key_bits != 128 && key_bits != 256, ERR_INVALID_PARAMETER,
		"AES key must be either 16 or 32 bytes");

	AESMode ctx_mode = AESMode::NONE;
	AESCipher ctx_cipher = AESCipher::NONE;
	switch (p_mode) {
	case MODE_ECB_ENCRYPT:
		ctx_mode = AESMode::ENCRYPT;
		ctx_cipher = AESCipher::ECB;
		break;
	case MODE_ECB_DECRYPT:
		ctx_mode = AESMode::DECRYPT;
		ctx_cipher = AESCipher::ECB;
		break;
	case MODE_CBC_ENCRYPT:
		ctx_mode = AESMode::ENCRYPT;
		ctx_cipher = AESCipher::CBC;
		break;
	case MODE_CBC_DECRYPT:
		ctx_mode = AESMode::DECRYPT;
		ctx_cipher = AESCipher::CBC;
		break;
	default:
		ERR_FAIL_V(ERR_INVALID_PARAMETER);
	}

	// Initialization vector.
	Vector<uint8_t> iv = p_iv;
	ERR_FAIL_COND_V_MSG(ctx_cipher == AESCipher::CBC && iv.size() != 16, ERR_INVALID_PARAMETER,
		"The initialization vector (IV) must be exactly 16 bytes.");
	if (unlikely(ctx_cipher == AESCipher::ECB && iv.size())) {
		WARN_PRINT("ECB mode does not require an initialization vector (IV). Pass an empty IV "
				   "argument when using ECB.");
		iv.clear();
	}
	Error err = ctx.setup(
		ctx_mode, ctx_cipher, p_key.ptr(), p_key.size(), iv.size() ? iv.ptr() : nullptr, iv.size());
	if (err != OK) {
		return err;
	}
	mode = p_mode;
	return OK;
}

Vector<uint8_t> AESContext::update(const Vector<uint8_t>& p_src)

{
	ERR_FAIL_COND_V_MSG(mode < 0 || mode >= MODE_MAX, Vector<uint8_t>(),
		"AESContext not started. Call 'start' before calling 'update'.");
	int len = p_src.size();
	ERR_FAIL_COND_V_MSG(len % 16, Vector<uint8_t>(),
		"The number of bytes to be encrypted must be multiple of 16. Add padding if needed");
	Vector<uint8_t> out;
	out.resize(len);
	Error err = ctx.update(p_src.ptr(), len, out.ptrw(), len);
	ERR_FAIL_COND_V(err != OK, Vector<uint8_t>());
	return out;
}

Vector<uint8_t> AESContext::get_iv_state()
{
	ERR_FAIL_V_MSG(Vector<uint8_t>(), "Calling 'get_iv_state' is no longer supported.");
}

void AESContext::finish()
{
	ctx.finish(nullptr, 0);
	mode = MODE_MAX;
}

// ---------------------------------------------------------------------------
// Crypto Resource Format
// ---------------------------------------------------------------------------

Ref<Resource> _crypto_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress, ResourceFormatLoader::CacheMode p_cache_mode)
{
	String el = p_path.get_extension().to_lower();
	if (el == "crt") {
		X509Certificate* cert = X509Certificate::create();
		if (cert) {
			cert->load(p_path);
		}
		return cert;
	}
	else if (el == "key") {
		CryptoKey* key = CryptoKey::create();
		if (key) {
			key->load(p_path, false);
		}
		return key;
	}
	else if (el == "pub") {
		CryptoKey* key = CryptoKey::create();
		if (key) {
			key->load(p_path, true);
		}
		return key;
	}
	return nullptr;
}

bool _crypto_res_handles_type(const String& p_type)
{
	return p_type == "X509Certificate" || p_type == "CryptoKey";
}

String _crypto_res_get_type(const String& p_path)
{
	String el = p_path.get_extension().to_lower();
	if (el == "crt") {
		return "X509Certificate";
	}
	else if (el == "key" || el == "pub") {
		return "CryptoKey";
	}
	return "";
}

Error _crypto_res_save(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Error err;
	Ref<X509Certificate> cert = p_resource;
	Ref<CryptoKey> key = p_resource;
	if (cert.is_valid()) {
		err = cert->save(p_path);
	}
	else if (key.is_valid()) {
		err = key->save(p_path, p_path.has_extension("pub"));
	}
	else {
		ERR_FAIL_V(ERR_INVALID_PARAMETER);
	}
	ERR_FAIL_COND_V_MSG(
		err != OK, err, vformat("Cannot save Crypto resource to file '%s'.", p_path));
	return OK;
}


// ---------------------------------------------------------------------------
// StreamPeer
// ---------------------------------------------------------------------------

Error StreamPeer::_put_data(const Vector<uint8_t>& p_data)
{
	int len = p_data.size();
	if (len == 0) {
		return OK;
	}
	const uint8_t* r = p_data.ptr();
	return put_data(&r[0], len);
}

void StreamPeer::set_big_endian(bool p_big_endian) { big_endian = p_big_endian; }

bool StreamPeer::is_big_endian_enabled() const { return big_endian; }

void StreamPeer::put_u8(uint8_t p_val) { put_data((const uint8_t*)&p_val, 1); }

void StreamPeer::put_8(int8_t p_val) { put_data((const uint8_t*)&p_val, 1); }

void StreamPeer::put_u16(uint16_t p_val)
{
	if (big_endian) {
		p_val = BSWAP16(p_val);
	}
	uint8_t buf[2];
	encode_uint16(p_val, buf);
	put_data(buf, 2);
}

void StreamPeer::put_16(int16_t p_val)
{
	if (big_endian) {
		p_val = BSWAP16(p_val);
	}
	uint8_t buf[2];
	encode_uint16(p_val, buf);
	put_data(buf, 2);
}

void StreamPeer::put_u32(uint32_t p_val)
{
	if (big_endian) {
		p_val = BSWAP32(p_val);
	}
	uint8_t buf[4];
	encode_uint32(p_val, buf);
	put_data(buf, 4);
}

void StreamPeer::put_32(int32_t p_val)
{
	if (big_endian) {
		p_val = BSWAP32(p_val);
	}
	uint8_t buf[4];
	encode_uint32(p_val, buf);
	put_data(buf, 4);
}

void StreamPeer::put_u64(uint64_t p_val)
{
	if (big_endian) {
		p_val = BSWAP64(p_val);
	}
	uint8_t buf[8];
	encode_uint64(p_val, buf);
	put_data(buf, 8);
}

void StreamPeer::put_64(int64_t p_val)
{
	if (big_endian) {
		p_val = BSWAP64(p_val);
	}
	uint8_t buf[8];
	encode_uint64(p_val, buf);
	put_data(buf, 8);
}

void StreamPeer::put_half(float p_val)
{
	uint8_t buf[2];

	encode_half(p_val, buf);
	uint16_t* p16 = (uint16_t*)buf;
	if (big_endian) {
		*p16 = BSWAP16(*p16);
	}

	put_data(buf, 2);
}

void StreamPeer::put_float(float p_val)
{
	uint8_t buf[4];

	encode_float(p_val, buf);
	if (big_endian) {
		uint32_t* p32 = (uint32_t*)buf;
		*p32 = BSWAP32(*p32);
	}

	put_data(buf, 4);
}

void StreamPeer::put_double(double p_val)
{
	uint8_t buf[8];

	encode_double(p_val, buf);
	if (big_endian) {
		uint64_t* p64 = (uint64_t*)buf;
		*p64 = BSWAP64(*p64);
	}

	put_data(buf, 8);
}

void StreamPeer::put_string(const String& p_string)
{
	CharString cs = p_string.ascii();
	put_u32(cs.length());
	put_data((const uint8_t*)cs.get_data(), cs.length());
}

void StreamPeer::put_utf8_string(const String& p_string)
{
	CharString cs = p_string.utf8();
	put_u32(cs.length());
	put_data((const uint8_t*)cs.get_data(), cs.length());
}

uint8_t StreamPeer::get_u8()
{
	uint8_t buf[1] = {};
	get_data(buf, 1);
	return buf[0];
}

int8_t StreamPeer::get_8()
{
	uint8_t buf[1] = {};
	get_data(buf, 1);
	return int8_t(buf[0]);
}

uint16_t StreamPeer::get_u16()
{
	uint8_t buf[2];
	get_data(buf, 2);

	uint16_t r = decode_uint16(buf);
	if (big_endian) {
		r = BSWAP16(r);
	}

	return r;
}

int16_t StreamPeer::get_16()
{
	uint8_t buf[2];
	get_data(buf, 2);

	uint16_t r = decode_uint16(buf);
	if (big_endian) {
		r = BSWAP16(r);
	}

	return int16_t(r);
}

uint32_t StreamPeer::get_u32()
{
	uint8_t buf[4];
	get_data(buf, 4);

	uint32_t r = decode_uint32(buf);
	if (big_endian) {
		r = BSWAP32(r);
	}

	return r;
}

int32_t StreamPeer::get_32()
{
	uint8_t buf[4];
	get_data(buf, 4);

	uint32_t r = decode_uint32(buf);
	if (big_endian) {
		r = BSWAP32(r);
	}

	return int32_t(r);
}

uint64_t StreamPeer::get_u64()
{
	uint8_t buf[8];
	get_data(buf, 8);

	uint64_t r = decode_uint64(buf);
	if (big_endian) {
		r = BSWAP64(r);
	}

	return r;
}

int64_t StreamPeer::get_64()
{
	uint8_t buf[8];
	get_data(buf, 8);

	uint64_t r = decode_uint64(buf);
	if (big_endian) {
		r = BSWAP64(r);
	}

	return int64_t(r);
}

float StreamPeer::get_half()
{
	uint8_t buf[2];
	get_data(buf, 2);

	if (big_endian) {
		uint16_t* p16 = (uint16_t*)buf;
		*p16 = BSWAP16(*p16);
	}

	return decode_half(buf);
}

float StreamPeer::get_float()
{
	uint8_t buf[4];
	get_data(buf, 4);

	if (big_endian) {
		uint32_t* p32 = (uint32_t*)buf;
		*p32 = BSWAP32(*p32);
	}

	return decode_float(buf);
}

double StreamPeer::get_double()
{
	uint8_t buf[8];
	get_data(buf, 8);

	if (big_endian) {
		uint64_t* p64 = (uint64_t*)buf;
		*p64 = BSWAP64(*p64);
	}

	return decode_double(buf);
}

String StreamPeer::get_string(int p_bytes)
{
	if (p_bytes < 0) {
		p_bytes = get_32();
	}
	ERR_FAIL_COND_V(p_bytes < 0, String());

	Vector<char> buf;
	Error err = buf.resize(p_bytes + 1);
	ERR_FAIL_COND_V(err != OK, String());
	err = get_data((uint8_t*)&buf[0], p_bytes);
	ERR_FAIL_COND_V(err != OK, String());
	buf.write[p_bytes] = 0;
	return buf.ptr();
}

String StreamPeer::get_utf8_string(int p_bytes)
{
	if (p_bytes < 0) {
		p_bytes = get_32();
	}
	ERR_FAIL_COND_V(p_bytes < 0, String());

	Vector<uint8_t> buf;
	Error err = buf.resize(p_bytes);
	ERR_FAIL_COND_V(err != OK, String());
	err = get_data(buf.ptrw(), p_bytes);
	ERR_FAIL_COND_V(err != OK, String());

	return String::utf8((const char*)buf.ptr(), buf.size());
}

#include <zlib.h>

StreamPeer::StreamPeer(Kind p_kind, Domain p_domain) : kind(p_kind)
{
	switch (kind) {
	case KIND_BUFFER:
		break;
	case KIND_GZIP:
		gzip_data = memnew(GzipData);
		break;
	case KIND_TLS:
		_tls_init();
		break;
	case KIND_SOCKET:
		sock_data = memnew(SocketData);
		sock_data->domain = p_domain;
		sock_data->sock = NetSocket::create();
		break;
	}
}

StreamPeer::~StreamPeer()
{
	if (gzip_data) {
		_gzip_close();
		memdelete(gzip_data);
		gzip_data = nullptr;
	}
	if (tls_data) {
		_tls_free();
	}
	if (sock_data) {
		disconnect_from_host();
		memdelete(sock_data);
		sock_data = nullptr;
	}
}

Error StreamPeer::put_data(const uint8_t* p_data, int p_bytes)
{
	switch (kind) {
	case KIND_BUFFER: {
		if (p_bytes <= 0 || !p_data) {
			return OK;
		}
		if (buf_data.pointer + p_bytes > buf_data.data.size()) {
			buf_data.data.resize(buf_data.pointer + p_bytes);
		}
		uint8_t* w = buf_data.data.ptrw();
		memcpy(&w[buf_data.pointer], p_data, p_bytes);
		buf_data.pointer += p_bytes;
		return OK;
	}
	case KIND_GZIP: {
		int wrote = 0;
		Error err = put_partial_data(p_data, p_bytes, wrote);
		if (err != OK) {
			return err;
		}
		ERR_FAIL_COND_V(p_bytes != wrote, ERR_OUT_OF_MEMORY);
		return OK;
	}
	case KIND_TLS:
		return _tls_put_data(p_data, p_bytes);
	case KIND_SOCKET: {
		int total = 0;
		return _socket_write(p_data, p_bytes, total, true);
	}
	}
	return ERR_UNAVAILABLE;
}

Error StreamPeer::put_partial_data(const uint8_t* p_data, int p_bytes, int& r_sent)
{
	switch (kind) {
	case KIND_BUFFER:
		r_sent = p_bytes;
		return put_data(p_data, p_bytes);
	case KIND_GZIP: {
		ERR_FAIL_NULL_V(gzip_data, ERR_UNCONFIGURED);
		ERR_FAIL_NULL_V(gzip_data->ctx, ERR_UNCONFIGURED);
		ERR_FAIL_COND_V(p_bytes < 0, ERR_INVALID_PARAMETER);

		if (gzip_data->buffer.size() < p_bytes) {
			gzip_data->buffer.resize(p_bytes);
		}

		r_sent = 0;
		while (r_sent < p_bytes && gzip_data->rb.space_left() > 1024) {
			int sent = 0;
			int to_write = 0;
			Error err = _gzip_process(gzip_data->buffer.ptrw(),
				MIN(gzip_data->buffer.size(), gzip_data->rb.space_left()), p_data + r_sent,
				p_bytes - r_sent, sent, to_write);
			if (err != OK) {
				return err;
			}
			r_sent += sent;
			if (sent == 0 && to_write == 0) {
				return OK;
			}
			if (to_write) {
				int wrote = gzip_data->rb.write(gzip_data->buffer.ptr(), to_write);
				ERR_FAIL_COND_V(wrote != to_write, ERR_BUG);
			}
		}
		return OK;
	}
	case KIND_TLS:
		return _tls_put_partial_data(p_data, p_bytes, r_sent);
	case KIND_SOCKET:
		return _socket_write(p_data, p_bytes, r_sent, false);
	}
	r_sent = 0;
	return ERR_UNAVAILABLE;
}

Error StreamPeer::get_data(uint8_t* p_buffer, int p_bytes)
{
	switch (kind) {
	case KIND_BUFFER: {
		int recv = 0;
		get_partial_data(p_buffer, p_bytes, recv);
		if (recv != p_bytes) {
			return ERR_INVALID_PARAMETER;
		}
		return OK;
	}
	case KIND_GZIP: {
		int received = 0;
		Error err = get_partial_data(p_buffer, p_bytes, received);
		if (err != OK) {
			return err;
		}
		ERR_FAIL_COND_V(p_bytes != received, ERR_UNAVAILABLE);
		return OK;
	}
	case KIND_TLS:
		return _tls_get_data(p_buffer, p_bytes);
	case KIND_SOCKET: {
		int total = 0;
		return _socket_read(p_buffer, p_bytes, total, true);
	}
	}
	return ERR_UNAVAILABLE;
}

Error StreamPeer::get_partial_data(uint8_t* p_buffer, int p_bytes, int& r_received)
{
	switch (kind) {
	case KIND_BUFFER: {
		if (!p_bytes) {
			r_received = 0;
			return OK;
		}
		if (buf_data.pointer + p_bytes > buf_data.data.size()) {
			r_received = buf_data.data.size() - buf_data.pointer;
			if (r_received <= 0) {
				r_received = 0;
				return OK;
			}
		}
		else {
			r_received = p_bytes;
		}
		const uint8_t* r = buf_data.data.ptr();
		memcpy(p_buffer, r + buf_data.pointer, r_received);
		buf_data.pointer += r_received;
		return OK;
	}
	case KIND_GZIP: {
		ERR_FAIL_NULL_V(gzip_data, ERR_UNCONFIGURED);
		ERR_FAIL_COND_V(p_bytes < 0, ERR_INVALID_PARAMETER);
		r_received = MIN(p_bytes, gzip_data->rb.data_left());
		if (r_received == 0) {
			return OK;
		}
		int received = gzip_data->rb.read(p_buffer, r_received);
		ERR_FAIL_COND_V(received != r_received, ERR_BUG);
		return OK;
	}
	case KIND_TLS:
		return _tls_get_partial_data(p_buffer, p_bytes, r_received);
	case KIND_SOCKET:
		return _socket_read(p_buffer, p_bytes, r_received, false);
	}
	r_received = 0;
	return ERR_UNAVAILABLE;
}

int StreamPeer::get_available_bytes() const
{
	switch (kind) {
	case KIND_BUFFER:
		return buf_data.data.size() - buf_data.pointer;
	case KIND_GZIP:
		return gzip_data ? gzip_data->rb.data_left() : 0;
	case KIND_TLS:
		return _tls_get_available_bytes();
	case KIND_SOCKET:
		ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), -1);
		return sock_data->sock->get_available_bytes();
	}
	return 0;
}

void StreamPeer::seek(int p_pos)
{
	ERR_FAIL_COND(p_pos < 0);
	ERR_FAIL_COND(p_pos > buf_data.data.size());
	buf_data.pointer = p_pos;
}

int StreamPeer::get_size() const { return buf_data.data.size(); }

int StreamPeer::get_position() const { return buf_data.pointer; }

void StreamPeer::resize(int p_size) { buf_data.data.resize(p_size); }

void StreamPeer::set_data_array(const Vector<uint8_t>& p_data)
{
	buf_data.data = p_data;
	buf_data.pointer = 0;
}

const Vector<uint8_t>& StreamPeer::get_data_array() const { return buf_data.data; }

void StreamPeer::clear()
{
	if (kind == KIND_GZIP && gzip_data) {
		_gzip_close();
		gzip_data->rb.clear();
		gzip_data->buffer.clear();
		return;
	}
	buf_data.data.clear();
	buf_data.pointer = 0;
}

Ref<StreamPeer> StreamPeer::duplicate() const
{
	Ref<StreamPeer> spb;
	spb.instantiate(KIND_BUFFER);
	spb->buf_data.data = buf_data.data;
	return spb;
}

void StreamPeer::accept_socket(Ref<NetSocket> p_sock, const NetSocket::Address& p_addr)
{
	ERR_FAIL_NULL(sock_data);
	sock_data->sock = p_sock;
	sock_data->sock->set_blocking_enabled(false);

	sock_data->timeout = 30;
	sock_data->status = SOCKET_STATUS_CONNECTED;
	sock_data->peer_address = p_addr;
	if (p_addr.is_unix()) {
		sock_data->domain = DOMAIN_UDS;
		sock_data->peer_path = String(p_addr.get_path().get_data());
	}
	else if (p_addr.is_inet()) {
		sock_data->domain = DOMAIN_TCP;
	}
}

Error StreamPeer::bind(int p_port, const IPAddress& p_host)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(sock_data->sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V_MSG(p_port < 0 || p_port > 65535, ERR_INVALID_PARAMETER,
		"The local port number must be between 0 and 65535 (inclusive).");

	sock_data->domain = DOMAIN_TCP;
	IP::Type ip_type = p_host.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	if (p_host.is_wildcard()) {
		ip_type = IP::TYPE_ANY;
	}
	Error err = sock_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_TCP, ip_type);
	if (err != OK) {
		return err;
	}
	sock_data->sock->set_blocking_enabled(false);
	NetSocket::Address addr(p_host, p_port);
	return sock_data->sock->bind(addr);
}

Error StreamPeer::connect_to_host(const IPAddress& p_host, int p_port)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(sock_data->status != SOCKET_STATUS_NONE, ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(!p_host.is_valid(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V_MSG(p_port < 1 || p_port > 65535, ERR_INVALID_PARAMETER,
		"The remote port number must be between 1 and 65535 (inclusive).");

	sock_data->domain = DOMAIN_TCP;
	if (!sock_data->sock->is_open()) {
		IP::Type ip_type = p_host.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
		Error err = sock_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_TCP, ip_type);
		if (err != OK) {
			return err;
		}
		sock_data->sock->set_blocking_enabled(false);
	}

	sock_data->timeout = 30;

	NetSocket::Address addr(p_host, p_port);
	Error err = sock_data->sock->connect_to_host(addr);

	if (err == OK) {
		sock_data->status = SOCKET_STATUS_CONNECTED;
	}
	else if (err == ERR_BUSY) {
		sock_data->status = SOCKET_STATUS_CONNECTING;
	}
	else {
		ERR_PRINT("Connection to remote host failed!");
		disconnect_from_host();
		return FAILED;
	}

	sock_data->peer_address = addr;
	return OK;
}

void StreamPeer::set_no_delay(bool p_enabled)
{
	ERR_FAIL_COND(!sock_data || sock_data->sock.is_null() || !sock_data->sock->is_open());
	sock_data->sock->set_tcp_no_delay_enabled(p_enabled);
}

IPAddress StreamPeer::get_connected_host() const
{
	return sock_data ? sock_data->peer_address.ip() : IPAddress();
}

int StreamPeer::get_connected_port() const
{
	return sock_data ? sock_data->peer_address.port() : 0;
}

int StreamPeer::get_local_port() const
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), 0);
	NetSocket::Address addr;
	sock_data->sock->get_socket_address(&addr);
	return addr.port();
}

Error StreamPeer::bind(const String& p_path)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(sock_data->sock->is_open(), ERR_ALREADY_IN_USE);

	sock_data->domain = DOMAIN_UDS;
	IP::Type ip_type = IP::TYPE_NONE;
	Error err = sock_data->sock->open(NetSocket::Family::UNIX, NetSocket::TYPE_NONE, ip_type);
	if (err != OK) {
		return err;
	}
	sock_data->sock->set_blocking_enabled(false);
	NetSocket::Address addr(p_path);
	return sock_data->sock->bind(addr);
}

Error StreamPeer::connect_to_path(const String& p_path)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(sock_data->sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(p_path.is_empty(), ERR_INVALID_PARAMETER);

	sock_data->domain = DOMAIN_UDS;
	if (!sock_data->sock->is_open()) {
		IP::Type ip_type = IP::TYPE_NONE;
		Error err = sock_data->sock->open(NetSocket::Family::UNIX, NetSocket::TYPE_NONE, ip_type);
		if (err != OK) {
			return err;
		}
		sock_data->sock->set_blocking_enabled(false);
	}

	sock_data->timeout = 30;
	NetSocket::Address addr(p_path);
	Error err = sock_data->sock->connect_to_host(addr);

	if (err == OK) {
		sock_data->status = SOCKET_STATUS_CONNECTED;
	}
	else if (err == ERR_BUSY) {
		sock_data->status = SOCKET_STATUS_CONNECTING;
	}
	else {
		ERR_PRINT("Connection to remote host failed!");
		disconnect_from_host();
		return FAILED;
	}

	sock_data->peer_address = addr;
	sock_data->peer_path = p_path;
	return OK;
}

String StreamPeer::get_connected_path() const
{
	return sock_data ? String(sock_data->peer_address.get_path().get_data()) : String();
}

Error StreamPeer::poll_socket()
{
	ERR_FAIL_NULL_V(sock_data, ERR_UNCONFIGURED);
	if (sock_data->status == SOCKET_STATUS_CONNECTED) {
		Error err = sock_data->sock->poll(NetSocket::POLL_TYPE_IN, 0);
		if (err == OK) {
			if (sock_data->sock->get_available_bytes() == 0) {
				disconnect_from_host();
				return OK;
			}
		}
		err = sock_data->sock->poll(NetSocket::POLL_TYPE_IN_OUT, 0);
		if (err != OK && err != ERR_BUSY) {
			disconnect_from_host();
			sock_data->status = SOCKET_STATUS_ERROR;
			return err;
		}
		return OK;
	}
	else if (sock_data->status != SOCKET_STATUS_CONNECTING) {
		return OK;
	}

	Error err = sock_data->sock->connect_to_host(sock_data->peer_address);
	if (err == OK) {
		sock_data->status = SOCKET_STATUS_CONNECTED;
		return OK;
	}
	else if (err == ERR_BUSY) {
		if (OS::get_ticks_msec() > sock_data->timeout) {
			disconnect_from_host();
			sock_data->status = SOCKET_STATUS_ERROR;
			return ERR_CONNECTION_ERROR;
		}
		return OK;
	}

	disconnect_from_host();
	sock_data->status = SOCKET_STATUS_ERROR;
	return ERR_CONNECTION_ERROR;
}

Error StreamPeer::poll()
{
	if (kind == KIND_TLS) {
		poll_tls();
		return OK;
	}
	if (kind == KIND_SOCKET) {
		return poll_socket();
	}
	return OK;
}

Error StreamPeer::_socket_write(const uint8_t* p_data, int p_bytes, int& r_sent, bool p_block)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null(), ERR_UNAVAILABLE);
	if (sock_data->status != SOCKET_STATUS_CONNECTED) {
		return FAILED;
	}

	int data_to_send = p_bytes;
	const uint8_t* offset = p_data;
	int total_sent = 0;

	while (data_to_send) {
		int sent_amount = 0;
		Error err = sock_data->sock->send(offset, data_to_send, sent_amount);
		if (err != OK) {
			if (err != ERR_BUSY) {
				disconnect_from_host();
				return FAILED;
			}
			if (!p_block) {
				r_sent = total_sent;
				return OK;
			}
			err = sock_data->sock->poll(NetSocket::POLL_TYPE_OUT, -1);
			if (err != OK) {
				disconnect_from_host();
				return FAILED;
			}
		}
		else {
			data_to_send -= sent_amount;
			offset += sent_amount;
			total_sent += sent_amount;
		}
	}

	r_sent = total_sent;
	return OK;
}

Error StreamPeer::_socket_read(uint8_t* p_buffer, int p_bytes, int& r_received, bool p_block)
{
	ERR_FAIL_COND_V(!sock_data, FAILED);
	if (sock_data->status != SOCKET_STATUS_CONNECTED) {
		return FAILED;
	}

	int to_read = p_bytes;
	int total_read = 0;
	r_received = 0;

	while (to_read) {
		int read = 0;
		Error err = sock_data->sock->recv(p_buffer + total_read, to_read, read);
		if (err != OK) {
			if (err != ERR_BUSY) {
				disconnect_from_host();
				return FAILED;
			}
			if (!p_block) {
				r_received = total_read;
				return OK;
			}
			err = sock_data->sock->poll(NetSocket::POLL_TYPE_IN, -1);
			if (err != OK) {
				disconnect_from_host();
				return FAILED;
			}
		}
		else if (read == 0) {
			disconnect_from_host();
			r_received = total_read;
			return ERR_FILE_EOF;
		}
		else {
			to_read -= read;
			total_read += read;
			if (!p_block) {
				r_received = total_read;
				return OK;
			}
		}
	}

	r_received = total_read;
	return OK;
}

StreamPeer::SocketStatus StreamPeer::get_socket_status() const
{
	return sock_data ? sock_data->status : SOCKET_STATUS_NONE;
}

void StreamPeer::disconnect_from_host()
{
	if (!sock_data) {
		return;
	}
	if (sock_data->sock.is_valid() && sock_data->sock->is_open()) {
		sock_data->sock->close();
	}
	sock_data->timeout = 0;
	sock_data->status = SOCKET_STATUS_NONE;
	sock_data->peer_address = NetSocket::Address();
	sock_data->peer_path = String();
}

Error StreamPeer::wait(NetSocket::PollType p_type, int p_timeout)
{
	ERR_FAIL_COND_V(!sock_data || sock_data->sock.is_null() || !sock_data->sock->is_open(), ERR_UNAVAILABLE);
	return sock_data->sock->poll(p_type, p_timeout);
}

void StreamPeer::_gzip_close()
{
	if (gzip_data && gzip_data->ctx) {
		z_stream* strm = (z_stream*)gzip_data->ctx;
		if (gzip_data->compressing) {
			deflateEnd(strm);
		}
		else {
			inflateEnd(strm);
		}
		memfree(strm);
		gzip_data->ctx = nullptr;
	}
}

Error StreamPeer::start_compression(bool p_is_deflate, int p_buffer_size)
{
	return _gzip_start(true, p_is_deflate, p_buffer_size);
}

Error StreamPeer::start_decompression(bool p_is_deflate, int p_buffer_size)
{
	return _gzip_start(false, p_is_deflate, p_buffer_size);
}

Error StreamPeer::_gzip_start(bool p_compress, bool p_is_deflate, int p_buffer_size)
{
	ERR_FAIL_NULL_V(gzip_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(gzip_data->ctx != nullptr, ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V_MSG(p_buffer_size <= 0, ERR_INVALID_PARAMETER,
		"Invalid buffer size. It should be a positive integer.");
	clear();
	gzip_data->compressing = p_compress;
	gzip_data->rb.resize(Math::nearest_shift(uint32_t(p_buffer_size - 1)));
	gzip_data->buffer.resize(1024);

	gzip_data->ctx = memalloc(sizeof(z_stream));
	z_stream& strm = *(z_stream*)gzip_data->ctx;
	strm.next_in = Z_NULL;
	strm.avail_in = 0;
	strm.zalloc = zipio_alloc;
	strm.zfree = zipio_free;
	strm.opaque = Z_NULL;
	int window_bits = p_is_deflate ? 15 : (15 + 16);
	int err = Z_OK;
	int level = Z_DEFAULT_COMPRESSION;
	if (gzip_data->compressing) {
		err = deflateInit2(&strm, level, Z_DEFLATED, window_bits, 8, Z_DEFAULT_STRATEGY);
	}
	else {
		err = inflateInit2(&strm, window_bits);
	}
	ERR_FAIL_COND_V(err != Z_OK, FAILED);
	return OK;
}

Error StreamPeer::_gzip_process(uint8_t* p_dst, int p_dst_size, const uint8_t* p_src,
	int p_src_size, int& r_consumed, int& r_out, bool p_close)
{
	ERR_FAIL_COND_V(!gzip_data || !gzip_data->ctx, ERR_UNCONFIGURED);
	z_stream& strm = *(z_stream*)gzip_data->ctx;
	strm.avail_in = p_src_size;
	strm.avail_out = p_dst_size;
	strm.next_in = (Bytef*)p_src;
	strm.next_out = (Bytef*)p_dst;
	int flush = p_close ? Z_FINISH : Z_NO_FLUSH;
	if (gzip_data->compressing) {
		int err = deflate(&strm, flush);
		ERR_FAIL_COND_V(err != (p_close ? Z_STREAM_END : Z_OK), FAILED);
	}
	else {
		int err = inflate(&strm, flush);
		ERR_FAIL_COND_V(err != Z_OK && err != Z_STREAM_END, FAILED);
	}
	r_out = p_dst_size - strm.avail_out;
	r_consumed = p_src_size - strm.avail_in;
	return OK;
}

Error StreamPeer::finish()
{
	ERR_FAIL_COND_V(!gzip_data || !gzip_data->ctx || !gzip_data->compressing, ERR_UNAVAILABLE);
	if (gzip_data->buffer.size() < get_available_bytes()) {
		gzip_data->buffer.resize(get_available_bytes());
	}
	int consumed = 0;
	int to_write = 0;
	Error err = _gzip_process(
		gzip_data->buffer.ptrw(), gzip_data->buffer.size(), nullptr, 0, consumed, to_write, true);
	if (err != OK) {
		return err;
	}
	int wrote = gzip_data->rb.write(gzip_data->buffer.ptr(), to_write);
	ERR_FAIL_COND_V(wrote != to_write, ERR_OUT_OF_MEMORY);
	return OK;
}

#ifndef MODULE_MBEDTLS_ENABLED

void StreamPeer::poll_tls() {}
Error StreamPeer::accept_stream(Ref<StreamPeer> p_base, Ref<TLSOptions> p_options)
{
	return ERR_UNAVAILABLE;
}
Error StreamPeer::connect_to_stream(
	Ref<StreamPeer> p_base, const String& p_common_name, Ref<TLSOptions> p_options)
{
	return ERR_UNAVAILABLE;
}
StreamPeer::TlsStatus StreamPeer::get_tls_status() const { return TLS_STATUS_DISCONNECTED; }
Ref<StreamPeer> StreamPeer::get_stream() const { return Ref<StreamPeer>(); }
void StreamPeer::disconnect_from_stream() {}

Error StreamPeer::_tls_put_data(const uint8_t* p_data, int p_bytes) { return ERR_UNAVAILABLE; }
Error StreamPeer::_tls_put_partial_data(const uint8_t* p_data, int p_bytes, int& r_sent)
{
	r_sent = 0;
	return ERR_UNAVAILABLE;
}
Error StreamPeer::_tls_get_data(uint8_t* p_buffer, int p_bytes) { return ERR_UNAVAILABLE; }
Error StreamPeer::_tls_get_partial_data(uint8_t* p_buffer, int p_bytes, int& r_received)
{
	r_received = 0;
	return ERR_UNAVAILABLE;
}
int StreamPeer::_tls_get_available_bytes() const { return 0; }

StreamPeer* StreamPeer::create_tls(bool p_notify_postinitialize) { return nullptr; }
bool StreamPeer::is_tls_available() { return false; }

void StreamPeer::_tls_init() {}
void StreamPeer::_tls_free() {}

#endif // !MODULE_MBEDTLS_ENABLED

// ---------------------------------------------------------------------------
// SocketServer
// ---------------------------------------------------------------------------

Error SocketServer::_listen(const NetSocket::Address& p_addr)
{
	DEV_ASSERT(_sock.is_valid());
	DEV_ASSERT(_sock->is_open());

	_sock->set_blocking_enabled(false);
	Error err = _sock->bind(p_addr);

	if (err != OK) {
		_sock->close();
		return ERR_ALREADY_IN_USE;
	}

	err = _sock->listen(MAX_PENDING_CONNECTIONS);

	if (err != OK) {
		_sock->close();
		return FAILED;
	}
	return OK;
}

Error SocketServer::listen(uint16_t p_port, const IPAddress& p_bind_address)
{
	ERR_FAIL_COND_V(_sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(_sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(
		!p_bind_address.is_valid() && !p_bind_address.is_wildcard(), ERR_INVALID_PARAMETER);

	domain = StreamPeer::DOMAIN_TCP;
	IP::Type ip_type = IP::TYPE_ANY;

	// If the bind address is valid use its type as the socket type
	if (p_bind_address.is_valid()) {
		ip_type = p_bind_address.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	}

	Error err = _sock->open(NetSocket::Family::INET, NetSocket::TYPE_TCP, ip_type);

	ERR_FAIL_COND_V(err != OK, ERR_CANT_CREATE);

	_sock->set_reuse_address_enabled(true);

	return _listen(NetSocket::Address(p_bind_address, p_port));
}

Error SocketServer::listen_path(const String& p_path)
{
	ERR_FAIL_COND_V(_sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(_sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(p_path.is_empty(), ERR_INVALID_PARAMETER);

	domain = StreamPeer::DOMAIN_UDS;
	IP::Type ip_type = IP::TYPE_NONE;
	Error err = _sock->open(NetSocket::Family::UNIX, NetSocket::TYPE_NONE, ip_type);
	ERR_FAIL_COND_V(err != OK, ERR_CANT_CREATE);

	return _listen(NetSocket::Address(p_path));
}

int SocketServer::get_local_port() const
{
	NetSocket::Address addr;
	_sock->get_socket_address(&addr);
	return addr.port();
}

bool SocketServer::is_listening() const
{
	ERR_FAIL_COND_V(_sock.is_null(), false);

	return _sock->is_open();
}

bool SocketServer::is_connection_available() const
{
	ERR_FAIL_COND_V(_sock.is_null(), false);

	if (!_sock->is_open()) {
		return false;
	}

	Error err = _sock->poll(NetSocket::POLL_TYPE_IN, 0);
	return (err == OK);
}

Ref<StreamPeer> SocketServer::take_connection()
{
	Ref<StreamPeer> conn;
	if (!is_connection_available()) {
		return conn;
	}

	NetSocket::Address addr;
	Ref<NetSocket> ns = _sock->accept(addr);
	if (ns.is_null()) {
		return conn;
	}

	conn.instantiate(StreamPeer::KIND_SOCKET, domain);
	conn->accept_socket(ns, addr);
	return conn;
}

void SocketServer::stop()
{
	if (_sock.is_valid()) {
		_sock->close();
	}
}

SocketServer::SocketServer() : _sock(NetSocket::create()) {}

SocketServer::~SocketServer() { stop(); }

// ---------------------------------------------------------------------------
// HTTPClient
// ---------------------------------------------------------------------------

const char* HTTPClient::_methods[METHOD_MAX] = {
	"GET", "HEAD", "POST", "PUT", "DELETE", "OPTIONS", "TRACE", "CONNECT", "PATCH"};

Ref<HTTPClient> HTTPClient::create(bool p_notify_postinitialize)
{
#ifdef WEB_ENABLED
	if (_create) {
		return Ref<HTTPClient>(_create(p_notify_postinitialize));
	}
	return Ref<HTTPClient>();
#else
	(void)p_notify_postinitialize;
	return Ref<HTTPClient>(memnew(HTTPClient));
#endif
}

Error HTTPClient::_request_raw(Method p_method, const String& p_url,
	const Vector<String>& p_headers, const Vector<uint8_t>& p_body)
{
	int size = p_body.size();
	return request(p_method, p_url, p_headers, size > 0 ? p_body.ptr() : nullptr, size);
}

Error HTTPClient::_request(
	Method p_method, const String& p_url, const Vector<String>& p_headers, const String& p_body)
{
	CharString body_utf8 = p_body.utf8();
	int size = body_utf8.length();
	return request(p_method, p_url, p_headers,
		size > 0 ? (const uint8_t*)body_utf8.get_data() : nullptr, size);
}

Error HTTPClient::verify_headers(const Vector<String>& p_headers)
{
	for (int i = 0; i < p_headers.size(); i++) {
		String sanitized = p_headers[i].strip_edges();
		ERR_FAIL_COND_V_MSG(sanitized.is_empty(), ERR_INVALID_PARAMETER,
			vformat("Invalid HTTP header at index %d: empty.", i));
		ERR_FAIL_COND_V_MSG(sanitized.find_char(':') < 1, ERR_INVALID_PARAMETER,
			vformat("Invalid HTTP header at index %d: String must contain header-value pair, "
					"delimited by ':', but was: '%s'.",
				i, p_headers[i]));
	}

	return OK;
}

Vector<String> HTTPClient::_get_response_headers()
{
	List<String> rh;
	get_response_headers(&rh);
	Vector<String> ret;
	ret.resize(rh.size());
	int idx = 0;
	for (const String& E : rh) {
		ret.set(idx++, E);
	}

	return ret;
}

#ifdef WEB_ENABLED

void HTTPClient::set_http_proxy(const String& p_host, int p_port)
{
	WARN_PRINT("HTTP proxy feature is not available");
}

void HTTPClient::set_https_proxy(const String& p_host, int p_port)
{
	WARN_PRINT("HTTPS proxy feature is not available");
}

#else

Error HTTPClient::connect_to_host(const String& p_host, int p_port, Ref<TLSOptions> p_options)
{
	close();

	conn_port = p_port;
	conn_host = p_host;
	tls_options = p_options;

	String host_lower = conn_host.to_lower();
	if (host_lower.begins_with("http://")) {
		conn_host = conn_host.substr(7);
		tls_options.unref();
	}
	else if (host_lower.begins_with("https://")) {
		if (tls_options.is_null()) {
			tls_options = TLSOptions::client();
		}
		conn_host = conn_host.substr(8);
	}

	ERR_FAIL_COND_V(tls_options.is_valid() && tls_options->is_server(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V_MSG(tls_options.is_valid() && !StreamPeer::is_tls_available(), ERR_UNAVAILABLE,
		"HTTPS is not available in this build.");
	ERR_FAIL_COND_V(conn_host.length() < HOST_MIN_LEN, ERR_INVALID_PARAMETER);

	if (conn_port < 0) {
		if (tls_options.is_valid()) {
			conn_port = PORT_HTTPS;
		}
		else {
			conn_port = PORT_HTTP;
		}
	}

	connection = tcp_connection;

	if (tls_options.is_valid() && https_proxy_port != -1) {
		proxy_client.instantiate(); // Needs proxy negotiation.
		server_host = https_proxy_host;
		server_port = https_proxy_port;
	}
	else if (tls_options.is_null() && http_proxy_port != -1) {
		server_host = http_proxy_host;
		server_port = http_proxy_port;
	}
	else {
		server_host = conn_host;
		server_port = conn_port;
	}

	if (server_host.is_valid_ip_address()) {
		// Host contains valid IP.
		Error err = tcp_connection->connect_to_host(IPAddress(server_host), server_port);
		if (err) {
			status = STATUS_CANT_CONNECT;
			return err;
		}

		status = STATUS_CONNECTING;
	}
	else {
		// Host contains hostname and needs to be resolved to IP.
		resolving = IP::resolve_hostname_queue_item(server_host);
		if (resolving == IP::RESOLVER_INVALID_ID) {
			status = STATUS_CANT_RESOLVE;
			return ERR_CANT_RESOLVE;
		}
		status = STATUS_RESOLVING;
	}

	return OK;
}

void HTTPClient::set_connection(const Ref<StreamPeer>& p_connection)
{
	ERR_FAIL_COND_MSG(
		p_connection.is_null(), "Connection is not a reference to a valid StreamPeer object.");

	if (connection == p_connection) {
		return;
	}

	close();
	connection = p_connection;
	status = STATUS_CONNECTED;
}

Ref<StreamPeer> HTTPClient::get_connection() const { return connection; }

static bool _check_request_url(HTTPClient::Method p_method, const String& p_url)
{
	switch (p_method) {
	case HTTPClient::METHOD_CONNECT: {
		// Authority in host:port format, as in RFC7231.
		int pos = p_url.find_char(':');
		return 0 < pos && pos < p_url.length() - 1;
	}
	case HTTPClient::METHOD_OPTIONS: {
		if (p_url == "*") {
			return true;
		}
		[[fallthrough]];
	}
	default:
		// Absolute path or absolute URL.
		return p_url.begins_with("/") || p_url.begins_with("http://") ||
			   p_url.begins_with("https://");
	}
}

Error HTTPClient::request(Method p_method, const String& p_url, const Vector<String>& p_headers,
	const uint8_t* p_body, int p_body_size)
{
	ERR_FAIL_INDEX_V(p_method, METHOD_MAX, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(!_check_request_url(p_method, p_url), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(status != STATUS_CONNECTED, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(connection.is_null(), ERR_INVALID_DATA);

	Error err = verify_headers(p_headers);
	if (err) {
		return err;
	}

	String uri = p_url;
	if (tls_options.is_null() && http_proxy_port != -1) {
		uri = vformat("http://%s:%d%s", conn_host, conn_port, p_url);
	}

	String req_str = String(_methods[p_method]) + " " + uri + " HTTP/1.1\r\n";
	bool add_host = true;
	bool add_clen = p_body_size > 0;
	bool add_uagent = true;
	bool add_accept = true;
	for (int i = 0; i < p_headers.size(); i++) {
		req_str += p_headers[i] + "\r\n";
		if (add_host && p_headers[i].findn("Host:") == 0) {
			add_host = false;
		}
		if (add_clen && p_headers[i].findn("Content-Length:") == 0) {
			add_clen = false;
		}
		if (add_uagent && p_headers[i].findn("User-Agent:") == 0) {
			add_uagent = false;
		}
		if (add_accept && p_headers[i].findn("Accept:") == 0) {
			add_accept = false;
		}
	}
	if (add_host) {
		if ((tls_options.is_valid() && conn_port == PORT_HTTPS) ||
			(tls_options.is_null() && conn_port == PORT_HTTP)) {
			// Don't append the standard ports.
			req_str += "Host: " + conn_host + "\r\n";
		}
		else {
			req_str += "Host: " + conn_host + ":" + itos(conn_port) + "\r\n";
		}
	}
	if (add_clen) {
		req_str += "Content-Length: " + itos(p_body_size) + "\r\n";
	}
	if (add_uagent) {
		req_str += "User-Agent: GodotEngine/" + String(VLTR_VERSION_FULL_BUILD) + " (" +
				   OS::get_name() + ")\r\n";
	}
	if (add_accept) {
		req_str += "Accept: */*\r\n";
	}
	req_str += "\r\n";
	CharString cs = req_str.utf8();

	request_buffer->clear();
	request_buffer->put_data((const uint8_t*)cs.get_data(), cs.length());
	if (p_body_size > 0) {
		request_buffer->put_data(p_body, p_body_size);
	}
	request_buffer->seek(0);

	status = STATUS_REQUESTING;
	head_request = p_method == METHOD_HEAD;

	return OK;
}

bool HTTPClient::has_response() const { return response_headers.size() != 0; }

bool HTTPClient::is_response_chunked() const { return chunked; }

int HTTPClient::get_response_code() const { return response_num; }

Error HTTPClient::get_response_headers(List<String>* r_response)
{
	if (!response_headers.size()) {
		return ERR_INVALID_PARAMETER;
	}

	for (int i = 0; i < response_headers.size(); i++) {
		r_response->push_back(response_headers[i]);
	}

	response_headers.clear();

	return OK;
}

void HTTPClient::close()
{
	if (tcp_connection->get_socket_status() != StreamPeer::SOCKET_STATUS_NONE) {
		tcp_connection->disconnect_from_host();
	}

	connection.unref();
	proxy_client.unref();
	status = STATUS_DISCONNECTED;
	head_request = false;
	if (resolving != IP::RESOLVER_INVALID_ID) {
		IP::erase_resolve_item(resolving);
		resolving = IP::RESOLVER_INVALID_ID;
	}
	response_headers.clear();
	response_str.clear();
	request_buffer->clear();
	body_size = -1;
	body_left = 0;
	chunk_left = 0;
	chunk_trailer_part = false;
	read_until_eof = false;
	response_num = 0;
	handshaking = false;
}

Error HTTPClient::poll()
{
	if (tcp_connection.is_valid()) {
		tcp_connection->poll();
	}
	switch (status) {
	case STATUS_RESOLVING: {
		ERR_FAIL_COND_V(resolving == IP::RESOLVER_INVALID_ID, ERR_BUG);

		IP::ResolverStatus rstatus = IP::get_resolve_item_status(resolving);
		switch (rstatus) {
		case IP::RESOLVER_STATUS_WAITING:
			return OK; // Still resolving.

		case IP::RESOLVER_STATUS_DONE: {
			IP::erase_resolve_item(resolving);
			resolving = IP::RESOLVER_INVALID_ID;

			Error err = ERR_BUG; // Should be at least one entry.
			if (err) {
				status = STATUS_CANT_CONNECT;
				return err;
			}

			status = STATUS_CONNECTING;
		} break;
		case IP::RESOLVER_STATUS_NONE:
		case IP::RESOLVER_STATUS_ERROR: {
			IP::erase_resolve_item(resolving);
			resolving = IP::RESOLVER_INVALID_ID;
			close();
			status = STATUS_CANT_RESOLVE;
			return ERR_CANT_RESOLVE;
		} break;
		}
	} break;
	case STATUS_CONNECTING: {
		StreamPeer::SocketStatus s = tcp_connection->get_socket_status();
		switch (s) {
		case StreamPeer::SOCKET_STATUS_CONNECTING: {
			return OK;
		} break;
		case StreamPeer::SOCKET_STATUS_CONNECTED: {
			if (tls_options.is_valid() && proxy_client.is_valid()) {
				Error err = proxy_client->poll();
				if (err == ERR_UNCONFIGURED) {
					proxy_client->set_connection(tcp_connection);
					const Vector<String> headers;
					err = proxy_client->request(METHOD_CONNECT,
						vformat("%s:%d", conn_host, conn_port), headers, nullptr, 0);
					if (err != OK) {
						status = STATUS_CANT_CONNECT;
						return err;
					}
				}
				else if (err != OK) {
					status = STATUS_CANT_CONNECT;
					return err;
				}
				switch (proxy_client->get_status()) {
				case STATUS_REQUESTING: {
					return OK;
				} break;
				case STATUS_BODY: {
					proxy_client->read_response_body_chunk();
					return OK;
				} break;
				case STATUS_CONNECTED: {
					if (proxy_client->get_response_code() != RESPONSE_OK) {
						status = STATUS_CANT_CONNECT;
						return ERR_CANT_CONNECT;
					}
					proxy_client.unref();
					return OK;
				}
				case STATUS_DISCONNECTED:
				case STATUS_RESOLVING:
				case STATUS_CONNECTING: {
					status = STATUS_CANT_CONNECT;
					ERR_FAIL_V(ERR_BUG);
				} break;
				default: {
					status = STATUS_CANT_CONNECT;
					return ERR_CANT_CONNECT;
				} break;
				}
			}
			else if (tls_options.is_valid()) {
				Ref<StreamPeer> tls_conn;
				if (!handshaking) {
					// Connect the TLS StreamPeer and start handshaking.
					tls_conn = Ref<StreamPeer>(StreamPeer::create_tls());
					Error err = tls_conn->connect_to_stream(tcp_connection, conn_host, tls_options);
					if (err != OK) {
						close();
						status = STATUS_TLS_HANDSHAKE_ERROR;
						return ERR_CANT_CONNECT;
					}
					connection = tls_conn;
					handshaking = true;
				}
				else {
					if (connection.is_null() || connection->get_kind() != StreamPeer::KIND_TLS) {
						close();
						status = STATUS_TLS_HANDSHAKE_ERROR;
						return ERR_CANT_CONNECT;
					}
					tls_conn = connection;
					tls_conn->poll_tls();
				}

				if (tls_conn->get_tls_status() == StreamPeer::TLS_STATUS_CONNECTED) {
					handshaking = false;
					status = STATUS_CONNECTED;
					return OK;
				}
				else if (tls_conn->get_tls_status() != StreamPeer::TLS_STATUS_HANDSHAKING) {
					close();
					status = STATUS_TLS_HANDSHAKE_ERROR;
					return ERR_CANT_CONNECT;
				}
			}
			else {
				status = STATUS_CONNECTED;
			}
			return OK;
		} break;
		case StreamPeer::SOCKET_STATUS_ERROR:
		case StreamPeer::SOCKET_STATUS_NONE: {
			Error err = ERR_CANT_CONNECT;
			close();
			status = STATUS_CANT_CONNECT;
			return err;
		} break;
		}
	} break;
	case STATUS_BODY:
	case STATUS_CONNECTED: {
		if (tls_options.is_valid()) {
			Ref<StreamPeer> tmp = connection;
			if (tmp.is_null() || tmp->get_kind() != StreamPeer::KIND_TLS) {
				status = STATUS_CONNECTION_ERROR;
				return ERR_CONNECTION_ERROR;
			}
			tmp->poll_tls();
			if (tmp->get_tls_status() != StreamPeer::TLS_STATUS_CONNECTED) {
				status = STATUS_CONNECTION_ERROR;
				return ERR_CONNECTION_ERROR;
			}
		}
		else if (tcp_connection->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED) {
			status = STATUS_CONNECTION_ERROR;
			return ERR_CONNECTION_ERROR;
		}
		// Connection established, requests can now be made.
		return OK;
	} break;
	case STATUS_REQUESTING: {
		if (request_buffer->get_available_bytes()) {
			int avail = request_buffer->get_available_bytes();
			int pos = request_buffer->get_position();
			const Vector<uint8_t> data = request_buffer->get_data_array();
			int wrote = 0;
			Error err;
			if (blocking) {
				err = connection->put_data(data.ptr() + pos, avail);
				wrote += avail;
			}
			else {
				err = connection->put_partial_data(data.ptr() + pos, avail, wrote);
			}
			if (err != OK) {
				close();
				status = STATUS_CONNECTION_ERROR;
				return ERR_CONNECTION_ERROR;
			}
			pos += wrote;
			request_buffer->seek(pos);
			if (avail - wrote > 0) {
				return OK;
			}
			request_buffer->clear();
		}
		while (true) {
			uint8_t byte;
			int rec = 0;
			Error err = _get_http_data(&byte, 1, rec);
			if (err != OK) {
				close();
				status = STATUS_CONNECTION_ERROR;
				return ERR_CONNECTION_ERROR;
			}

			if (rec == 0) {
				return OK; // Still requesting, keep trying!
			}

			response_str.push_back(byte);
			int rs = response_str.size();
			if ((rs >= 2 && response_str[rs - 2] == '\n' && response_str[rs - 1] == '\n') ||
				(rs >= 4 && response_str[rs - 4] == '\r' && response_str[rs - 3] == '\n' &&
					response_str[rs - 2] == '\r' && response_str[rs - 1] == '\n')) {
				// End of response, parse.
				response_str.push_back(0);
				String response =
					String::utf8((const char*)response_str.ptr(), response_str.size());
				Vector<String> responses = response.split("\n");
				body_size = -1;
				chunked = false;
				body_left = 0;
				chunk_left = 0;
				chunk_trailer_part = false;
				read_until_eof = false;
				response_str.clear();
				response_headers.clear();
				response_num = RESPONSE_OK;

				// Per the HTTP 1.1 spec, keep-alive is the default.
				// Not following that specification breaks standard implementations.
				// Broken web servers should be fixed.
				bool keep_alive = true;

				for (int i = 0; i < responses.size(); i++) {
					String header = responses[i].strip_edges();
					String s = header.to_lower();
					if (s.length() == 0) {
						continue;
					}
					if (s.begins_with("content-length:")) {
						body_size = s.substr(s.find_char(':') + 1).strip_edges().to_int();
						body_left = body_size;
					}
					else if (s.begins_with("transfer-encoding:")) {
						String encoding = header.substr(header.find_char(':') + 1).strip_edges();
						if (encoding == "chunked") {
							chunked = true;
						}
					}
					else if (s.begins_with("connection: close")) {
						keep_alive = false;
					}

					if (i == 0 && responses[i].begins_with("HTTP")) {
						String num = responses[i].get_slicec(' ', 1);
						response_num = num.to_int();
					}
					else {
						response_headers.push_back(header);
					}
				}

				// This is a HEAD request, we won't receive anything.
				if (head_request) {
					body_size = 0;
					body_left = 0;
				}

				if (body_size != -1 || chunked) {
					status = STATUS_BODY;
				}
				else if (!keep_alive) {
					read_until_eof = true;
					status = STATUS_BODY;
				}
				else {
					status = STATUS_CONNECTED;
				}
				return OK;
			}
		}
	} break;
	case STATUS_DISCONNECTED: {
		return ERR_UNCONFIGURED;
	} break;
	case STATUS_CONNECTION_ERROR:
	case STATUS_TLS_HANDSHAKE_ERROR: {
		return ERR_CONNECTION_ERROR;
	} break;
	case STATUS_CANT_CONNECT: {
		return ERR_CANT_CONNECT;
	} break;
	case STATUS_CANT_RESOLVE: {
		return ERR_CANT_RESOLVE;
	} break;
	}

	return OK;
}

int64_t HTTPClient::get_response_body_length() const { return body_size; }

Vector<uint8_t> HTTPClient::read_response_body_chunk()
{
	ERR_FAIL_COND_V(status != STATUS_BODY, Vector<uint8_t>());

	Vector<uint8_t> ret;
	Error err = OK;

	if (chunked) {
		while (true) {
			if (chunk_trailer_part) {
				// We need to consume the trailer part too or keep-alive will break.
				uint8_t b;
				int rec = 0;
				err = _get_http_data(&b, 1, rec);

				if (rec == 0) {
					break;
				}

				chunk.push_back(b);
				int cs = chunk.size();
				if ((cs >= 2 && chunk[cs - 2] == '\r' && chunk[cs - 1] == '\n')) {
					if (cs == 2) {
						// Finally over.
						chunk_trailer_part = false;
						status = STATUS_CONNECTED;
						chunk.clear();
						break;
					}
					else {
						// We do not process nor return the trailer data.
						chunk.clear();
					}
				}
			}
			else if (chunk_left == 0) {
				// Reading length.
				uint8_t b;
				int rec = 0;
				err = _get_http_data(&b, 1, rec);

				if (rec == 0) {
					break;
				}

				chunk.push_back(b);

				if (chunk.size() > 32) {
					ERR_PRINT("HTTP Invalid chunk hex len");
					status = STATUS_CONNECTION_ERROR;
					break;
				}

				if (chunk.size() > 2 && chunk[chunk.size() - 2] == '\r' &&
					chunk[chunk.size() - 1] == '\n') {
					int len = 0;
					for (int i = 0; i < chunk.size() - 2; i++) {
						char c = chunk[i];
						int v = 0;
						if (is_digit(c)) {
							v = c - '0';
						}
						else if (c >= 'a' && c <= 'f') {
							v = c - 'a' + 10;
						}
						else if (c >= 'A' && c <= 'F') {
							v = c - 'A' + 10;
						}
						else {
							ERR_PRINT("HTTP Chunk len not in hex!!");
							status = STATUS_CONNECTION_ERROR;
							break;
						}
						len <<= 4;
						len |= v;
						if (len > (1 << 24)) {
							ERR_PRINT("HTTP Chunk too big!! >16mb");
							status = STATUS_CONNECTION_ERROR;
							break;
						}
					}

					if (len == 0) {
						// End reached!
						chunk_trailer_part = true;
						chunk.clear();
						break;
					}

					chunk_left = len + 2;
					chunk.resize(chunk_left);
				}
			}
			else {
				int rec = 0;
				err = _get_http_data(&chunk.write[chunk.size() - chunk_left], chunk_left, rec);
				if (rec == 0) {
					break;
				}
				chunk_left -= rec;

				if (chunk_left == 0) {
					const int chunk_size = chunk.size();
					if (chunk[chunk_size - 2] != '\r' || chunk[chunk_size - 1] != '\n') {
						ERR_PRINT("HTTP Invalid chunk terminator (not \\r\\n)");
						status = STATUS_CONNECTION_ERROR;
						break;
					}

					ret.resize(chunk_size - 2);
					uint8_t* w = ret.ptrw();
					memcpy(w, chunk.ptr(), chunk_size - 2);
					chunk.clear();
				}

				break;
			}
		}
	}
	else {
		int to_read = !read_until_eof ? MIN(body_left, read_chunk_size) : read_chunk_size;
		ret.resize(to_read);
		int _offset = 0;
		while (to_read > 0) {
			int rec = 0;
			{
				uint8_t* w = ret.ptrw();
				err = _get_http_data(w + _offset, to_read, rec);
			}
			if (rec <= 0) { // Ended up reading less.
				ret.resize(_offset);
				break;
			}
			else {
				_offset += rec;
				to_read -= rec;
				if (!read_until_eof) {
					body_left -= rec;
				}
			}
			if (err != OK) {
				ret.resize(_offset);
				break;
			}
		}
	}

	if (err != OK) {
		close();

		if (err == ERR_FILE_EOF) {
			status = STATUS_DISCONNECTED; // Server disconnected.
		}
		else {
			status = STATUS_CONNECTION_ERROR;
		}
	}
	else if (body_left == 0 && !chunked && !read_until_eof) {
		status = STATUS_CONNECTED;
	}

	return ret;
}

HTTPClient::Status HTTPClient::get_status() const { return status; }

void HTTPClient::set_blocking_mode(bool p_enable) { blocking = p_enable; }

bool HTTPClient::is_blocking_mode_enabled() const { return blocking; }

Error HTTPClient::_get_http_data(uint8_t* p_buffer, int p_bytes, int& r_received)
{
	if (blocking) {
		// We can't use StreamPeer.get_data, since when reaching EOF we will get an
		// error without knowing how many bytes we received.
		Error err = ERR_FILE_EOF;
		int read = 0;
		int left = p_bytes;
		r_received = 0;
		while (left > 0) {
			err = connection->get_partial_data(p_buffer + r_received, left, read);
			if (err == OK) {
				r_received += read;
			}
			else if (err == ERR_FILE_EOF) {
				r_received += read;
				return err;
			}
			else {
				return err;
			}
			left -= read;
		}
		return err;
	}
	else {
		return connection->get_partial_data(p_buffer, p_bytes, r_received);
	}
}

void HTTPClient::set_read_chunk_size(int p_size)
{
	ERR_FAIL_COND(p_size < 256 || p_size > (1 << 24));
	read_chunk_size = p_size;
}

int HTTPClient::get_read_chunk_size() const { return read_chunk_size; }

void HTTPClient::set_http_proxy(const String& p_host, int p_port)
{
	if (p_host.is_empty() || p_port == -1) {
		http_proxy_host = "";
		http_proxy_port = -1;
	}
	else {
		http_proxy_host = p_host;
		http_proxy_port = p_port;
	}
}

void HTTPClient::set_https_proxy(const String& p_host, int p_port)
{
	if (p_host.is_empty() || p_port == -1) {
		https_proxy_host = "";
		https_proxy_port = -1;
	}
	else {
		https_proxy_host = p_host;
		https_proxy_port = p_port;
	}
}

HTTPClient::HTTPClient()
{
	tcp_connection.instantiate(StreamPeer::KIND_SOCKET);
	request_buffer.instantiate(StreamPeer::KIND_BUFFER);
}

HTTPClient::~HTTPClient() {}

#endif // WEB_ENABLED

// ---------------------------------------------------------------------------
// IP & DNS Hostname Resolver
// ---------------------------------------------------------------------------

// Background DNS hostname resolver queue and cache state.
struct _IP_ResolverState
{
	SafeNumeric<IP::ResolverStatus> queue_status[IP::RESOLVER_MAX_QUERIES];
	List<IPAddress> queue_response[IP::RESOLVER_MAX_QUERIES];
	String queue_hostname[IP::RESOLVER_MAX_QUERIES];
	IP::Type queue_type[IP::RESOLVER_MAX_QUERIES] = {};
	Mutex mutex;
	Semaphore sem;
	Thread thread;
	SafeFlag thread_abort;
	HashMap<String, List<IPAddress>> cache;
};

static inline _IP_ResolverState* _ip_resolver()
{
	return static_cast<_IP_ResolverState*>(IP::resolver);
}

static inline String _ip_resolver_get_cache_key(const String& p_hostname, IP::Type p_type)
{
	return itos(p_type) + p_hostname;
}

static IP::ResolverID _ip_resolver_find_empty_id(const _IP_ResolverState& p_state)
{
	for (int i = 0; i < IP::RESOLVER_MAX_QUERIES; i++) {
		if (p_state.queue_status[i].get() == IP::RESOLVER_STATUS_NONE) {
			return i;
		}
	}
	return IP::RESOLVER_INVALID_ID;
}

static void _ip_resolver_resolve_queues(_IP_ResolverState& r_state)
{
	for (int i = 0; i < IP::RESOLVER_MAX_QUERIES; i++) {
		if (r_state.queue_status[i].get() != IP::RESOLVER_STATUS_WAITING) {
			continue;
		}

		MutexLock lock(r_state.mutex);
		List<IPAddress> response;
		String hostname = r_state.queue_hostname[i];
		IP::Type type = r_state.queue_type[i];
		lock.temp_unlock();

		IP::_resolve_hostname(response, hostname, type);

		lock.temp_relock();
		if (r_state.queue_status[i].get() != IP::RESOLVER_STATUS_WAITING) {
			continue;
		}
		if (response.size()) {
			String key = _ip_resolver_get_cache_key(hostname, type);
			r_state.cache[key] = response;
		}
		r_state.queue_response[i] = response;
		r_state.queue_status[i].set(
			response.is_empty() ? IP::RESOLVER_STATUS_ERROR : IP::RESOLVER_STATUS_DONE);
	}
}

static void _ip_resolver_thread_function(void* p_self)
{
	_IP_ResolverState* ipr = static_cast<_IP_ResolverState*>(p_self);

	while (!ipr->thread_abort.is_set()) {
		ipr->sem.wait();
		_ip_resolver_resolve_queues(*ipr);
	}
}

IPAddress IP::resolve_hostname(const String& p_hostname, IP::Type p_type)
{
	const Vector<String> addresses = resolve_hostname_addresses(p_hostname, p_type);
	return addresses.size() ? (IPAddress)addresses[0] : IPAddress();
}

Vector<String> IP::resolve_hostname_addresses(const String& p_hostname, Type p_type)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL_V(ipr, Vector<String>());

	List<IPAddress> res;
	String key = _ip_resolver_get_cache_key(p_hostname, p_type);

	{
		MutexLock lock(ipr->mutex);
		if (ipr->cache.has(key)) {
			res = ipr->cache[key];
		}
		else {
			lock.temp_unlock();
			_resolve_hostname(res, p_hostname, p_type);
			lock.temp_relock();
			if (res.size()) {
				ipr->cache[key] = res;
			}
		}
	}

	Vector<String> result;
	for (const IPAddress& E : res) {
		result.push_back(String(E));
	}
	return result;
}

IP::ResolverID IP::resolve_hostname_queue_item(const String& p_hostname, IP::Type p_type)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL_V(ipr, RESOLVER_INVALID_ID);

	MutexLock lock(ipr->mutex);

	ResolverID id = _ip_resolver_find_empty_id(*ipr);

	if (id == RESOLVER_INVALID_ID) {
		WARN_PRINT("Out of resolver queries");
		return id;
	}

	String key = _ip_resolver_get_cache_key(p_hostname, p_type);
	ipr->queue_hostname[id] = p_hostname;
	ipr->queue_type[id] = p_type;
	if (ipr->cache.has(key)) {
		ipr->queue_response[id] = ipr->cache[key];
		ipr->queue_status[id].set(IP::RESOLVER_STATUS_DONE);
	}
	else {
		ipr->queue_response[id] = List<IPAddress>();
		ipr->queue_status[id].set(IP::RESOLVER_STATUS_WAITING);
		if (ipr->thread.is_started()) {
			ipr->sem.post();
		}
		else {
			_ip_resolver_resolve_queues(*ipr);
		}
	}

	return id;
}

IP::ResolverStatus IP::get_resolve_item_status(ResolverID p_id)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL_V(ipr, IP::RESOLVER_STATUS_NONE);
	ERR_FAIL_INDEX_V_MSG(p_id, IP::RESOLVER_MAX_QUERIES, IP::RESOLVER_STATUS_NONE,
		vformat("Too many concurrent DNS resolver queries (%d, but should be %d at most). Try "
				"performing less network requests at once.",
			p_id, IP::RESOLVER_MAX_QUERIES));

	IP::ResolverStatus res = ipr->queue_status[p_id].get();
	if (res == IP::RESOLVER_STATUS_NONE) {
		ERR_PRINT("Condition status == IP::RESOLVER_STATUS_NONE");
		return IP::RESOLVER_STATUS_NONE;
	}
	return res;
}

IPAddress IP::get_resolve_item_address(ResolverID p_id)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL_V(ipr, IPAddress());
	ERR_FAIL_INDEX_V_MSG(p_id, IP::RESOLVER_MAX_QUERIES, IPAddress(),
		vformat("Too many concurrent DNS resolver queries (%d, but should be %d at most). Try "
				"performing less network requests at once.",
			p_id, IP::RESOLVER_MAX_QUERIES));

	MutexLock lock(ipr->mutex);

	if (ipr->queue_status[p_id].get() != IP::RESOLVER_STATUS_DONE) {
		ERR_PRINT(vformat("Resolve of '%s' didn't complete yet.", ipr->queue_hostname[p_id]));
		return IPAddress();
	}

	List<IPAddress> res(ipr->queue_response[p_id]);

	for (const IPAddress& E : res) {
		if (E.is_valid()) {
			return E;
		}
	}
	return IPAddress();
}

void IP::erase_resolve_item(ResolverID p_id)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL(ipr);
	ERR_FAIL_INDEX_MSG(p_id, IP::RESOLVER_MAX_QUERIES,
		vformat("Too many concurrent DNS resolver queries (%d, but should be %d at most). Try "
				"performing less network requests at once.",
			p_id, IP::RESOLVER_MAX_QUERIES));

	ipr->queue_status[p_id].set(IP::RESOLVER_STATUS_NONE);
}

void IP::clear_cache(const String& p_hostname)
{
	_IP_ResolverState* ipr = _ip_resolver();
	ERR_FAIL_NULL(ipr);
	MutexLock lock(ipr->mutex);

	if (p_hostname.is_empty()) {
		ipr->cache.clear();
	}
	else {
		ipr->cache.erase(_ip_resolver_get_cache_key(p_hostname, IP::TYPE_NONE));
		ipr->cache.erase(_ip_resolver_get_cache_key(p_hostname, IP::TYPE_IPV4));
		ipr->cache.erase(_ip_resolver_get_cache_key(p_hostname, IP::TYPE_IPV6));
		ipr->cache.erase(_ip_resolver_get_cache_key(p_hostname, IP::TYPE_ANY));
	}
}

Vector<String> IP::_get_local_addresses()
{
	Vector<String> addresses;
	List<IPAddress> ip_addresses;
	get_local_addresses(&ip_addresses);
	for (const IPAddress& E : ip_addresses) {
		addresses.push_back(String(E));
	}

	return addresses;
}

void IP::get_local_addresses(List<IPAddress>* r_addresses)
{
	HashMap<String, Interface_Info> interfaces;
	get_local_interfaces(&interfaces);
	for (const KeyValue<String, Interface_Info>& E : interfaces) {
		for (const IPAddress& F : E.value.second.second) {
			r_addresses->push_front(F);
		}
	}
}

void IP::initialize()
{
	if (resolver != nullptr) {
		return;
	}
	_IP_ResolverState* ipr = memnew(_IP_ResolverState);
	for (int i = 0; i < IP::RESOLVER_MAX_QUERIES; i++) {
		ipr->queue_status[i].set(IP::RESOLVER_STATUS_NONE);
		ipr->queue_type[i] = IP::TYPE_NONE;
	}
	resolver = ipr;
	ipr->thread_abort.clear();
	ipr->thread.start(_ip_resolver_thread_function, ipr);
}

void IP::finalize()
{
	_IP_ResolverState* ipr = _ip_resolver();
	if (ipr == nullptr) {
		return;
	}
	ipr->thread_abort.set();
	ipr->sem.post();
	if (ipr->thread.is_started()) {
		ipr->thread.wait_to_finish();
	}
	memdelete(ipr);
	resolver = nullptr;
}

void IP::reset_backend()
{
	_resolve_hostname = &_default_resolve_hostname;
	get_local_interfaces = &_default_get_local_interfaces;
}

// ---------------------------------------------------------------------------
// IPAddress
// ---------------------------------------------------------------------------

IPAddress::operator String() const {
	if (wildcard) {
		return "*";
	}

	if (!valid) {
		return "";
	}

	if (is_ipv4()) {
		// IPv4 address mapped to IPv6.
		return itos(field8[12]) + "." + itos(field8[13]) + "." + itos(field8[14]) + "." + itos(field8[15]);
	}
	String ret;
	for (int i = 0; i < 8; i++) {
		if (i > 0) {
			ret = ret + ":";
		}
		uint16_t num = (field8[i * 2] << 8) + field8[i * 2 + 1];
		ret = ret + String::num_int64(num, 16);
	}

	return ret;
}

bool IPAddress::_parse_ipv6(const String &p_string, IPAddress &r_ip) {
	int len = p_string.length();
	const char32_t *buf = p_string.ptr();

	int cur = 0;
	int shift = -1;
	for (int i = 0; i < len; i++) {
		for (int j = i; j < len; j++) {
			char32_t c = buf[j];
			if (c == ':') {
				if (j + 1 == len) {
					return false; // Can't end with a column (unless part of shortening).
				}
				if (buf[j + 1] == ':') {
					if (shift > -1) {
						return false; // Only one shortening allowed.
					} else if (j == 0) {
						shift = cur;
					} else {
						shift = cur + 1;
					}
					j++;
				} else if (i == j) {
					return false; // Stray column.
				}
				i = j;
				break;
			}
			if (j - i > 3) {
				return false;
			}
			if (c >= '0' && c <= '9') {
				r_ip.field16[cur] = r_ip.field16[cur] << 4;
				r_ip.field16[cur] |= c - '0';
			} else if (c >= 'a' && c <= 'f') {
				r_ip.field16[cur] = r_ip.field16[cur] << 4;
				r_ip.field16[cur] |= 10 + (c - 'a');
			} else if (c >= 'A' && c <= 'F') {
				r_ip.field16[cur] = r_ip.field16[cur] << 4;
				r_ip.field16[cur] |= 10 + (c - 'A');
			} else if (c == '.') {
				// IPv4 mapped IPv6 (e.g. "::FFFF:127.0.0.1").
				if (cur < 1 || r_ip.field16[cur - 1] != 0xFFFF) {
					return false; // IPv6 part must end with FFFF.
				}
				if (shift < 0 && cur != 6) {
					return false; // Needs 5 zeros, and FFFF "0:0:0:0:0:FFFF:127.0.0.1".
				}
				// Only empty bytes allowed before FFFF.
				r_ip.field16[cur] = 0;
				r_ip.field16[cur - 1] = 0;
				while (cur > 0) {
					cur--;
					if (r_ip.field16[cur] != 0) {
						return false;
					}
				}
				r_ip.field16[5] = 0xFFFF;
				return _parse_ipv4(p_string, i, &r_ip.field8[12]);
			} else {
				return false;
			}
			if (j + 1 == len) {
				i = j;
			}
		}
		r_ip.field16[cur] = BSWAP16(r_ip.field16[cur]);
		cur += 1;
		if (cur > 8 || (cur == 8 && i + 1 != len)) {
			return false;
		}
	}
	if (shift < 0) {
		return cur == 8; // Should have parsed 8 16-bits ints.
	} else if (shift > 7) {
		return false; // Can't shorten more than this.
	} else if (shift == cur || cur == 8) {
		return true; // Nothing to do (fields are assumed zeroized).
	}
	// Shift bytes.
	int pad = 8 - cur;
	int blank_end = shift + pad;
	for (int i = 7; i > shift; i--) {
		if (i < blank_end) {
			r_ip.field16[i] = 0;
		} else {
			r_ip.field16[i] = r_ip.field16[i - pad];
			r_ip.field16[i - pad] = 0;
		}
	}
	return true;
}

bool IPAddress::_parse_ipv4(const String &p_string, int p_start, uint8_t *r_dest) {
	int len = p_string.length();
	const char32_t *buf = p_string.ptr();

	int cur = 0;
	uint16_t next = 0;
	bool parsed = false;
	for (int i = p_start; i < len; i++) {
		char32_t c = buf[i];
		if (c == '.') {
			if (!parsed) {
				return false;
			}
			parsed = false;
			r_dest[cur] = next;
			next = 0;
			cur++;
			if (cur > 3) {
				return false;
			}
		} else if (c >= '0' && c <= '9') {
			parsed = true;
			next *= 10;
			next += c - '0';
			if (next > 255) {
				return false;
			}
		} else {
			return false; // Invalid char.
		}
	}
	if (!parsed) {
		return false;
	}
	r_dest[cur] = next;
	return parsed && cur == 3;
}

void IPAddress::clear() {
	memset(&field8[0], 0, sizeof(field8));
	valid = false;
	wildcard = false;
}

bool IPAddress::is_ipv4() const {
	return (field32[0] == 0 && field32[1] == 0 && field16[4] == 0 && field16[5] == 0xffff);
}

const uint8_t *IPAddress::get_ipv4() const {
	ERR_FAIL_COND_V_MSG(!is_ipv4(), &(field8[12]), "IPv4 requested, but current IP is IPv6."); // Not the correct IPv4 (it's an IPv6), but we don't want to return a null pointer risking an engine crash.
	return &(field8[12]);
}

void IPAddress::set_ipv4(const uint8_t *p_ip) {
	clear();
	valid = true;
	field16[5] = 0xffff;
	field32[3] = *((const uint32_t *)p_ip);
}

const uint8_t *IPAddress::get_ipv6() const {
	return field8;
}

void IPAddress::set_ipv6(const uint8_t *p_buf) {
	clear();
	valid = true;
	for (int i = 0; i < 16; i++) {
		field8[i] = p_buf[i];
	}
}

bool IPAddress::is_valid_ip_address(const String &p_string) {
	IPAddress addr;
	if (p_string.length() < IPV6_MAX_STRING_LENGTH && p_string.contains_char(':')) {
		return _parse_ipv6(p_string, addr);
	} else if (p_string.length() < IPV4_MAX_STRING_LENGTH) { // Try IPv4.
		return _parse_ipv4(p_string, 0, &addr.field8[12]);
	}
	return false;
}

IPAddress::IPAddress(const String &p_string) {
	clear();

	if (p_string == "*") {
		// Wildcard (not a valid IP).
		wildcard = true;

	} else if (p_string.length() < IPV6_MAX_STRING_LENGTH && p_string.contains_char(':')) {
		// IPv6.
		valid = _parse_ipv6(p_string, *this);
		ERR_FAIL_COND_MSG(!valid, "Invalid IPv6 address: " + p_string);

	} else if (p_string.length() < IPV4_MAX_STRING_LENGTH) {
		// IPv4 (mapped to IPv6 internally).
		field16[5] = 0xffff;
		valid = _parse_ipv4(p_string, 0, &field8[12]);
		ERR_FAIL_COND_MSG(!valid, "Invalid IPv4 address: " + p_string);

	} else {
		ERR_PRINT("Invalid IP address.");
	}
}

_FORCE_INLINE_ static void _32_to_buf(uint8_t *p_dst, uint32_t p_n) {
	p_dst[0] = (p_n >> 24) & 0xff;
	p_dst[1] = (p_n >> 16) & 0xff;
	p_dst[2] = (p_n >> 8) & 0xff;
	p_dst[3] = (p_n >> 0) & 0xff;
}

IPAddress::IPAddress(uint32_t p_a, uint32_t p_b, uint32_t p_c, uint32_t p_d, bool p_is_v6) {
	clear();
	valid = true;
	if (!p_is_v6) {
		// Mapped to IPv6.
		field16[5] = 0xffff;
		field8[12] = p_a;
		field8[13] = p_b;
		field8[14] = p_c;
		field8[15] = p_d;
	} else {
		_32_to_buf(&field8[0], p_a);
		_32_to_buf(&field8[4], p_b);
		_32_to_buf(&field8[8], p_c);
		_32_to_buf(&field8[12], p_d);
	}
}

// ---------------------------------------------------------------------------
// NetSocket
// ---------------------------------------------------------------------------

Ref<NetSocket> (*NetSocket::_create)() = nullptr;

Ref<NetSocket> NetSocket::create() {
	if (_create) {
		return _create();
	}

	ERR_PRINT("Unable to create network socket, platform not supported");
	return nullptr;
}

// ---------------------------------------------------------------------------
// RemoteFilesystemClient
// ---------------------------------------------------------------------------

#define FILESYSTEM_CACHE_VERSION 1
#define FILESYSTEM_PROTOCOL_VERSION 1
#define PASSWORD_LENGTH 32

#define FILES_SUBFOLDER "remote_filesystem_files"
#define FILES_CACHE_FILE "remote_filesystem.cache"

Vector<RemoteFilesystemClient::FileCache> RemoteFilesystemClient::_load_cache_file() {
	Ref<FileAccess> fa = FileAccess::open(cache_path.path_join(FILES_CACHE_FILE), FileAccess::READ);
	if (fa.is_null()) {
		return Vector<FileCache>(); // No cache, return empty
	}

	int version = fa->get_line().to_int();
	if (version != FILESYSTEM_CACHE_VERSION) {
		return Vector<FileCache>(); // Version mismatch, ignore everything.
	}

	String file_path = cache_path.path_join(FILES_SUBFOLDER);

	Vector<FileCache> file_cache;

	while (!fa->eof_reached()) {
		String l = fa->get_line();
		Vector<String> fields = l.split("::");
		if (fields.size() != 3) {
			break;
		}
		FileCache fc;
		fc.first = fields[0];
		fc.second.first = fields[1].to_int();
		fc.second.second = fields[2].to_int();

		String full_path = file_path.path_join(fc.first);
		if (!FileAccess::exists(full_path)) {
			continue; // File is gone.
		}

		if (FileAccess::get_modified_time(full_path) != fc.second.second) {
			DirAccess::remove_absolute(full_path); // Take the chance to remove this file and assume we no longer have it.
			continue;
		}

		file_cache.push_back(fc);
	}

	return file_cache;
}

Error RemoteFilesystemClient::_store_file(const String &p_path, const LocalVector<uint8_t> &p_file, uint64_t &r_modified_time) {
	r_modified_time = 0;
	String full_path = cache_path.path_join(FILES_SUBFOLDER).path_join(p_path);
	String base_file_dir = full_path.get_base_dir();

	if (!validated_directories.has(base_file_dir)) {
		// Verify that path exists before writing file, but only verify once for performance.
		DirAccess::make_dir_recursive_absolute(base_file_dir);
		validated_directories.insert(base_file_dir);
	}

	Ref<FileAccess> f = FileAccess::open(full_path, FileAccess::WRITE);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_FILE_CANT_OPEN, vformat("Unable to open file for writing to remote filesystem cache: '%s'.", p_path));
	f->store_buffer(p_file.ptr(), p_file.size());
	Error err = f->get_error();
	if (err) {
		return err;
	}
	f.unref(); // Unref to ensure file is not locked and modified time can be obtained.

	r_modified_time = FileAccess::get_modified_time(full_path);
	return OK;
}

Error RemoteFilesystemClient::_remove_file(const String &p_path) {
	return DirAccess::remove_absolute(cache_path.path_join(FILES_SUBFOLDER).path_join(p_path));
}
Error RemoteFilesystemClient::_store_cache_file(const Vector<FileCache> &p_cache) {
	String full_path = cache_path.path_join(FILES_CACHE_FILE);
	String base_file_dir = full_path.get_base_dir();
	Error err = DirAccess::make_dir_recursive_absolute(base_file_dir);
	ERR_FAIL_COND_V_MSG(err != OK && err != ERR_ALREADY_EXISTS, err, vformat("Unable to create base directory to store cache file: '%s'.", base_file_dir));

	Ref<FileAccess> f = FileAccess::open(full_path, FileAccess::WRITE);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_FILE_CANT_OPEN, vformat("Unable to open the remote cache file for writing: '%s'.", full_path));
	f->store_line(itos(FILESYSTEM_CACHE_VERSION));
	for (int i = 0; i < p_cache.size(); i++) {
		String l = p_cache[i].first + "::" + itos(p_cache[i].second.first) + "::" + itos(p_cache[i].second.second);
		f->store_line(l);
	}
	return OK;
}

Error RemoteFilesystemClient::synchronize_with_server(const String &p_host, int p_port, const String &p_password, String &r_cache_path) {
	Error err = _synchronize_with_server(p_host, p_port, p_password, r_cache_path);
	// Ensure no memory is kept
	validated_directories.reset();
	cache_path = String();
	return err;
}

void RemoteFilesystemClient::_update_cache_path(String &r_cache_path) {
	r_cache_path = cache_path.path_join(FILES_SUBFOLDER);
}

Error RemoteFilesystemClient::_synchronize_with_server(const String &p_host, int p_port, const String &p_password, String &r_cache_path) {
	cache_path = r_cache_path;
	{
		Ref<DirAccess> dir = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		dir->change_dir(cache_path);
		cache_path = dir->get_current_dir();
	}

	Ref<StreamPeer> tcp_client;
	tcp_client.instantiate(StreamPeer::KIND_SOCKET);

	IPAddress ip = p_host.is_valid_ip_address() ? IPAddress(p_host) : IP::resolve_hostname(p_host);
	ERR_FAIL_COND_V_MSG(!ip.is_valid(), ERR_INVALID_PARAMETER, vformat("Unable to resolve remote filesystem server hostname: '%s'.", p_host));
	print_verbose(vformat("Remote Filesystem: Connecting to host %s, port %d.", ip, p_port));
	Error err = tcp_client->connect_to_host(ip, p_port);
	ERR_FAIL_COND_V_MSG(err != OK, err, vformat("Unable to open connection to remote file server (%s, port %d) failed.", String(p_host), p_port));

	while (tcp_client->get_socket_status() == StreamPeer::SOCKET_STATUS_CONNECTING) {
		tcp_client->poll();
		OS::delay_usec(100);
	}

	if (tcp_client->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED) {
		ERR_FAIL_V_MSG(ERR_CANT_CONNECT, vformat("Connection to remote file server (%s, port %d) failed.", String(p_host), p_port));
	}

	// Connection OK, now send the current file state.
	print_verbose("Remote Filesystem: Connection OK.");

	// Header (GRFS) - Godot Remote File System
	print_verbose("Remote Filesystem: Sending header");
	tcp_client->put_u8('G');
	tcp_client->put_u8('R');
	tcp_client->put_u8('F');
	tcp_client->put_u8('S');
	// Protocol version
	tcp_client->put_32(FILESYSTEM_PROTOCOL_VERSION);
	print_verbose("Remote Filesystem: Sending password");
	uint8_t password[PASSWORD_LENGTH]; // Send fixed size password, since it's easier and safe to validate.
	for (int i = 0; i < PASSWORD_LENGTH; i++) {
		if (i < p_password.length()) {
			password[i] = p_password[i];
		} else {
			password[i] = 0;
		}
	}
	tcp_client->put_data(password, PASSWORD_LENGTH);
	print_verbose("Remote Filesystem: Tags.");
	Vector<String> tags;
	{
		tags.push_back(OS::get_identifier());
		switch (OS::get_preferred_texture_format()) {
			case OS::PREFERRED_TEXTURE_FORMAT_S3TC_BPTC: {
				tags.push_back("bptc");
				tags.push_back("s3tc");
			} break;
			case OS::PREFERRED_TEXTURE_FORMAT_ETC2_ASTC: {
				tags.push_back("etc2");
				tags.push_back("astc");
			} break;
		}
	}

	tcp_client->put_32(tags.size());
	for (int i = 0; i < tags.size(); i++) {
		tcp_client->put_utf8_string(tags[i]);
	}
	// Size of compressed list of files
	print_verbose("Remote Filesystem: Sending file list");

	Vector<FileCache> file_cache = _load_cache_file();

	// Encode file cache to send it via network.
	Vector<uint8_t> file_cache_buffer;
	if (file_cache.size()) {
		StringBuilder sbuild;
		for (int64_t i = 0; i < file_cache.size(); i++) {
			sbuild.append(file_cache[i].first);
			sbuild.append("::");
			sbuild.append(itos(file_cache[i].second.first));
			sbuild.append("\n");
		}
		String s = sbuild.as_string();
		CharString cs = s.utf8();
		file_cache_buffer.resize(Compression::get_max_compressed_buffer_size(cs.length(), Compression::MODE_ZSTD));
		const int64_t res_len = Compression::compress(file_cache_buffer.ptrw(), (const uint8_t *)cs.ptr(), cs.length(), Compression::MODE_ZSTD);
		file_cache_buffer.resize(res_len);

		tcp_client->put_32(cs.length()); // Size of buffer uncompressed
		tcp_client->put_32(file_cache_buffer.size()); // Size of buffer compressed
		tcp_client->put_data(file_cache_buffer.ptr(), file_cache_buffer.size()); // Buffer
	} else {
		tcp_client->put_32(0); // No file cache buffer
	}

	tcp_client->poll();
	ERR_FAIL_COND_V_MSG(tcp_client->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED, ERR_CONNECTION_ERROR, "Remote filesystem server disconnected after sending header.");

	uint32_t file_count = tcp_client->get_u32();

	ERR_FAIL_COND_V_MSG(tcp_client->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED, ERR_CONNECTION_ERROR, "Remote filesystem server disconnected while waiting for file list");

	LocalVector<uint8_t> file_buffer;

	Vector<FileCache> temp_file_cache;

	HashSet<String> files_processed;
	for (uint32_t i = 0; i < file_count; i++) {
		String file = tcp_client->get_utf8_string();
		ERR_FAIL_COND_V_MSG(file == String(), ERR_CONNECTION_ERROR, "Invalid file name received from remote filesystem.");
		uint64_t server_modified_time = tcp_client->get_u64();
		ERR_FAIL_COND_V_MSG(tcp_client->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED, ERR_CONNECTION_ERROR, "Remote filesystem server disconnected while waiting for file info.");

		FileCache fc;
		fc.first = file;
		fc.second.first = server_modified_time;
		temp_file_cache.push_back(fc);

		files_processed.insert(file);
	}

	Vector<FileCache> new_file_cache;

	// Get the actual files. As a robustness measure, if the connection is interrupted here, any file not yet received will be considered removed.
	// Since the file changed anyway, this makes it the easiest way to keep robustness.

	bool server_disconnected = false;
	for (uint32_t i = 0; i < file_count; i++) {
		String file = temp_file_cache[i].first;

		if (temp_file_cache[i].second.first == 0 || server_disconnected) {
			// File was removed, or server disconnected before transferring it. Since it's no longer valid, remove anyway.
			_remove_file(file);
			continue;
		}

		uint64_t file_size = tcp_client->get_u64();
		file_buffer.resize(file_size);

		err = tcp_client->get_data(file_buffer.ptr(), file_size);
		if (err != OK) {
			ERR_PRINT(vformat("Error retrieving file from remote filesystem: '%s'.", file));
			server_disconnected = true;
		}

		if (tcp_client->get_socket_status() != StreamPeer::SOCKET_STATUS_CONNECTED) {
			// Early disconnect, stop accepting files.
			server_disconnected = true;
		}

		if (server_disconnected) {
			// No more server, transfer is invalid, remove this file.
			_remove_file(file);
			continue;
		}

		uint64_t modified_time = 0;
		err = _store_file(file, file_buffer, modified_time);
		if (err != OK) {
			server_disconnected = true;
			continue;
		}
		FileCache fc = temp_file_cache[i];
		fc.second.second = modified_time;
		new_file_cache.push_back(fc);
	}

	print_verbose("Remote Filesystem: Updating the cache file.");

	// Go through the list of local files read initially (file_cache) and see which ones are
	// unchanged (not sent again from the server).
	// These need to be re-saved in the new list (new_file_cache).

	for (int i = 0; i < file_cache.size(); i++) {
		if (files_processed.has(file_cache[i].first)) {
			continue; // This was either added or removed, so skip.
		}
		new_file_cache.push_back(file_cache[i]);
	}

	err = _store_cache_file(new_file_cache);
	ERR_FAIL_COND_V_MSG(err != OK, ERR_FILE_CANT_OPEN, "Error writing the remote filesystem file cache.");

	print_verbose("Remote Filesystem: Update success.");

	_update_cache_path(r_cache_path);
	return OK;
}
#ifdef FILESYSTEM_CACHE_VERSION
#undef FILESYSTEM_CACHE_VERSION
#endif
#ifdef FILESYSTEM_PROTOCOL_VERSION
#undef FILESYSTEM_PROTOCOL_VERSION
#endif
#ifdef PASSWORD_LENGTH
#undef PASSWORD_LENGTH
#endif
#ifdef FILES_SUBFOLDER
#undef FILES_SUBFOLDER
#endif
#ifdef FILES_CACHE_FILE
#undef FILES_CACHE_FILE
#endif

// ---------------------------------------------------------------------------
// PacketPeer, UDPServer & DTLSServer
// ---------------------------------------------------------------------------

void PacketPeer::set_encode_buffer_max_size(int p_max_size)
{
	ERR_FAIL_COND_MSG(p_max_size < 1024, "Max encode buffer must be at least 1024 bytes");
	ERR_FAIL_COND_MSG(p_max_size > 256 * 1024 * 1024, "Max encode buffer cannot exceed 256 MiB");
	encode_buffer_max_size = Math::next_power_of_2((uint32_t)p_max_size);
	encode_buffer.clear();
}

int PacketPeer::get_encode_buffer_max_size() const { return encode_buffer_max_size; }

Error PacketPeer::get_packet_buffer(Vector<uint8_t>& r_buffer)
{
	const uint8_t* buffer = nullptr;
	int buffer_size = 0;
	Error err = get_packet(&buffer, buffer_size);
	if (err) {
		return err;
	}

	r_buffer.resize(buffer_size);
	if (buffer_size == 0) {
		return OK;
	}

	uint8_t* w = r_buffer.ptrw();
	for (int i = 0; i < buffer_size; i++) {
		w[i] = buffer[i];
	}

	return OK;
}

Error PacketPeer::put_packet_buffer(const Vector<uint8_t>& p_buffer)
{
	int len = p_buffer.size();
	if (len == 0) {
		return OK;
	}

	const uint8_t* r = p_buffer.ptr();
	return put_packet(&r[0], len);
}

Error PacketPeer::_put_packet(const Vector<uint8_t>& p_buffer)
{
	return put_packet_buffer(p_buffer);
}

Vector<uint8_t> PacketPeer::_get_packet()
{
	Vector<uint8_t> raw;
	last_get_error = get_packet_buffer(raw);
	return raw;
}

Error PacketPeer::_get_packet_error() const { return last_get_error; }

Error PacketPeer::_stream_poll_buffer() const
{
	ERR_FAIL_COND_V(stream_data.peer.is_null(), ERR_UNCONFIGURED);

	int read = 0;
	ERR_FAIL_COND_V(
		stream_data.input_buffer.size() < stream_data.ring_buffer.space_left(), ERR_UNAVAILABLE);
	Error err = stream_data.peer->get_partial_data(
		stream_data.input_buffer.ptrw(), stream_data.ring_buffer.space_left(), read);
	if (err) {
		return err;
	}
	if (read == 0) {
		return OK;
	}

	int w = stream_data.ring_buffer.write(&stream_data.input_buffer[0], read);
	ERR_FAIL_COND_V(w != read, ERR_BUG);

	return OK;
}

int PacketPeer::get_available_packet_count() const
{
	switch (kind) {
	case KIND_STREAM: {
		_stream_poll_buffer();
		uint32_t remaining = stream_data.ring_buffer.data_left();
		int ofs = 0;
		int count = 0;
		while (remaining >= 4) {
			uint8_t lbuf[4];
			stream_data.ring_buffer.copy(lbuf, ofs, 4);
			uint32_t len = decode_uint32(lbuf);
			remaining -= 4;
			ofs += 4;
			if (len > remaining) {
				break;
			}
			remaining -= len;
			ofs += len;
			count++;
		}
		return count;
	}
	case KIND_UDP: {
		ERR_FAIL_NULL_V(udp_data, -1);
		Error err = const_cast<PacketPeer*>(this)->_udp_poll();
		if (err != OK) {
			return -1;
		}
		return udp_data->queue_count;
	}
	case KIND_DTLS:
		return _dtls_get_available_packet_count();
	case KIND_MULTIPLAYER_OFFLINE:
		return 0;
	}
	return 0;
}

Error PacketPeer::get_packet(const uint8_t** r_buffer, int& r_buffer_size)
{
	switch (kind) {
	case KIND_STREAM: {
		ERR_FAIL_COND_V(stream_data.peer.is_null(), ERR_UNCONFIGURED);
		_stream_poll_buffer();

		int remaining = stream_data.ring_buffer.data_left();
		ERR_FAIL_COND_V(remaining < 4, ERR_UNAVAILABLE);
		uint8_t lbuf[4];
		stream_data.ring_buffer.copy(lbuf, 0, 4);
		remaining -= 4;
		uint32_t len = decode_uint32(lbuf);
		ERR_FAIL_COND_V(remaining < (int)len, ERR_UNAVAILABLE);

		ERR_FAIL_COND_V(stream_data.input_buffer.size() < (int)len, ERR_UNAVAILABLE);
		stream_data.ring_buffer.read(lbuf, 4);
		stream_data.ring_buffer.read(stream_data.input_buffer.ptrw(), len);

		*r_buffer = &stream_data.input_buffer[0];
		r_buffer_size = len;
		return OK;
	}
	case KIND_UDP: {
		ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
		Error err = _udp_poll();
		if (err != OK) {
			return err;
		}
		if (udp_data->queue_count == 0) {
			return ERR_UNAVAILABLE;
		}

		VLTR_GCC_WARNING_PUSH
		VLTR_GCC_PRAGMA(GCC diagnostic warning "-Wstringop-overflow=0")

		uint32_t size = 0;
		uint8_t ipv6[16] = {};
		udp_data->rb.read(ipv6, 16, true);
		udp_data->packet_ip.set_ipv6(ipv6);
		udp_data->rb.read((uint8_t*)&udp_data->packet_port, 4, true);
		udp_data->rb.read((uint8_t*)&size, 4, true);
		udp_data->rb.read(udp_data->packet_buffer, size, true);
		--udp_data->queue_count;
		*r_buffer = udp_data->packet_buffer;
		r_buffer_size = size;

		VLTR_GCC_WARNING_POP

		return OK;
	}
	case KIND_DTLS:
		return _dtls_get_packet(r_buffer, r_buffer_size);
	case KIND_MULTIPLAYER_OFFLINE:
		*r_buffer = nullptr;
		r_buffer_size = 0;
		return OK;
	}
	return ERR_UNCONFIGURED;
}

Error PacketPeer::put_packet(const uint8_t* p_buffer, int p_buffer_size)
{
	switch (kind) {
	case KIND_STREAM: {
		ERR_FAIL_COND_V(stream_data.peer.is_null(), ERR_UNCONFIGURED);
		Error err = _stream_poll_buffer();
		if (err) {
			return err;
		}
		if (p_buffer_size == 0) {
			return OK;
		}
		ERR_FAIL_COND_V(p_buffer_size < 0, ERR_INVALID_PARAMETER);
		ERR_FAIL_COND_V(p_buffer_size + 4 > stream_data.output_buffer.size(), ERR_INVALID_PARAMETER);

		encode_uint32(p_buffer_size, stream_data.output_buffer.ptrw());
		uint8_t* dst = &stream_data.output_buffer.write[4];
		for (int i = 0; i < p_buffer_size; i++) {
			dst[i] = p_buffer[i];
		}

		return stream_data.peer->put_data(&stream_data.output_buffer[0], p_buffer_size + 4);
	}
	case KIND_UDP: {
		ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
		ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
		ERR_FAIL_COND_V(!udp_data->peer_addr.is_valid(), ERR_UNCONFIGURED);

		Error err;
		int sent = -1;

		if (!udp_data->sock->is_open()) {
			IP::Type ip_type = udp_data->peer_addr.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
			err = udp_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_UDP, ip_type);
			ERR_FAIL_COND_V(err != OK, err);
			udp_data->sock->set_blocking_enabled(false);
			udp_data->sock->set_broadcasting_enabled(udp_data->broadcast);
		}

		do {
			if (udp_data->connected && !udp_data->udp_server) {
				err = udp_data->sock->send(p_buffer, p_buffer_size, sent);
			}
			else {
				err = udp_data->sock->sendto(
					p_buffer, p_buffer_size, sent, udp_data->peer_addr, udp_data->peer_port);
			}
			if (err != OK) {
				if (err != ERR_BUSY) {
					return FAILED;
				}
				else if (!udp_data->blocking) {
					return ERR_BUSY;
				}
				continue;
			}
			return OK;
		} while (sent != p_buffer_size);

		return OK;
	}
	case KIND_DTLS:
		return _dtls_put_packet(p_buffer, p_buffer_size);
	case KIND_MULTIPLAYER_OFFLINE:
		return OK;
	}
	return ERR_UNCONFIGURED;
}

int PacketPeer::get_max_packet_size() const
{
	switch (kind) {
	case KIND_STREAM:
		return stream_data.output_buffer.size();
	case KIND_UDP:
		return 512;
	case KIND_DTLS:
		return _dtls_get_max_packet_size();
	case KIND_MULTIPLAYER_OFFLINE:
		return 0;
	}
	return 0;
}

void PacketPeer::set_stream_peer(const Ref<StreamPeer>& p_peer)
{
	ERR_FAIL_COND(kind != KIND_STREAM);
	if (p_peer.ptr() != stream_data.peer.ptr()) {
		stream_data.ring_buffer.advance_read(stream_data.ring_buffer.data_left());
	}
	stream_data.peer = p_peer;
}

Ref<StreamPeer> PacketPeer::get_stream_peer() const { return stream_data.peer; }

void PacketPeer::set_input_buffer_max_size(int p_max_size)
{
	ERR_FAIL_COND(kind != KIND_STREAM);
	ERR_FAIL_COND_MSG(p_max_size < 0, "Max size of input buffer size cannot be smaller than 0.");
	ERR_FAIL_COND_MSG(
		stream_data.ring_buffer.data_left(), "Buffer in use, resizing would cause loss of data.");
	stream_data.ring_buffer.resize(
		Math::nearest_shift(Math::next_power_of_2((uint32_t)p_max_size + (uint32_t)4)) - 1);
	stream_data.input_buffer.resize(Math::next_power_of_2((uint32_t)p_max_size + (uint32_t)4));
}

int PacketPeer::get_input_buffer_max_size() const { return stream_data.input_buffer.size() - 4; }

void PacketPeer::set_output_buffer_max_size(int p_max_size)
{
	ERR_FAIL_COND(kind != KIND_STREAM);
	stream_data.output_buffer.resize(Math::next_power_of_2((uint32_t)p_max_size + (uint32_t)4));
}

int PacketPeer::get_output_buffer_max_size() const { return stream_data.output_buffer.size() - 4; }

void PacketPeer::set_blocking_mode(bool p_enable)
{
	ERR_FAIL_NULL(udp_data);
	udp_data->blocking = p_enable;
}

void PacketPeer::set_broadcast_enabled(bool p_enabled)
{
	ERR_FAIL_NULL(udp_data);
	ERR_FAIL_COND(udp_data->udp_server);
	udp_data->broadcast = p_enabled;
	if (udp_data->sock.is_valid() && udp_data->sock->is_open()) {
		udp_data->sock->set_broadcasting_enabled(p_enabled);
	}
}

Error PacketPeer::join_multicast_group(IPAddress p_multi_address, const String& p_if_name)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->udp_server, ERR_LOCKED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!p_multi_address.is_valid(), ERR_INVALID_PARAMETER);

	if (!udp_data->sock->is_open()) {
		IP::Type ip_type = p_multi_address.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
		Error err = udp_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_UDP, ip_type);
		ERR_FAIL_COND_V(err != OK, err);
		udp_data->sock->set_blocking_enabled(false);
		udp_data->sock->set_broadcasting_enabled(udp_data->broadcast);
	}
	return udp_data->sock->join_multicast_group(p_multi_address, p_if_name);
}

Error PacketPeer::leave_multicast_group(IPAddress p_multi_address, const String& p_if_name)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->udp_server, ERR_LOCKED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!udp_data->sock->is_open(), ERR_UNCONFIGURED);
	return udp_data->sock->leave_multicast_group(p_multi_address, p_if_name);
}

String PacketPeer::_udp_get_packet_ip() const { return String(get_packet_address()); }

Error PacketPeer::_udp_set_dest_address(const String& p_address, int p_port)
{
	IPAddress ip;
	if (p_address.is_valid_ip_address()) {
		ip = p_address;
	}
	else {
		ip = IP::resolve_hostname(p_address);
		if (!ip.is_valid()) {
			return ERR_CANT_RESOLVE;
		}
	}

	set_dest_address(ip, p_port);
	return OK;
}

Error PacketPeer::bind(int p_port, const IPAddress& p_bind_address, int p_recv_buffer_size)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(udp_data->sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(
		!p_bind_address.is_valid() && !p_bind_address.is_wildcard(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V_MSG(p_port < 0 || p_port > 65535, ERR_INVALID_PARAMETER,
		"The local port number must be between 0 and 65535 (inclusive).");

	IP::Type ip_type = IP::TYPE_ANY;
	if (p_bind_address.is_valid()) {
		ip_type = p_bind_address.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	}

	Error err = udp_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_UDP, ip_type);
	if (err != OK) {
		return ERR_CANT_CREATE;
	}

	udp_data->sock->set_blocking_enabled(false);
	udp_data->sock->set_broadcasting_enabled(udp_data->broadcast);
	NetSocket::Address addr(p_bind_address, p_port);
	err = udp_data->sock->bind(addr);
	if (err != OK) {
		udp_data->sock->close();
		return err;
	}
	udp_data->rb.resize(Math::nearest_shift((uint32_t)p_recv_buffer_size));
	return OK;
}

Error PacketPeer::connect_shared_socket(
	Ref<NetSocket> p_sock, IPAddress p_ip, uint16_t p_port, UDPServer* p_server)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	udp_data->udp_server = p_server;
	udp_data->connected = true;
	udp_data->sock = p_sock;
	udp_data->peer_addr = p_ip;
	udp_data->peer_port = p_port;
	udp_data->packet_ip = udp_data->peer_addr;
	udp_data->packet_port = udp_data->peer_port;
	return OK;
}

void PacketPeer::disconnect_shared_socket()
{
	ERR_FAIL_NULL(udp_data);
	udp_data->udp_server = nullptr;
	udp_data->sock = Ref<NetSocket>(NetSocket::create());
	close();
}

Error PacketPeer::connect_to_host(const IPAddress& p_host, int p_port)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->udp_server, ERR_LOCKED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(!p_host.is_valid(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V_MSG(p_port < 1 || p_port > 65535, ERR_INVALID_PARAMETER,
		"The remote port number must be between 1 and 65535 (inclusive).");

	Error err;
	if (!udp_data->sock->is_open()) {
		IP::Type ip_type = p_host.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
		err = udp_data->sock->open(NetSocket::Family::INET, NetSocket::TYPE_UDP, ip_type);
		ERR_FAIL_COND_V(err != OK, ERR_CANT_OPEN);
		udp_data->sock->set_blocking_enabled(false);
	}

	NetSocket::Address addr(p_host, p_port);
	err = udp_data->sock->connect_to_host(addr);
	if (err != OK) {
		close();
		ERR_FAIL_V_MSG(FAILED, "Unable to connect");
	}

	udp_data->connected = true;
	udp_data->peer_addr = p_host;
	udp_data->peer_port = p_port;
	udp_data->rb.clear();
	return OK;
}

bool PacketPeer::is_socket_connected() const { return udp_data && udp_data->connected; }

void PacketPeer::close()
{
	if (kind != KIND_UDP || !udp_data) {
		return;
	}
	if (udp_data->udp_server) {
		udp_data->udp_server->remove_peer(udp_data->peer_addr, udp_data->peer_port);
		udp_data->udp_server = nullptr;
		udp_data->sock = Ref<NetSocket>(NetSocket::create());
	}
	else if (udp_data->sock.is_valid()) {
		udp_data->sock->close();
	}
	udp_data->rb.resize(16);
	udp_data->queue_count = 0;
	udp_data->connected = false;
}

Error PacketPeer::wait()
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);
	return udp_data->sock->poll(NetSocket::POLL_TYPE_IN, -1);
}

Error PacketPeer::_udp_poll()
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	ERR_FAIL_COND_V(udp_data->sock.is_null(), ERR_UNAVAILABLE);

	if (!udp_data->sock->is_open()) {
		return FAILED;
	}
	if (udp_data->udp_server) {
		return OK;
	}

	Error err;
	int read = 0;
	IPAddress ip;
	uint16_t port = 0;

	while (true) {
		if (udp_data->connected) {
			err = udp_data->sock->recv(udp_data->recv_buffer, sizeof(udp_data->recv_buffer), read);
			ip = udp_data->peer_addr;
			port = udp_data->peer_port;
		}
		else {
			err = udp_data->sock->recvfrom(
				udp_data->recv_buffer, sizeof(udp_data->recv_buffer), read, ip, port);
		}

		if (err != OK) {
			if (err == ERR_BUSY) {
				break;
			}
			return FAILED;
		}

		err = store_packet(ip, port, udp_data->recv_buffer, read);
#ifdef TOOLS_ENABLED
		if (err != OK) {
			WARN_PRINT("Buffer full, dropping packets!");
		}
#endif
	}

	return OK;
}

Error PacketPeer::store_packet(IPAddress p_ip, uint32_t p_port, uint8_t* p_buf, int p_buf_size)
{
	ERR_FAIL_NULL_V(udp_data, ERR_UNCONFIGURED);
	if (udp_data->rb.space_left() < p_buf_size + 24) {
		return ERR_OUT_OF_MEMORY;
	}
	udp_data->rb.write(p_ip.get_ipv6(), 16);
	udp_data->rb.write((uint8_t*)&p_port, 4);
	udp_data->rb.write((uint8_t*)&p_buf_size, 4);
	udp_data->rb.write(p_buf, p_buf_size);
	++udp_data->queue_count;
	return OK;
}

bool PacketPeer::is_bound() const
{
	return udp_data && udp_data->sock.is_valid() && udp_data->sock->is_open();
}

IPAddress PacketPeer::get_packet_address() const
{
	return udp_data ? udp_data->packet_ip : IPAddress();
}

int PacketPeer::get_packet_port() const { return udp_data ? udp_data->packet_port : 0; }

int PacketPeer::get_local_port() const
{
	ERR_FAIL_NULL_V(udp_data, 0);
	NetSocket::Address addr;
	udp_data->sock->get_socket_address(&addr);
	return addr.port();
}

void PacketPeer::set_dest_address(const IPAddress& p_address, int p_port)
{
	ERR_FAIL_NULL(udp_data);
	ERR_FAIL_COND_MSG(
		udp_data->connected, "Destination address cannot be set for connected sockets");
	udp_data->peer_addr = p_address;
	udp_data->peer_port = p_port;
}

void PacketPeer::poll()
{
	if (kind == KIND_DTLS) {
		_dtls_poll();
	}
}

void PacketPeer::set_transfer_channel(int p_channel)
{
	multiplayer_data.transfer_channel = p_channel;
}

int PacketPeer::get_transfer_channel() const { return multiplayer_data.transfer_channel; }

void PacketPeer::set_transfer_mode(TransferMode p_mode)
{
	multiplayer_data.transfer_mode = p_mode;
}

PacketPeer::TransferMode PacketPeer::get_transfer_mode() const
{
	return multiplayer_data.transfer_mode;
}

void PacketPeer::set_refuse_new_connections(bool p_enable)
{
	multiplayer_data.refuse_connections = p_enable;
}

bool PacketPeer::is_refusing_new_connections() const
{
	return multiplayer_data.refuse_connections;
}

bool PacketPeer::is_server_relay_supported() const { return false; }

void PacketPeer::set_target_peer(int) {}

int PacketPeer::get_packet_peer() const { return 0; }

PacketPeer::TransferMode PacketPeer::get_packet_mode() const { return TRANSFER_MODE_RELIABLE; }

int PacketPeer::get_packet_channel() const { return 0; }

void PacketPeer::disconnect_peer(int, bool) {}

bool PacketPeer::is_server() const { return true; }

int PacketPeer::get_unique_id() const { return TARGET_PEER_SERVER; }

PacketPeer::ConnectionStatus PacketPeer::get_connection_status() const
{
	return kind == KIND_MULTIPLAYER_OFFLINE ? CONNECTION_CONNECTED : CONNECTION_DISCONNECTED;
}

uint32_t PacketPeer::generate_unique_id() const
{
	uint32_t hash = 0;

	while (hash == 0 || hash == 1) {
		hash = hash_murmur3_one_32((uint32_t)OS::get_ticks_usec());
		hash = hash_murmur3_one_32((uint32_t)OS::get_unix_time(), hash);
		hash = hash_murmur3_one_32((uint32_t)OS::get_user_data_dir().hash64(), hash);
		hash = hash_murmur3_one_32((uint32_t)((uint64_t)this), hash);
		hash = hash_murmur3_one_32((uint32_t)((uint64_t)&hash), hash);

		hash = hash_fmix32(hash);
		hash = hash & 0x7FFFFFFF;
	}

	return hash;
}

PacketPeer::PacketPeer(Kind p_kind) : kind(p_kind)
{
	switch (kind) {
	case KIND_STREAM: {
		int64_t rbsize = 16;
		stream_data.ring_buffer.resize(rbsize);
		stream_data.input_buffer.resize(int64_t(1) << rbsize);
		stream_data.output_buffer.resize(int64_t(1) << rbsize);
	} break;
	case KIND_UDP: {
		udp_data = memnew(UdpData);
		udp_data->sock = Ref<NetSocket>(NetSocket::create());
		udp_data->rb.resize(16);
	} break;
	case KIND_DTLS: {
		_dtls_init();
	} break;
	case KIND_MULTIPLAYER_OFFLINE:
		break;
	}
}

PacketPeer::~PacketPeer()
{
	if (udp_data) {
		close();
		memdelete(udp_data);
		udp_data = nullptr;
	}
	if (dtls_data) {
		_dtls_destroy();
	}
}

#ifndef MODULE_MBEDTLS_ENABLED

void PacketPeer::_dtls_init() {}
void PacketPeer::_dtls_destroy() { dtls_data = nullptr; }
void PacketPeer::_dtls_poll() {}
Error PacketPeer::_dtls_get_packet(const uint8_t**, int& r_buffer_size)
{
	r_buffer_size = 0;
	return ERR_UNAVAILABLE;
}
Error PacketPeer::_dtls_put_packet(const uint8_t*, int) { return ERR_UNAVAILABLE; }
int PacketPeer::_dtls_get_available_packet_count() const { return 0; }
int PacketPeer::_dtls_get_max_packet_size() const { return 0; }

Error PacketPeer::connect_to_peer(Ref<PacketPeer>, const String&, Ref<TLSOptions>)
{
	return ERR_UNAVAILABLE;
}
void PacketPeer::disconnect_from_peer() {}
PacketPeer::Status PacketPeer::get_status() const { return STATUS_DISCONNECTED; }

PacketPeer* PacketPeer::create_dtls(bool) { return nullptr; }
bool PacketPeer::is_dtls_available() { return false; }

#endif // !MODULE_MBEDTLS_ENABLED

Error UDPServer::poll()
{
	ERR_FAIL_COND_V(_sock.is_null(), ERR_UNAVAILABLE);
	if (!_sock->is_open()) {
		return ERR_UNCONFIGURED;
	}
	Error err;
	int read;
	IPAddress ip;
	uint16_t port;
	while (true) {
		err = _sock->recvfrom(recv_buffer, sizeof(recv_buffer), read, ip, port);
		if (err != OK) {
			if (err == ERR_BUSY) {
				break;
			}
			return FAILED;
		}
		List<Peer>::Element* E = nullptr;
		for (List<Peer>::Element* it = peers.front(); it; it = it->next()) {
			if (it->get().ip == ip && it->get().port == port) {
				E = it;
				break;
			}
		}
		if (!E) {
			for (List<Peer>::Element* it = pending.front(); it; it = it->next()) {
				if (it->get().ip == ip && it->get().port == port) {
					E = it;
					break;
				}
			}
		}
		if (E) {
			E->get().peer->store_packet(ip, port, recv_buffer, read);
		}
		else {
			if (pending.size() >= max_pending_connections) {
				continue;
			}
			Ref<PacketPeer> peer_ref = memnew(PacketPeer(PacketPeer::KIND_UDP));
			Peer peer = {peer_ref.ptr(), ip, port};
			peer.peer->connect_shared_socket(_sock, ip, port, this);
			peer.peer->store_packet(ip, port, recv_buffer, read);
			pending.push_back(peer);
			peer_ref->reference();
		}
	}
	return OK;
}

Error UDPServer::listen(uint16_t p_port, const IPAddress& p_bind_address)
{
	ERR_FAIL_COND_V(_sock.is_null(), ERR_UNAVAILABLE);
	ERR_FAIL_COND_V(_sock->is_open(), ERR_ALREADY_IN_USE);
	ERR_FAIL_COND_V(
		!p_bind_address.is_valid() && !p_bind_address.is_wildcard(), ERR_INVALID_PARAMETER);

	Error err;
	IP::Type ip_type = IP::TYPE_ANY;

	if (p_bind_address.is_valid()) {
		ip_type = p_bind_address.is_ipv4() ? IP::TYPE_IPV4 : IP::TYPE_IPV6;
	}

	err = _sock->open(NetSocket::Family::INET, NetSocket::TYPE_UDP, ip_type);

	if (err != OK) {
		return ERR_CANT_CREATE;
	}

	_sock->set_blocking_enabled(false);
	_sock->set_reuse_address_enabled(true);
	NetSocket::Address addr(p_bind_address, p_port);
	err = _sock->bind(addr);

	if (err != OK) {
		stop();
		return err;
	}
	return OK;
}

int UDPServer::get_local_port() const
{
	NetSocket::Address addr;
	_sock->get_socket_address(&addr);
	return addr.port();
}

bool UDPServer::is_listening() const
{
	ERR_FAIL_COND_V(_sock.is_null(), false);

	return _sock->is_open();
}

bool UDPServer::is_connection_available() const
{
	ERR_FAIL_COND_V(_sock.is_null(), false);

	if (!_sock->is_open()) {
		return false;
	}

	return pending.size() > 0;
}

void UDPServer::set_max_pending_connections(int p_max)
{
	ERR_FAIL_COND_MSG(p_max < 0, "Max pending connections value must be a positive number (0 means "
								 "refuse new connections).");
	max_pending_connections = p_max;
	while (p_max > pending.size()) {
		List<Peer>::Element* E = pending.back();
		if (!E) {
			break;
		}
		memdelete(E->get().peer);
		pending.erase(E);
	}
}

int UDPServer::get_max_pending_connections() const { return max_pending_connections; }

Ref<PacketPeer> UDPServer::take_connection()
{
	Ref<PacketPeer> conn;
	if (!is_connection_available()) {
		return conn;
	}

	Peer peer = pending.front()->get();
	pending.pop_front();
	peers.push_back(peer);
	return peer.peer;
}

void UDPServer::remove_peer(IPAddress p_ip, int p_port)
{
	for (List<Peer>::Element* E = peers.front(); E; E = E->next()) {
		if (E->get().ip == p_ip && E->get().port == p_port) {
			peers.erase(E);
			break;
		}
	}
}

void UDPServer::stop()
{
	if (_sock.is_valid()) {
		_sock->close();
	}
	List<Peer>::Element* E = peers.front();
	while (E) {
		E->get().peer->disconnect_shared_socket();
		E = E->next();
	}
	E = pending.front();
	while (E) {
		E->get().peer->disconnect_shared_socket();
		memdelete(E->get().peer);
		E = E->next();
	}
	peers.clear();
	pending.clear();
}

UDPServer::UDPServer() : _sock(Ref<NetSocket>(NetSocket::create())) {}

UDPServer::~UDPServer() { stop(); }

#ifndef MODULE_MBEDTLS_ENABLED

bool DTLSServer::is_available() { return false; }
DTLSServer* DTLSServer::create(bool) { return nullptr; }

Error DTLSServer::setup(Ref<TLSOptions>) { return ERR_UNAVAILABLE; }
void DTLSServer::stop() {}
Ref<PacketPeer> DTLSServer::take_connection(Ref<PacketPeer>)
{
	return Ref<PacketPeer>();
}

DTLSServer::DTLSServer() {}
DTLSServer::~DTLSServer() {}

#endif // !MODULE_MBEDTLS_ENABLED

