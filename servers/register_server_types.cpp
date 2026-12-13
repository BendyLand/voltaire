/**************************************************************************/
/*  register_server_types.cpp                                             */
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
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "scene/main/scene_tree.h"

#if defined(MODULE_ENET_ENABLED)
#include <enet/enet.h>

// Module registration

static bool enet_ok = false;

void initialize_enet_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (enet_initialize() != 0) {
		ERR_PRINT("ENet initialization failure");
	}
	else {
		enet_ok = true;
	}
}

void uninitialize_enet_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (enet_ok) {
		enet_deinitialize();
	}
}
#endif // defined(MODULE_ENET_ENABLED)

#if defined(MODULE_MBEDTLS_ENABLED)
extern "C" {
#include <mbedtls/psa_util.h>
}
#include <mbedtls/debug.h>
#include <mbedtls/ssl.h>
#include <mbedtls/ssl_cookie.h>
#include <mbedtls/timing.h>

#include "core/io/packet_peer_dtls.h"

#if MBEDTLS_VERSION_MAJOR < 4
int godot_mbedtls_random_compat(void* p_rng, unsigned char* r_output, size_t p_output_len);
#define GODOT_MBEDTLS_COMPAT_ARGS(x) x, godot_mbedtls_random_compat, nullptr
#define GODOT_MBEDTLS_COMPAT_SSL_CONF                                                              \
	mbedtls_ssl_conf_rng(&conf, godot_mbedtls_random_compat, nullptr);
#else
#define GODOT_MBEDTLS_COMPAT_ARGS(x) x
#define GODOT_MBEDTLS_COMPAT_SSL_CONF
#endif

namespace MbedTLSModule
{
void initialize_crypto();
void finalize_crypto();
Ref<X509Certificate> get_default_certificates();
psa_algorithm_t psa_alg_from_hashtype(HashingContext::HashType p_hash_type, int& r_size);
mbedtls_md_type_t md_type_from_hashtype(HashingContext::HashType p_hash_type, int& r_size);
} // namespace MbedTLSModule

class TLSContextMbedTLS final : public RefCounted
{
private:
	bool inited = false;
	bool cookie_inited = false;
	mbedtls_ssl_cookie_ctx cookie_ctx;
	mbedtls_pk_context pk;
	Ref<X509Certificate> certs;
	Ref<TLSContextMbedTLS> cookies;
	mbedtls_ssl_context tls;
	mbedtls_ssl_config conf;

	Error _setup(int p_endpoint, int p_transport, int p_authmode);

public:
	static void print_mbedtls_error(int p_ret);

	Error setup_cookies();
	void clear_cookies();

	Error init_server(int p_transport, Ref<TLSOptions> p_options,
		Ref<TLSContextMbedTLS> p_cookies = Ref<TLSContextMbedTLS>());
	Error init_client(int p_transport, const String& p_hostname, Ref<TLSOptions> p_options);
	void clear();

	mbedtls_ssl_context* get_context();

	TLSContextMbedTLS();
	~TLSContextMbedTLS();
};

struct MbedTLSState
{
	enum { PACKET_BUFFER_SIZE = 65536 };

	// CryptoKey state
	psa_key_id_t pk_slot = PSA_KEY_ID_NULL;
	psa_key_type_t pk_type = PSA_KEY_TYPE_NONE;
	size_t pk_size = 0;
	bool public_only = true;

	// X509Certificate state
	mbedtls_x509_crt cert;
	int locks = 0;

	// HMACContext state
	psa_mac_operation_t mac_op = PSA_MAC_OPERATION_INIT;
	psa_key_id_t key_slot = PSA_KEY_ID_NULL;
	int hash_len = 0;

	// StreamPeerTLS / PacketPeerDTLS / DTLSServer state
	int status = 0;
	String hostname;
	Ref<StreamPeer> tls_base;
	Ref<PacketPeerUDP> dtls_base;
	Ref<TLSContextMbedTLS> tls_ctx;
	Ref<TLSOptions> tls_options;
	Ref<TLSContextMbedTLS> cookies;
	mbedtls_timing_delay_context timer = {};
	LocalVector<uint8_t> packet_buffer;

	_FORCE_INLINE_ void lock() { locks++; }
	_FORCE_INLINE_ void unlock() { locks--; }

	void clear_key();
	int parse_key(const uint8_t* p_buf, int p_size, bool p_public_only);
	psa_key_id_t reimport(psa_key_usage_t p_usage, psa_algorithm_t p_alg);
	static Ref<CryptoKey> generate(psa_key_type_t p_type, size_t p_size);

	void clear_hmac();
	static bool is_hash_type_allowed(HashingContext::HashType p_hash_type);

	static int tls_bio_recv(void* ctx, unsigned char* buf, size_t len);
	static int tls_bio_send(void* ctx, const unsigned char* buf, size_t len);
	void tls_cleanup();
	Error tls_do_handshake(StreamPeerTLS* p_owner);

	static int dtls_bio_recv(void* ctx, unsigned char* buf, size_t len);
	static int dtls_bio_send(void* ctx, const unsigned char* buf, size_t len);
	void dtls_cleanup();
	Error dtls_do_handshake();
	int dtls_set_cookie();
	Error accept_peer(Ref<PacketPeerUDP> p_base, Ref<TLSOptions> p_options,
		Ref<TLSContextMbedTLS> p_cookies = Ref<TLSContextMbedTLS>());
};

#include <mbedtls/psa_util.h>

#ifdef MBEDTLS_ECDSA_DER_MAX_LEN
#define GODOT_MBEDTLS_ECDSA_DER_MAX_LEN MBEDTLS_ECDSA_DER_MAX_LEN
#else
#define GODOT_MBEDTLS_ECDSA_DER_MAX_LEN 192
#endif

// The compatibility functions defined in <mbedtls/psa_util.h> are not guarded by
// __cplusplus ifdefs which results in incorrect symbols when included from C++.
// For this reason, (and to avoid problems if this is fixed in future versions of
// the header) we define our own wrappers implemented in pure C.
#ifdef __cplusplus
extern "C" {
#endif
int godot_mbedtls_ecdsa_raw_to_der(size_t bits, const unsigned char *raw, size_t raw_len, unsigned char *der, size_t der_size, size_t *der_len);
int godot_mbedtls_ecdsa_der_to_raw(size_t bits, const unsigned char *der, size_t der_len, unsigned char *raw, size_t raw_size, size_t *raw_len);
#ifdef __cplusplus
}
#endif
#include "servers/display/display_server.h"

#include <mbedtls/debug.h>
#include <mbedtls/md.h>
#include <mbedtls/pem.h>
#include <mbedtls/psa_util.h>
#include <psa/crypto.h>

#include "main/splash.gen.h"

#ifdef TOOLS_ENABLED
#include "servers/display/display_server.h"
#endif // TOOLS_ENABLED

#define PEM_BEGIN_CRT "-----BEGIN CERTIFICATE-----\n"
#define PEM_END_CRT "-----END CERTIFICATE-----\n"
#define PEM_MIN_SIZE 54

#if MBEDTLS_VERSION_MAJOR < 4
int godot_mbedtls_random_compat(void* p_rng, unsigned char* r_output, size_t p_output_len)
{
	return psa_generate_random(r_output, p_output_len);
}
#endif

static Ref<X509Certificate> default_certs;

/// CryptoKey

CryptoKey::CryptoKey()
{
	data = memnew(MbedTLSState);
}

CryptoKey::~CryptoKey()
{
	if (data) {
		data->clear_key();
		memdelete(data);
		data = nullptr;
	}
}

CryptoKey* CryptoKey::create(bool p_notify_postinitialize)
{
	return memnew(CryptoKey);
}

bool CryptoKey::is_available()
{
	return true;
}

bool CryptoKey::is_public_only() const
{
	return data->public_only;
}

Ref<CryptoKey> MbedTLSState::generate(psa_key_type_t p_type, size_t p_size)
{
	psa_key_id_t slot = PSA_KEY_ID_NULL;
	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	psa_set_key_type(&attr, p_type);
	psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_COPY);
	psa_set_key_bits(&attr, p_size);
	int ret = psa_generate_key(&attr, &slot);
	ERR_FAIL_COND_V(ret != 0, nullptr);
	Ref<CryptoKey> out;
	out.instantiate();
	out->get_data()->public_only = false;
	out->get_data()->pk_slot = slot;
	out->get_data()->pk_type = p_type;
	out->get_data()->pk_size = p_size;
	return out;
}

Error CryptoKey::load(const String& p_path, bool p_public_only)
{
	PackedByteArray out;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(
		f.is_null(), ERR_INVALID_PARAMETER, "Cannot open CryptoKey file '" + p_path + "'.");

	uint64_t flen = f->get_length();
	out.resize(flen + 1);
	f->get_buffer(out.ptrw(), flen);
	out.write[flen] = 0; // string terminator

	int ret = data->parse_key(out.ptr(), out.size(), p_public_only);
	// We MUST zeroize the memory for safety!
	mbedtls_platform_zeroize(out.ptrw(), out.size());
	ERR_FAIL_COND_V_MSG(ret, FAILED, "Error parsing key '" + itos(ret) + "'.");

	data->public_only = p_public_only;
	return OK;
}

Error CryptoKey::save(const String& p_path, bool p_public_only)
{
	ERR_FAIL_COND_V_MSG(data->public_only && !p_public_only, ERR_INVALID_PARAMETER,
		"The key only has the public part. Cannot save as a private key.");
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	ERR_FAIL_COND_V_MSG(
		f.is_null(), ERR_INVALID_PARAMETER, "Cannot save CryptoKey file '" + p_path + "'.");

	mbedtls_pk_context ctx;
	mbedtls_pk_init(&ctx);
	int ret = 0;
	if (p_public_only) {
		ret = mbedtls_pk_copy_public_from_psa(data->pk_slot, &ctx);
	}
	else {
		ret = mbedtls_pk_copy_from_psa(data->pk_slot, &ctx);
	}
	if (ret) {
		mbedtls_pk_free(&ctx);
		ERR_FAIL_V_MSG(FAILED, "Failed to import key: " + itos(ret));
	}

	unsigned char w[16000];
	memset(w, 0, sizeof(w));
	if (p_public_only) {
		ret = mbedtls_pk_write_pubkey_pem(&ctx, w, sizeof(w));
	}
	else {
		ret = mbedtls_pk_write_key_pem(&ctx, w, sizeof(w));
	}
	mbedtls_pk_free(&ctx);

	if (ret != 0) {
		mbedtls_platform_zeroize(w, sizeof(w)); // Zeroize anything we might have written.
		ERR_FAIL_V_MSG(FAILED, "Error writing key '" + itos(ret) + "'.");
	}

	size_t len = strlen((char*)w);
	f->store_buffer(w, len);
	mbedtls_platform_zeroize(w, sizeof(w)); // Zeroize temporary buffer.
	return OK;
}

Error CryptoKey::load_from_string(const String& p_string_key, bool p_public_only)
{
	const CharString string_key_utf8 = p_string_key.utf8();
	int ret = data->parse_key(
		(const unsigned char*)string_key_utf8.get_data(), string_key_utf8.size(), p_public_only);
	ERR_FAIL_COND_V_MSG(ret, FAILED, "Error parsing key '" + itos(ret) + "'.");

	data->public_only = p_public_only;
	return OK;
}

String CryptoKey::save_to_string(bool p_public_only)
{
	ERR_FAIL_COND_V_MSG(data->public_only && !p_public_only, "",
		"The key only has the public part. Cannot save as a private key.");
	mbedtls_pk_context ctx;
	mbedtls_pk_init(&ctx);
	int ret = 0;
	if (p_public_only) {
		ret = mbedtls_pk_copy_public_from_psa(data->pk_slot, &ctx);
	}
	else {
		ret = mbedtls_pk_copy_from_psa(data->pk_slot, &ctx);
	}
	if (ret) {
		mbedtls_pk_free(&ctx);
		ERR_FAIL_V_MSG("", "Failed to import key: " + itos(ret));
	}

	unsigned char w[16000];
	memset(w, 0, sizeof(w));
	if (p_public_only) {
		ret = mbedtls_pk_write_pubkey_pem(&ctx, w, sizeof(w));
	}
	else {
		ret = mbedtls_pk_write_key_pem(&ctx, w, sizeof(w));
	}
	mbedtls_pk_free(&ctx);
	if (ret != 0) {
		mbedtls_platform_zeroize(w, sizeof(w));
		ERR_FAIL_V_MSG("", "Error saving key '" + itos(ret) + "'.");
	}
	String s = String::utf8((char*)w);
	mbedtls_platform_zeroize(w, sizeof(w));
	return s;
}

psa_key_id_t MbedTLSState::reimport(psa_key_usage_t p_usage, psa_algorithm_t p_alg)
{
	ERR_FAIL_COND_V(pk_slot == PSA_KEY_ID_NULL, PSA_KEY_ID_NULL);

	// We can't copy the key, as we are not allowed to change the usage/algorithm.
	// We will need to export and reimport the key.
	psa_key_id_t slot = PSA_KEY_ID_NULL;
	int size = PSA_EXPORT_KEY_OUTPUT_SIZE(pk_type, pk_size);
	uint8_t* buf = (uint8_t*)alloca(size);
	size_t out_size = 0;
	int ret = psa_export_key(pk_slot, buf, size, &out_size);
	ERR_FAIL_COND_V_MSG(ret, slot, "Failed to export the key: " + itos(ret));

	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	psa_set_key_type(&attr, pk_type);
	psa_set_key_bits(&attr, pk_size);
	psa_set_key_usage_flags(&attr, p_usage);
	psa_set_key_algorithm(&attr, p_alg);
	ret = psa_import_key(&attr, buf, out_size, &slot);
	mbedtls_platform_zeroize(buf, size);

	ERR_FAIL_COND_V_MSG(ret, slot, "Failed to re-import key: " + itos(ret));
	return slot;
}

void MbedTLSState::clear_key()
{
	psa_destroy_key(pk_slot);
	pk_slot = PSA_KEY_ID_NULL;
	pk_type = PSA_KEY_TYPE_NONE;
	pk_size = 0;
}

int MbedTLSState::parse_key(const uint8_t* p_buf, int p_size, bool p_public_only)
{
	clear_key();

	// Not yet fully supported via PSA
	// See: https://github.com/ARM-software/psa-api/issues/50
	psa_key_usage_t flags = PSA_KEY_USAGE_VERIFY_HASH;
	mbedtls_pk_context ctx;
	mbedtls_pk_init(&ctx);
	int ret = -1;
	if (p_public_only) {
		ret = mbedtls_pk_parse_public_key(&ctx, p_buf, p_size);
	}
	else {
		flags = PSA_KEY_USAGE_SIGN_HASH;
		ret = mbedtls_pk_parse_key(&ctx, p_buf, p_size, nullptr, GODOT_MBEDTLS_COMPAT_ARGS(0));
	}
	if (ret) {
		mbedtls_pk_free(&ctx);
		ERR_FAIL_V_MSG(PSA_ERROR_GENERIC_ERROR, "Failed to parse key " + itos(ret));
	}
	psa_key_attributes_t import_attr = PSA_KEY_ATTRIBUTES_INIT;
	ret = mbedtls_pk_get_psa_attributes(&ctx, flags, &import_attr);
	if (ret) {
		mbedtls_pk_free(&ctx);
		ERR_FAIL_V_MSG(PSA_ERROR_GENERIC_ERROR, "Failed to get key attributes " + itos(ret));
	}
	pk_type = psa_get_key_type(&import_attr);
	pk_size = psa_get_key_bits(&import_attr);
	psa_reset_key_attributes(&import_attr);

	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	psa_set_key_type(&attr, pk_type);
	psa_set_key_bits(&attr, pk_size);
	psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_COPY);
	ret = mbedtls_pk_import_into_psa(&ctx, &attr, &pk_slot);
	mbedtls_pk_free(&ctx);
	if (ret != PSA_SUCCESS) {
		clear_key();
	}
	return ret;
}

/// X509Certificate

X509Certificate::X509Certificate()
{
	data = memnew(MbedTLSState);
	mbedtls_x509_crt_init(&data->cert);
}

X509Certificate::~X509Certificate()
{
	if (data) {
		int locks = data->locks;
		mbedtls_x509_crt_free(&data->cert);
		memdelete(data);
		data = nullptr;
		ERR_FAIL_COND(locks);
	}
}

X509Certificate* X509Certificate::create(bool p_notify_postinitialize)
{
	return memnew(X509Certificate);
}

bool X509Certificate::is_available()
{
	return true;
}

Error X509Certificate::load(const String& p_path)
{
	ERR_FAIL_COND_V_MSG(data->locks, ERR_ALREADY_IN_USE, "Certificate is already in use.");

	PackedByteArray out;
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_INVALID_PARAMETER,
		vformat("Cannot open X509Certificate file '%s'.", p_path));

	uint64_t flen = f->get_length();
	out.resize(flen + 1);
	f->get_buffer(out.ptrw(), flen);
	out.write[flen] = 0; // string terminator

	int ret = mbedtls_x509_crt_parse(&data->cert, out.ptr(), out.size());
	ERR_FAIL_COND_V_MSG(ret < 0, FAILED,
		vformat("Error parsing X509 certificates from file '%s': %d.", p_path, ret));
	if (ret > 0) { // Some certs parsed fine, don't error.
		print_verbose(vformat("MbedTLS: Some X509 certificates could not be parsed from file '%s' "
							  "(%d certificates skipped).",
			p_path, ret));
	}

	return OK;
}

Error X509Certificate::load_from_memory(const uint8_t* p_buffer, int p_len)
{
	ERR_FAIL_COND_V_MSG(data->locks, ERR_ALREADY_IN_USE, "Certificate is already in use.");

	int ret = mbedtls_x509_crt_parse(&data->cert, p_buffer, p_len);
	ERR_FAIL_COND_V_MSG(ret < 0, FAILED, vformat("Error parsing X509 certificates: %d.", ret));
	if (ret > 0) { // Some certs parsed fine, don't error.
		print_verbose(vformat(
			"MbedTLS: Some X509 certificates could not be parsed (%d certificates skipped).", ret));
	}
	return OK;
}

Error X509Certificate::save(const String& p_path)
{
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	ERR_FAIL_COND_V_MSG(f.is_null(), ERR_INVALID_PARAMETER,
		vformat("Cannot save X509Certificate file '%s'.", p_path));

	mbedtls_x509_crt* crt = &data->cert;
	while (crt) {
		unsigned char w[4096];
		size_t wrote = 0;
		int ret = mbedtls_pem_write_buffer(
			PEM_BEGIN_CRT, PEM_END_CRT, data->cert.raw.p, data->cert.raw.len, w, sizeof(w), &wrote);
		if (ret != 0 || wrote == 0) {
			ERR_FAIL_V_MSG(FAILED, "Error writing certificate '" + itos(ret) + "'.");
		}

		f->store_buffer(w, wrote - 1); // don't write the string terminator
		crt = crt->next;
	}
	return OK;
}

String X509Certificate::save_to_string()
{
	String buffer;
	mbedtls_x509_crt* crt = &data->cert;
	while (crt) {
		unsigned char w[4096];
		size_t wrote = 0;
		int ret = mbedtls_pem_write_buffer(
			PEM_BEGIN_CRT, PEM_END_CRT, data->cert.raw.p, data->cert.raw.len, w, sizeof(w), &wrote);
		ERR_FAIL_COND_V_MSG(ret != 0 || wrote == 0, String(), "Error saving the certificate.");

		// PEM is base64, aka ascii
		buffer += String::ascii(Span((char*)w, wrote));
		crt = crt->next;
	}
	if (buffer.length() <= PEM_MIN_SIZE) {
		// When the returned value of variable 'buffer' would consist of no Base-64 data, return an
		// empty String instead.
		return String();
	}
	return buffer;
}

Error X509Certificate::load_from_string(const String& p_string_key)
{
	ERR_FAIL_COND_V_MSG(data->locks, ERR_ALREADY_IN_USE, "Certificate is already in use.");
	CharString cs = p_string_key.utf8();

	int ret = mbedtls_x509_crt_parse(&data->cert, (const unsigned char*)cs.get_data(), cs.size());
	ERR_FAIL_COND_V_MSG(ret < 0, FAILED, vformat("Error parsing X509 certificates: %d.", ret));
	if (ret > 0) { // Some certs parsed fine, don't error.
		print_verbose(vformat(
			"MbedTLS: Some X509 certificates could not be parsed (%d certificates skipped).", ret));
	}

	return OK;
}

/// HMACContext

bool MbedTLSState::is_hash_type_allowed(HashingContext::HashType p_hash_type)
{
	switch (p_hash_type) {
	case HashingContext::HASH_SHA1:
	case HashingContext::HASH_SHA256:
		return true;
	default:
		return false;
	}
}

HMACContext::HMACContext()
{
	data = memnew(MbedTLSState);
}

HMACContext::~HMACContext()
{
	if (data) {
		data->clear_hmac();
		memdelete(data);
		data = nullptr;
	}
}

HMACContext* HMACContext::create(bool p_notify_postinitialize)
{
	return memnew(HMACContext);
}

bool HMACContext::is_available()
{
	return true;
}

Error HMACContext::start(HashingContext::HashType p_hash_type, const PackedByteArray& p_key)
{
	ERR_FAIL_COND_V_MSG(data->key_slot != PSA_KEY_ID_NULL, ERR_FILE_ALREADY_IN_USE,
		"HMACContext already started.");

	// HMAC keys can be any size.
	ERR_FAIL_COND_V_MSG(p_key.is_empty(), ERR_INVALID_PARAMETER, "Key must not be empty.");

	bool allowed = MbedTLSState::is_hash_type_allowed(p_hash_type);
	ERR_FAIL_COND_V_MSG(!allowed, ERR_INVALID_PARAMETER, "Unsupported hash type.");

	psa_algorithm_t ht =
		PSA_ALG_HMAC(MbedTLSModule::psa_alg_from_hashtype(p_hash_type, data->hash_len));
	psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
	psa_set_key_type(&attr, PSA_KEY_TYPE_HMAC);
	psa_set_key_algorithm(&attr, ht);
	psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_SIGN_HASH);
	int ret = psa_import_key(&attr, p_key.ptr(), p_key.size(), &data->key_slot);
	ERR_FAIL_COND_V_MSG(ret != PSA_SUCCESS, FAILED, "Error import key: " + itos(ret));

	ret = psa_mac_sign_setup(&data->mac_op, data->key_slot, ht);
	if (ret != PSA_SUCCESS) {
		data->clear_hmac();
		ERR_FAIL_V_MSG(FAILED, "Failed to setup HMAC signing: " + itos(ret));
	}
	return OK;
}

Error HMACContext::update(const PackedByteArray& p_data)
{
	ERR_FAIL_COND_V_MSG(data->key_slot == PSA_KEY_ID_NULL, ERR_INVALID_DATA,
		"Start must be called before update.");

	ERR_FAIL_COND_V_MSG(p_data.is_empty(), ERR_INVALID_PARAMETER, "Src must not be empty.");

	int ret = psa_mac_update(&data->mac_op, (const uint8_t*)p_data.ptr(), (size_t)p_data.size());
	ERR_FAIL_COND_V_MSG(ret != PSA_SUCCESS, FAILED, "Failed to update HMAC: " + itos(ret));
	return OK;
}

PackedByteArray HMACContext::finish()
{
	ERR_FAIL_COND_V_MSG(data->key_slot == PSA_KEY_ID_NULL, PackedByteArray(),
		"Start must be called before finish.");
	ERR_FAIL_COND_V_MSG(data->hash_len == 0, PackedByteArray(), "Unsupported hash type.");

	PackedByteArray out;
	out.resize(data->hash_len);
	size_t mac_length = 0;
	int ret = psa_mac_sign_finish(&data->mac_op, out.ptrw(), (size_t)out.size(), &mac_length);
	data->clear_hmac();
	ERR_FAIL_COND_V_MSG(ret, PackedByteArray(), "Error received while finishing HMAC");
	ERR_FAIL_COND_V(mac_length != (size_t)out.size(), PackedByteArray()); // Bug?
	return out;
}

void MbedTLSState::clear_hmac()
{
	if (key_slot == PSA_KEY_ID_NULL) {
		return;
	}
	hash_len = 0;
	psa_mac_abort(&mac_op);
	mac_op = PSA_MAC_OPERATION_INIT;
	psa_destroy_key(key_slot);
	key_slot = PSA_KEY_ID_NULL;
}

/// Crypto & MbedTLSModule

namespace MbedTLSModule
{

void initialize_crypto() {}

void finalize_crypto()
{
	default_certs = nullptr;
}

Ref<X509Certificate> get_default_certificates()
{
	return default_certs;
}

psa_algorithm_t psa_alg_from_hashtype(HashingContext::HashType p_hash_type, int& r_size)
{
	switch (p_hash_type) {
	case HashingContext::HASH_MD5:
		r_size = 16;
		return PSA_ALG_MD5;
	case HashingContext::HASH_SHA1:
		r_size = 20;
		return PSA_ALG_SHA_1;
	case HashingContext::HASH_SHA256:
		r_size = 32;
		return PSA_ALG_SHA_256;
	default:
		r_size = 0;
		ERR_FAIL_V_MSG(PSA_ALG_NONE, "Invalid hash type.");
	}
}

mbedtls_md_type_t md_type_from_hashtype(HashingContext::HashType p_hash_type, int& r_size)
{
	switch (p_hash_type) {
	case HashingContext::HASH_MD5:
		r_size = 16;
		return MBEDTLS_MD_MD5;
	case HashingContext::HASH_SHA1:
		r_size = 20;
		return MBEDTLS_MD_SHA1;
	case HashingContext::HASH_SHA256:
		r_size = 32;
		return MBEDTLS_MD_SHA256;
	default:
		r_size = 0;
		ERR_FAIL_V_MSG(MBEDTLS_MD_NONE, "Invalid hash type.");
	}
}

} // namespace MbedTLSModule

Crypto* Crypto::create(bool p_notify_postinitialize)
{
	return memnew(Crypto);
}

bool Crypto::is_available()
{
	return true;
}

Crypto::Crypto() {}

Crypto::~Crypto() {}

void Crypto::load_default_certificates(const String& p_path)
{
	ERR_FAIL_COND(default_certs.is_valid());

	default_certs = memnew(X509Certificate);
	ERR_FAIL_COND(default_certs.is_null());

	if (!p_path.is_empty()) {
		// Use certs defined in project settings.
		default_certs->load(p_path);
	}
	else {
		// Try to use system certs otherwise.
		String system_certs = OS::get_system_ca_certificates();
		if (!system_certs.is_empty()) {
			CharString cs = system_certs.utf8();
			default_certs->load_from_memory((const uint8_t*)cs.get_data(), cs.size());
			print_verbose("Loaded system CA certificates");
		}
#ifdef BUILTIN_CERTS_ENABLED
		else {
			// Use builtin certs if there are no system certs.
			PackedByteArray certs;
			certs.resize(_certs_uncompressed_size + 1);
			const int64_t decompressed_size =
				Compression::decompress(certs.ptrw(), _certs_uncompressed_size, _certs_compressed,
					_certs_compressed_size, Compression::MODE_DEFLATE);
			ERR_FAIL_COND_MSG(decompressed_size != _certs_uncompressed_size,
				"Error decompressing builtin CA certificates. Decompressed size did not match "
				"expected size.");
			certs.write[_certs_uncompressed_size] = 0; // Make sure it ends with string terminator
			default_certs->load_from_memory(certs.ptr(), certs.size());
			print_verbose("Loaded builtin CA certificates");
		}
#endif
	}
}

Ref<CryptoKey> Crypto::generate_rsa(int p_bits)
{
	return MbedTLSState::generate(PSA_KEY_TYPE_RSA_KEY_PAIR, p_bits);
}

Ref<X509Certificate> Crypto::generate_self_signed_certificate(Ref<CryptoKey> p_key,
	const String& p_issuer_name, const String& p_not_before, const String& p_not_after)
{
	ERR_FAIL_COND_V_MSG(p_key.is_null(), nullptr, "Invalid private key argument.");

	uint8_t rand_serial[20] = {};
	int ret = psa_generate_random(rand_serial, sizeof(rand_serial));
	ERR_FAIL_COND_V(ret, nullptr);

	mbedtls_pk_context ctx;
	mbedtls_pk_init(&ctx);
	ret = mbedtls_pk_copy_from_psa(p_key->get_data()->pk_slot, &ctx);
	if (ret) {
		mbedtls_pk_free(&ctx);
		ERR_FAIL_V_MSG(nullptr, "Failed to import private key: " + itos(ret));
	}

	mbedtls_x509write_cert crt;
	mbedtls_x509write_crt_init(&crt);
	mbedtls_x509write_crt_set_subject_key(&crt, &ctx);
	mbedtls_x509write_crt_set_issuer_key(&crt, &ctx);
	mbedtls_x509write_crt_set_subject_name(&crt, p_issuer_name.utf8().get_data());
	mbedtls_x509write_crt_set_issuer_name(&crt, p_issuer_name.utf8().get_data());
	mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
	mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
	mbedtls_x509write_crt_set_serial_raw(&crt, rand_serial, sizeof(rand_serial));
	mbedtls_x509write_crt_set_validity(
		&crt, p_not_before.utf8().get_data(), p_not_after.utf8().get_data());
	mbedtls_x509write_crt_set_basic_constraints(&crt, 1, 0);

	unsigned char buf[4096];
	memset(buf, 0, 4096);

	ret = mbedtls_x509write_crt_pem(&crt, buf, GODOT_MBEDTLS_COMPAT_ARGS(4096));
	mbedtls_x509write_crt_free(&crt);
	mbedtls_pk_free(&ctx);
	ERR_FAIL_COND_V_MSG(ret != 0, nullptr, "Failed to generate certificate: " + itos(ret));
	buf[4095] = '\0'; // Make sure strlen can't fail.

	Ref<X509Certificate> out;
	out.instantiate();
	out->load_from_memory(buf, strlen((char*)buf) + 1); // Use strlen to find correct output size.
	return out;
}

PackedByteArray Crypto::generate_random_bytes(int p_bytes)
{
	ERR_FAIL_COND_V(p_bytes < 0, PackedByteArray());
	PackedByteArray out;
	out.resize(p_bytes);
	int ret = psa_generate_random(out.ptrw(), out.size());
	ERR_FAIL_COND_V(ret != PSA_SUCCESS, PackedByteArray());
	return out;
}

Vector<uint8_t> Crypto::sign(
	HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash, Ref<CryptoKey> p_key)
{
	int size;
	psa_algorithm_t hash_type = MbedTLSModule::psa_alg_from_hashtype(p_hash_type, size);
	ERR_FAIL_COND_V_MSG(hash_type == PSA_ALG_NONE, Vector<uint8_t>(), "Invalid hash type.");
	ERR_FAIL_COND_V_MSG(p_hash.size() != size, Vector<uint8_t>(),
		"Invalid hash provided. Size must be " + itos(size));
	ERR_FAIL_COND_V_MSG(p_key.is_null(), Vector<uint8_t>(), "Invalid key provided.");
	ERR_FAIL_COND_V_MSG(p_key->is_public_only(), Vector<uint8_t>(),
		"Invalid key provided. Cannot sign with public_only keys.");
	psa_key_type_t key_type = p_key->get_data()->pk_type;
	psa_algorithm_t alg = PSA_ALG_NONE;
	if (PSA_KEY_TYPE_IS_RSA(key_type)) {
		alg = PSA_ALG_RSA_PKCS1V15_SIGN(hash_type);
	}
	else if (PSA_KEY_TYPE_IS_ECC(key_type)) {
		alg = PSA_ALG_ECDSA(hash_type);
	}
	ERR_FAIL_COND_V_MSG(
		alg == PSA_ALG_NONE, Vector<uint8_t>(), "Unknown key type: " + itos(key_type));
	unsigned char buf[PSA_SIGNATURE_MAX_SIZE];
	psa_key_id_t pk = p_key->get_data()->reimport(PSA_KEY_USAGE_SIGN_HASH, alg);
	size_t sig_size = 0;
	int ret = psa_sign_hash(pk, alg, p_hash.ptr(), p_hash.size(), buf, sizeof(buf), &sig_size);
	psa_destroy_key(pk);
	ERR_FAIL_COND_V_MSG(ret, Vector<uint8_t>(), "Error while signing: " + itos(ret));

	Vector<uint8_t> out;
	if (PSA_KEY_TYPE_IS_ECC(key_type)) {
		// Historically, mbedTLS used DER format for ECDA signatures.
		// We need to convert the output from raw to DER before returning it for compatility.
		size_t key_size = p_key->get_data()->pk_size;
		size_t out_size = 0;
		uint8_t der[GODOT_MBEDTLS_ECDSA_DER_MAX_LEN];
		ret = godot_mbedtls_ecdsa_raw_to_der(key_size, buf, sig_size, der, sizeof(der), &out_size);
		ERR_FAIL_COND_V_MSG(
			ret, Vector<uint8_t>(), "Failed to convert signature to DER format: " + itos(ret));
		out.resize(out_size);
		memcpy(out.ptrw(), der, out_size);
	}
	else {
		out.resize(sig_size);
		memcpy(out.ptrw(), buf, sig_size);
	}
	return out;
}

bool Crypto::verify(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
	const Vector<uint8_t>& p_signature, Ref<CryptoKey> p_key)
{
	int size;
	psa_algorithm_t hash_type = MbedTLSModule::psa_alg_from_hashtype(p_hash_type, size);
	ERR_FAIL_COND_V_MSG(hash_type == PSA_ALG_NONE, false, "Invalid hash type.");
	ERR_FAIL_COND_V_MSG(
		p_hash.size() != size, false, "Invalid hash provided. Size must be " + itos(size));
	ERR_FAIL_COND_V_MSG(p_key.is_null(), false, "Invalid key provided.");
	psa_key_type_t key_type = p_key->get_data()->pk_type;
	psa_algorithm_t alg = PSA_ALG_NONE;
	Vector<uint8_t> sig;
	if (PSA_KEY_TYPE_IS_RSA(key_type)) {
		alg = PSA_ALG_RSA_PKCS1V15_SIGN(hash_type);
		sig = p_signature;
	}
	else if (PSA_KEY_TYPE_IS_ECC(key_type)) {
		alg = PSA_ALG_ECDSA(hash_type);
		// Historically, mbedTLS used DER format for ECDA signatures.
		// We need to convert the input from DER to raw before returning it for compatility.
		size_t key_size = p_key->get_data()->pk_size;
		size_t out_size = 0;
		uint8_t raw_sig[PSA_SIGNATURE_MAX_SIZE];
		int ret = godot_mbedtls_ecdsa_der_to_raw(
			key_size, p_signature.ptr(), p_signature.size(), raw_sig, sizeof(raw_sig), &out_size);
		if (ret) {
			return false;
		}
		sig.resize(out_size);
		memcpy(sig.ptrw(), raw_sig, out_size);
	}
	ERR_FAIL_COND_V_MSG(alg == PSA_ALG_NONE, false, "Unknown key type: " + itos(key_type));
	psa_key_id_t pk = p_key->get_data()->reimport(PSA_KEY_USAGE_VERIFY_HASH, alg);
	int ret = psa_verify_hash(pk, alg, p_hash.ptr(), p_hash.size(), sig.ptr(), sig.size());
	psa_destroy_key(pk);
	return ret == PSA_SUCCESS;
}

Vector<uint8_t> Crypto::encrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_plaintext)
{
	ERR_FAIL_COND_V_MSG(p_key.is_null(), Vector<uint8_t>(), "Invalid key provided.");
	uint8_t buf[PSA_ASYMMETRIC_ENCRYPT_OUTPUT_MAX_SIZE];
	size_t size;
	psa_key_id_t pk = p_key->get_data()->reimport(PSA_KEY_USAGE_ENCRYPT, PSA_ALG_RSA_PKCS1V15_CRYPT);
	int ret = psa_asymmetric_encrypt(pk, PSA_ALG_RSA_PKCS1V15_CRYPT, p_plaintext.ptr(),
		p_plaintext.size(), nullptr, 0, buf, sizeof(buf), &size);
	psa_destroy_key(pk);
	ERR_FAIL_COND_V_MSG(ret, Vector<uint8_t>(), "Error while encrypting: " + itos(ret));
	Vector<uint8_t> out;
	out.resize(size);
	memcpy(out.ptrw(), buf, size);
	return out;
}

Vector<uint8_t> Crypto::decrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_ciphertext)
{
	ERR_FAIL_COND_V_MSG(p_key.is_null(), Vector<uint8_t>(), "Invalid key provided.");
	ERR_FAIL_COND_V_MSG(p_key->is_public_only(), Vector<uint8_t>(),
		"Invalid key provided. Cannot decrypt using a public_only key.");
	psa_key_id_t pk = p_key->get_data()->reimport(PSA_KEY_USAGE_DECRYPT, PSA_ALG_RSA_PKCS1V15_CRYPT);
	uint8_t buf[PSA_ASYMMETRIC_DECRYPT_OUTPUT_MAX_SIZE];
	size_t size;
	int ret = psa_asymmetric_decrypt(pk, PSA_ALG_RSA_PKCS1V15_CRYPT, p_ciphertext.ptr(),
		p_ciphertext.size(), nullptr, 0, buf, sizeof(buf), &size);
	psa_destroy_key(pk);
	ERR_FAIL_COND_V_MSG(ret, Vector<uint8_t>(), "Error while decrypting: " + itos(ret));
	Vector<uint8_t> out;
	out.resize(size);
	memcpy(out.ptrw(), buf, size);
	return out;
}

/// TLSContextMbedTLS

static void my_debug(void* ctx, int level, const char* file, int line, const char* str)
{
	printf("%s:%04d: %s", file, line, str);
	fflush(stdout);
}

void TLSContextMbedTLS::print_mbedtls_error(int p_ret)
{
	printf("mbedtls error: returned -0x%x\n\n", -p_ret);
	fflush(stdout);
}

Error TLSContextMbedTLS::setup_cookies()
{
	ERR_FAIL_COND_V_MSG(cookie_inited, ERR_ALREADY_IN_USE, "This cookie context is already in use");

	mbedtls_ssl_cookie_init(&cookie_ctx);
	cookie_inited = true;

	int ret = mbedtls_ssl_cookie_setup(GODOT_MBEDTLS_COMPAT_ARGS(&cookie_ctx));
	if (ret != 0) {
		clear_cookies();
		ERR_FAIL_V_MSG(FAILED, "mbedtls_ssl_cookie_setup returned an error " + itos(ret));
	}
	return OK;
}

void TLSContextMbedTLS::clear_cookies()
{
	if (!cookie_inited) {
		return;
	}
	mbedtls_ssl_cookie_free(&cookie_ctx);
	cookie_inited = false;
}

Error TLSContextMbedTLS::_setup(int p_endpoint, int p_transport, int p_authmode)
{
	ERR_FAIL_COND_V_MSG(inited, ERR_ALREADY_IN_USE, "This SSL context is already active");

	mbedtls_ssl_init(&tls);
	mbedtls_ssl_config_init(&conf);
	mbedtls_pk_init(&pk);
	inited = true;

	int ret =
		mbedtls_ssl_config_defaults(&conf, p_endpoint, p_transport, MBEDTLS_SSL_PRESET_DEFAULT);
	if (ret != 0) {
		clear();
		ERR_FAIL_V_MSG(FAILED, "mbedtls_ssl_config_defaults returned an error" + itos(ret));
	}
	mbedtls_ssl_conf_authmode(&conf, p_authmode);
	GODOT_MBEDTLS_COMPAT_SSL_CONF;
	mbedtls_ssl_conf_dbg(&conf, my_debug, stdout);
	return OK;
}

Error TLSContextMbedTLS::init_server(
	int p_transport, Ref<TLSOptions> p_options, Ref<TLSContextMbedTLS> p_cookies)
{
	ERR_FAIL_COND_V(p_options.is_null() || !p_options->is_server(), ERR_INVALID_PARAMETER);

	// Check key and certificate(s)
	Ref<CryptoKey> pkey = p_options->get_private_key();
	certs = p_options->get_own_certificate();
	ERR_FAIL_COND_V(pkey.is_null() || certs.is_null(), ERR_INVALID_PARAMETER);

	Error err =
		_setup(MBEDTLS_SSL_IS_SERVER, p_transport, MBEDTLS_SSL_VERIFY_NONE); // TODO client auth.
	ERR_FAIL_COND_V(err != OK, err);

	// Locking key and certificate(s)
	certs->get_data()->lock();

	// Adding key and certificate
	int ret = mbedtls_pk_copy_from_psa(pkey->get_data()->pk_slot, &pk);
	if (ret != 0) {
		clear();
		ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER, "Failed to import key " + itos(ret));
	}
	ret = mbedtls_ssl_conf_own_cert(&conf, &certs->get_data()->cert, &pk);
	if (ret != 0) {
		clear();
		ERR_FAIL_V_MSG(ERR_INVALID_PARAMETER, "Invalid cert/key combination " + itos(ret));
	}
	// Adding CA chain if available.
	if (certs->get_data()->cert.next) {
		mbedtls_ssl_conf_ca_chain(&conf, certs->get_data()->cert.next, nullptr);
	}
	// DTLS Cookies
	if (p_transport == MBEDTLS_SSL_TRANSPORT_DATAGRAM) {
		if (p_cookies.is_null() || !p_cookies->cookie_inited) {
			clear();
			ERR_FAIL_V(ERR_BUG);
		}
		cookies = p_cookies;
		mbedtls_ssl_conf_dtls_cookies(
			&conf, mbedtls_ssl_cookie_write, mbedtls_ssl_cookie_check, &(cookies->cookie_ctx));
	}

	mbedtls_ssl_setup(&tls, &conf);
	return OK;
}

Error TLSContextMbedTLS::init_client(
	int p_transport, const String& p_hostname, Ref<TLSOptions> p_options)
{
	ERR_FAIL_COND_V(p_options.is_null() || p_options->is_server(), ERR_INVALID_PARAMETER);

	int authmode = MBEDTLS_SSL_VERIFY_REQUIRED;
	bool unsafe = p_options->is_unsafe_client();
	if (unsafe && p_options->get_trusted_ca_chain().is_null()) {
		authmode = MBEDTLS_SSL_VERIFY_NONE;
	}

	Error err = _setup(MBEDTLS_SSL_IS_CLIENT, p_transport, authmode);
	ERR_FAIL_COND_V(err != OK, err);

	if (unsafe) {
		// No hostname verification for unsafe clients.
		mbedtls_ssl_set_hostname(&tls, nullptr);
	}
	else {
		String cn = p_options->get_common_name_override();
		if (cn.is_empty()) {
			cn = p_hostname;
		}
		mbedtls_ssl_set_hostname(&tls, cn.utf8().get_data());
	}

	Ref<X509Certificate> cas;

	if (p_options->get_trusted_ca_chain().is_valid()) {
		// Locking CA certificates
		certs = p_options->get_trusted_ca_chain();
		certs->get_data()->lock();
		cas = certs;
	}
	else {
		// Fall back to default certificates (no need to lock those).
		cas = MbedTLSModule::get_default_certificates();
		if (cas.is_null()) {
			clear();
			ERR_FAIL_V_MSG(ERR_UNCONFIGURED, "SSL module failed to initialize!");
		}
	}

	// Set valid CAs
	mbedtls_ssl_conf_ca_chain(&conf, &cas->get_data()->cert, nullptr);
	mbedtls_ssl_setup(&tls, &conf);
	return OK;
}

void TLSContextMbedTLS::clear()
{
	if (!inited) {
		return;
	}
	mbedtls_ssl_free(&tls);
	mbedtls_ssl_config_free(&conf);
	mbedtls_pk_free(&pk);
	// Unlock certificates
	if (certs.is_valid()) {
		certs->get_data()->unlock();
	}
	certs = Ref<X509Certificate>();
	cookies = Ref<TLSContextMbedTLS>();
	inited = false;
}

mbedtls_ssl_context* TLSContextMbedTLS::get_context()
{
	ERR_FAIL_COND_V(!inited, nullptr);
	return &tls;
}

TLSContextMbedTLS::TLSContextMbedTLS() {}

TLSContextMbedTLS::~TLSContextMbedTLS() { clear(); clear_cookies(); }

/// StreamPeerTLS

int MbedTLSState::tls_bio_send(void* ctx, const unsigned char* buf, size_t len)
{
	if (buf == nullptr || len == 0) {
		return 0;
	}

	MbedTLSState* sp = static_cast<MbedTLSState*>(ctx);

	ERR_FAIL_NULL_V(sp, 0);

	int sent;
	Error err = sp->tls_base->put_partial_data((const uint8_t*)buf, len, sent);
	if (err != OK) {
		return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
	}
	if (sent == 0) {
		return MBEDTLS_ERR_SSL_WANT_WRITE;
	}
	return sent;
}

int MbedTLSState::tls_bio_recv(void* ctx, unsigned char* buf, size_t len)
{
	if (buf == nullptr || len == 0) {
		return 0;
	}

	MbedTLSState* sp = static_cast<MbedTLSState*>(ctx);

	ERR_FAIL_NULL_V(sp, 0);

	int got;
	Error err = sp->tls_base->get_partial_data((uint8_t*)buf, len, got);
	if (err != OK) {
		return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
	}
	if (got == 0) {
		return MBEDTLS_ERR_SSL_WANT_READ;
	}
	return got;
}

void MbedTLSState::tls_cleanup()
{
	tls_ctx->clear();
	tls_base = Ref<StreamPeer>();
	status = StreamPeerTLS::STATUS_DISCONNECTED;
}

Error MbedTLSState::tls_do_handshake(StreamPeerTLS* p_owner)
{
	int ret = mbedtls_ssl_handshake(tls_ctx->get_context());
	if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
		// Handshake is still in progress, will retry via poll later.
		return OK;
	}
	else if (ret != 0) {
		// An error occurred.
		ERR_PRINT("TLS handshake error: " + itos(ret));
		TLSContextMbedTLS::print_mbedtls_error(ret);
		p_owner->disconnect_from_stream();
		status = StreamPeerTLS::STATUS_ERROR;
		return FAILED;
	}

	status = StreamPeerTLS::STATUS_CONNECTED;
	return OK;
}

Error StreamPeerTLS::connect_to_stream(
	Ref<StreamPeer> p_base, const String& p_common_name, Ref<TLSOptions> p_options)
{
	ERR_FAIL_COND_V(p_base.is_null(), ERR_INVALID_PARAMETER);

	Error err = data->tls_ctx->init_client(MBEDTLS_SSL_TRANSPORT_STREAM, p_common_name,
		p_options.is_valid() ? p_options : TLSOptions::client());
	ERR_FAIL_COND_V(err != OK, err);

	data->tls_base = p_base;
	mbedtls_ssl_set_bio(data->tls_ctx->get_context(), data, MbedTLSState::tls_bio_send, MbedTLSState::tls_bio_recv, nullptr);

	data->status = STATUS_HANDSHAKING;

	if (data->tls_do_handshake(this) != OK) {
		data->status = STATUS_ERROR_HOSTNAME_MISMATCH;
		return FAILED;
	}

	return OK;
}

Error StreamPeerTLS::accept_stream(Ref<StreamPeer> p_base, Ref<TLSOptions> p_options)
{
	ERR_FAIL_COND_V(p_base.is_null(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_options.is_null() || !p_options->is_server(), ERR_INVALID_PARAMETER);

	Error err = data->tls_ctx->init_server(MBEDTLS_SSL_TRANSPORT_STREAM, p_options);
	ERR_FAIL_COND_V(err != OK, err);

	data->tls_base = p_base;

	mbedtls_ssl_set_bio(data->tls_ctx->get_context(), data, MbedTLSState::tls_bio_send, MbedTLSState::tls_bio_recv, nullptr);

	data->status = STATUS_HANDSHAKING;

	if (data->tls_do_handshake(this) != OK) {
		return FAILED;
	}

	data->status = STATUS_CONNECTED;
	return OK;
}

Error StreamPeerTLS::put_data(const uint8_t* p_data, int p_bytes)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	Error err;
	int sent = 0;

	while (p_bytes > 0) {
		err = put_partial_data(p_data, p_bytes, sent);

		if (err != OK) {
			return err;
		}

		p_data += sent;
		p_bytes -= sent;
	}

	return OK;
}

Error StreamPeerTLS::put_partial_data(const uint8_t* p_data, int p_bytes, int& r_sent)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	r_sent = 0;

	if (p_bytes == 0) {
		return OK;
	}

	do {
		int ret =
			mbedtls_ssl_write(data->tls_ctx->get_context(), &p_data[r_sent], p_bytes - r_sent);
		if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
			// Non blocking IO.
			break;
		}
		else if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
			// Clean close
			disconnect_from_stream();
			return ERR_FILE_EOF;
		}
		else if (ret <= 0) {
			TLSContextMbedTLS::print_mbedtls_error(ret);
			disconnect_from_stream();
			return ERR_CONNECTION_ERROR;
		}
		r_sent += ret;

	} while (r_sent < p_bytes);

	return OK;
}

Error StreamPeerTLS::get_data(uint8_t* p_buffer, int p_bytes)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	Error err;

	int got = 0;
	while (p_bytes > 0) {
		err = get_partial_data(p_buffer, p_bytes, got);

		if (err != OK) {
			return err;
		}

		p_buffer += got;
		p_bytes -= got;
	}

	return OK;
}

Error StreamPeerTLS::get_partial_data(uint8_t* p_buffer, int p_bytes, int& r_received)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	r_received = 0;

	do {
		int ret = mbedtls_ssl_read(
			data->tls_ctx->get_context(), &p_buffer[r_received], p_bytes - r_received);
		if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
			// Non blocking IO.
			break;
		}
		else if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
			// Clean close
			disconnect_from_stream();
			return ERR_FILE_EOF;
		}
		else if (ret == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) {
			continue; // Re-connection cookies are not currently supported, ignore them.
		}
		else if (ret <= 0) {
			TLSContextMbedTLS::print_mbedtls_error(ret);
			disconnect_from_stream();
			return ERR_CONNECTION_ERROR;
		}

		r_received += ret;

	} while (r_received < p_bytes);

	return OK;
}

void StreamPeerTLS::poll()
{
	ERR_FAIL_COND(data->status != STATUS_CONNECTED && data->status != STATUS_HANDSHAKING);
	ERR_FAIL_COND(data->tls_base.is_null());

	if (data->status == STATUS_HANDSHAKING) {
		data->tls_do_handshake(this);
		return;
	}

	// We could pass nullptr as second parameter, but some behavior sanitizers don't seem to like
	// that. Passing a 1 byte buffer to workaround it.
	uint8_t byte;
	int ret = mbedtls_ssl_read(data->tls_ctx->get_context(), &byte, 0);

	if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
		// Nothing to read/write (non blocking IO)
	}
	else if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
		// Clean close (disconnect)
		disconnect_from_stream();
		return;
	}
	else if (ret < 0) {
		TLSContextMbedTLS::print_mbedtls_error(ret);
		disconnect_from_stream();
		return;
	}

	Ref<StreamPeerSocket> tcp = data->tls_base;
	if (tcp.is_valid() && tcp->get_status() != StreamPeerSocket::STATUS_CONNECTED) {
		disconnect_from_stream();
		return;
	}
}

int StreamPeerTLS::get_available_bytes() const
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, 0);

	return mbedtls_ssl_get_bytes_avail(data->tls_ctx->get_context());
}

StreamPeerTLS::StreamPeerTLS()
{
	data = memnew(MbedTLSState);
	data->tls_ctx.instantiate();
}

StreamPeerTLS::~StreamPeerTLS()
{
	if (data) {
		disconnect_from_stream();
		memdelete(data);
		data = nullptr;
	}
}

void StreamPeerTLS::disconnect_from_stream()
{
	if (data->status != STATUS_CONNECTED && data->status != STATUS_HANDSHAKING) {
		return;
	}

	Ref<StreamPeerSocket> tcp = data->tls_base;
	if (tcp.is_valid() && tcp->get_status() == StreamPeerSocket::STATUS_CONNECTED) {
		// We are still connected on the socket, try to send close notify.
		mbedtls_ssl_close_notify(data->tls_ctx->get_context());
	}

	data->tls_cleanup();
}

StreamPeerTLS::Status StreamPeerTLS::get_status() const
{
	return static_cast<Status>(data->status);
}

Ref<StreamPeer> StreamPeerTLS::get_stream() const
{
	return data->tls_base;
}

StreamPeerTLS* StreamPeerTLS::create(bool p_notify_postinitialize)
{
	return memnew(StreamPeerTLS);
}

bool StreamPeerTLS::is_available()
{
	return true;
}

/// PacketPeerDTLS

int MbedTLSState::dtls_bio_send(void* ctx, const unsigned char* buf, size_t len)
{
	if (buf == nullptr || len == 0) {
		return 0;
	}

	MbedTLSState* sp = static_cast<MbedTLSState*>(ctx);

	ERR_FAIL_NULL_V(sp, 0);

	Error err = sp->dtls_base->put_packet((const uint8_t*)buf, len);
	if (err == ERR_BUSY) {
		return MBEDTLS_ERR_SSL_WANT_WRITE;
	}
	else if (err != OK) {
		ERR_FAIL_V(MBEDTLS_ERR_SSL_INTERNAL_ERROR);
	}
	return len;
}

int MbedTLSState::dtls_bio_recv(void* ctx, unsigned char* buf, size_t len)
{
	if (buf == nullptr || len == 0) {
		return 0;
	}

	MbedTLSState* sp = static_cast<MbedTLSState*>(ctx);

	ERR_FAIL_NULL_V(sp, 0);

	int pc = sp->dtls_base->get_available_packet_count();
	if (pc == 0) {
		return MBEDTLS_ERR_SSL_WANT_READ;
	}
	else if (pc < 0) {
		ERR_FAIL_V(MBEDTLS_ERR_SSL_INTERNAL_ERROR);
	}

	const uint8_t* buffer;
	int buffer_size = 0;
	Error err = sp->dtls_base->get_packet(&buffer, buffer_size);
	if (err != OK) {
		return MBEDTLS_ERR_SSL_INTERNAL_ERROR;
	}
	memcpy(buf, buffer, buffer_size);
	return buffer_size;
}

void MbedTLSState::dtls_cleanup()
{
	tls_ctx->clear();
	dtls_base = Ref<PacketPeerUDP>();
	status = PacketPeerDTLS::STATUS_DISCONNECTED;
}

int MbedTLSState::dtls_set_cookie()
{
	uint8_t client_id[18];
	IPAddress addr = dtls_base->get_packet_address();
	uint16_t port = dtls_base->get_packet_port();
	memcpy(client_id, addr.get_ipv6(), 16);
	memcpy(&client_id[16], (uint8_t*)&port, 2);
	return mbedtls_ssl_set_client_transport_id(tls_ctx->get_context(), client_id, 18);
}

Error MbedTLSState::dtls_do_handshake()
{
	int ret = 0;
	while ((ret = mbedtls_ssl_handshake(tls_ctx->get_context())) != 0) {
		if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
			if (ret != MBEDTLS_ERR_SSL_HELLO_VERIFY_REQUIRED) {
				ERR_PRINT("TLS handshake error: " + itos(ret));
				TLSContextMbedTLS::print_mbedtls_error(ret);
			}
			dtls_cleanup();
			status = PacketPeerDTLS::STATUS_ERROR;
			return FAILED;
		}
		return OK;
	}

	status = PacketPeerDTLS::STATUS_CONNECTED;
	return OK;
}

Error PacketPeerDTLS::connect_to_peer(
	Ref<PacketPeerUDP> p_base, const String& p_hostname, Ref<TLSOptions> p_options)
{
	ERR_FAIL_COND_V(p_base.is_null() || !p_base->is_socket_connected(), ERR_INVALID_PARAMETER);

	Error err = data->tls_ctx->init_client(MBEDTLS_SSL_TRANSPORT_DATAGRAM, p_hostname,
		p_options.is_valid() ? p_options : TLSOptions::client());
	ERR_FAIL_COND_V(err != OK, err);

	data->dtls_base = p_base;

	mbedtls_ssl_set_bio(data->tls_ctx->get_context(), data, MbedTLSState::dtls_bio_send, MbedTLSState::dtls_bio_recv, nullptr);
	mbedtls_ssl_set_timer_cb(
		data->tls_ctx->get_context(), &data->timer, mbedtls_timing_set_delay, mbedtls_timing_get_delay);

	data->status = STATUS_HANDSHAKING;

	if (data->dtls_do_handshake() != OK) {
		data->status = STATUS_ERROR_HOSTNAME_MISMATCH;
		return FAILED;
	}

	return OK;
}

Error MbedTLSState::accept_peer(
	Ref<PacketPeerUDP> p_base, Ref<TLSOptions> p_options, Ref<TLSContextMbedTLS> p_cookies)
{
	ERR_FAIL_COND_V(p_base.is_null() || !p_base->is_socket_connected(), ERR_INVALID_PARAMETER);

	Error err = tls_ctx->init_server(MBEDTLS_SSL_TRANSPORT_DATAGRAM, p_options, p_cookies);
	ERR_FAIL_COND_V(err != OK, err);

	dtls_base = p_base;
	dtls_base->set_blocking_mode(false);

	mbedtls_ssl_session_reset(tls_ctx->get_context());

	int ret = dtls_set_cookie();
	if (ret != 0) {
		dtls_cleanup();
		ERR_FAIL_V_MSG(FAILED, "Error setting DTLS client cookie");
	}

	mbedtls_ssl_set_bio(tls_ctx->get_context(), this, dtls_bio_send, dtls_bio_recv, nullptr);
	mbedtls_ssl_set_timer_cb(
		tls_ctx->get_context(), &timer, mbedtls_timing_set_delay, mbedtls_timing_get_delay);

	status = PacketPeerDTLS::STATUS_HANDSHAKING;

	if (dtls_do_handshake() != OK) {
		status = PacketPeerDTLS::STATUS_ERROR;
		return FAILED;
	}

	return OK;
}

Error PacketPeerDTLS::put_packet(const uint8_t* p_buffer, int p_bytes)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	if (p_bytes == 0) {
		return OK;
	}

	int ret = mbedtls_ssl_write(data->tls_ctx->get_context(), p_buffer, p_bytes);
	if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
		// Non blocking io.
	}
	else if (ret <= 0) {
		TLSContextMbedTLS::print_mbedtls_error(ret);
		data->dtls_cleanup();
		return ERR_CONNECTION_ERROR;
	}

	return OK;
}

Error PacketPeerDTLS::get_packet(const uint8_t** r_buffer, int& r_bytes)
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, ERR_UNCONFIGURED);

	r_bytes = 0;

	int ret = mbedtls_ssl_read(
		data->tls_ctx->get_context(), data->packet_buffer.ptr(), MbedTLSState::PACKET_BUFFER_SIZE);
	if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) {
		ret = 0; // non blocking io
	}
	else if (ret <= 0) {
		if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
			// Also send close notify back
			disconnect_from_peer();
		}
		else {
			data->dtls_cleanup();
			data->status = STATUS_ERROR;
			TLSContextMbedTLS::print_mbedtls_error(ret);
		}
		return ERR_CONNECTION_ERROR;
	}
	*r_buffer = data->packet_buffer.ptr();
	r_bytes = ret;

	return OK;
}

void PacketPeerDTLS::poll()
{
	if (data->status == STATUS_HANDSHAKING) {
		data->dtls_do_handshake();
		return;
	}
	else if (data->status != STATUS_CONNECTED) {
		return;
	}

	ERR_FAIL_COND(data->dtls_base.is_null());

	int ret = mbedtls_ssl_read(data->tls_ctx->get_context(), nullptr, 0);

	if (ret < 0 && ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
		if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
			// Also send close notify back
			disconnect_from_peer();
		}
		else {
			data->dtls_cleanup();
			data->status = STATUS_ERROR;
			TLSContextMbedTLS::print_mbedtls_error(ret);
		}
	}
}

int PacketPeerDTLS::get_available_packet_count() const
{
	ERR_FAIL_COND_V(data->status != STATUS_CONNECTED, 0);

	return mbedtls_ssl_get_bytes_avail(data->tls_ctx->get_context()) > 0 ? 1 : 0;
}

int PacketPeerDTLS::get_max_packet_size() const
{
	return 488; // 512 (UDP in Godot) - 24 (DTLS header)
}

PacketPeerDTLS::PacketPeerDTLS()
{
	data = memnew(MbedTLSState);
	data->tls_ctx.instantiate();
	data->packet_buffer.resize(MbedTLSState::PACKET_BUFFER_SIZE);
}

PacketPeerDTLS::~PacketPeerDTLS()
{
	if (data) {
		disconnect_from_peer();
		memdelete(data);
		data = nullptr;
	}
}

void PacketPeerDTLS::disconnect_from_peer()
{
	if (data->status != STATUS_CONNECTED && data->status != STATUS_HANDSHAKING) {
		return;
	}

	if (data->status == STATUS_CONNECTED) {
		int ret = 0;
		// Send SSL close notification, blocking, but ignore other errors.
		do {
			ret = mbedtls_ssl_close_notify(data->tls_ctx->get_context());
		} while (ret == MBEDTLS_ERR_SSL_WANT_WRITE);
	}

	data->dtls_cleanup();
}

PacketPeerDTLS::Status PacketPeerDTLS::get_status() const
{
	return static_cast<Status>(data->status);
}

PacketPeerDTLS* PacketPeerDTLS::create(bool p_notify_postinitialize)
{
	return memnew(PacketPeerDTLS);
}

bool PacketPeerDTLS::is_available()
{
	return true;
}

/// DTLSServer

Error DTLSServer::setup(Ref<TLSOptions> p_options)
{
	ERR_FAIL_COND_V(p_options.is_null() || !p_options->is_server(), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(data->cookies->setup_cookies() != OK, ERR_ALREADY_IN_USE);
	data->tls_options = p_options;
	return OK;
}

void DTLSServer::stop()
{
	data->cookies->clear_cookies();
}

Ref<PacketPeerDTLS> DTLSServer::take_connection(Ref<PacketPeerUDP> p_udp_peer)
{
	Ref<PacketPeerDTLS> out;

	ERR_FAIL_COND_V(data->tls_options.is_null(), out);
	ERR_FAIL_COND_V(p_udp_peer.is_null(), out);

	out.instantiate();
	out->get_data()->accept_peer(p_udp_peer, data->tls_options, data->cookies);
	return out;
}

DTLSServer* DTLSServer::create(bool p_notify_postinitialize)
{
	return memnew(DTLSServer);
}

bool DTLSServer::is_available()
{
	return true;
}

DTLSServer::DTLSServer()
{
	data = memnew(MbedTLSState);
	data->cookies.instantiate();
}

DTLSServer::~DTLSServer()
{
	if (data) {
		stop();
		memdelete(data);
		data = nullptr;
	}
}

/// Module registration

static bool godot_mbedtls_initialized = false;

void initialize_mbedtls_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

#ifdef DEBUG_ENABLED
	if (OS::is_stdout_verbose()) {
		mbedtls_debug_set_threshold(1);
	}
#endif

	godot_mbedtls_initialized = true;

	MbedTLSModule::initialize_crypto();
}

void uninitialize_mbedtls_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	if (!godot_mbedtls_initialized) {
		return;
	}

	MbedTLSModule::finalize_crypto();
	godot_mbedtls_initialized = false;
}

int godot_mbedtls_ecdsa_raw_to_der(size_t bits, const unsigned char *raw, size_t raw_len, unsigned char *der, size_t der_size, size_t *der_len) {
	return mbedtls_ecdsa_raw_to_der(bits, raw, raw_len, der, der_size, der_len);
}
int godot_mbedtls_ecdsa_der_to_raw(size_t bits, const unsigned char *der, size_t der_len, unsigned char *raw, size_t raw_size, size_t *raw_len) {
	return mbedtls_ecdsa_der_to_raw(bits, der, der_len, raw, raw_size, raw_len);
}
#endif // defined(MODULE_MBEDTLS_ENABLED)

#if defined(MODULE_UPNP_ENABLED)

// Module registration

void initialize_upnp_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void uninitialize_upnp_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_UPNP_ENABLED)

#if defined(MODULE_WEBRTC_ENABLED)

// Module registration

void uninitialize_webrtc_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void initialize_webrtc_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_WEBRTC_ENABLED)

#if defined(MODULE_WEBSOCKET_ENABLED)

// Module registration

void uninitialize_websocket_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}
}

void initialize_websocket_module(ModuleInitializationLevel p_level) {}
#endif // defined(MODULE_WEBSOCKET_ENABLED)

#include <cstdarg>
#include "core/typedefs.h"
#include "core/os/condition_variable.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/templates/rb_set.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

// 2D physics and navigation.
#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_2D_DISABLED
#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_2D_DISABLED

// 3D physics and navigation.
#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.h"
#endif // NAVIGATION_3D_DISABLED
#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

// XR
#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED

static bool has_server_feature_callback(const String& p_feature)
{
	if (Renderer::data) {
		if (Renderer::has_os_feature(p_feature)) {
			return true;
		}
	}

	return false;
}

void unregister_server_types()
{
	ShaderTypes::finalize();
}

void register_server_types()
{
	ShaderTypes::initialize();
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#if defined(RD_ENABLED)
#include "servers/display/display_server.h"
#endif

#if defined(VULKAN_ENABLED)
#define Window VulkanX11Window
#define Font VulkanX11Font
#include "servers/display/display_server.h"
#undef Font
#undef Window
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef Always
#undef Always
#endif
#endif
#if defined(D3D12_ENABLED)
#include "servers/display/display_server.h"
#endif
#if defined(METAL_ENABLED)
#include "servers/display/display_server.h"
#endif

bool DisplayServer::window_early_clear_override_enabled = false;
Color DisplayServer::window_early_clear_override_color = Color(0, 0, 0, 0);

const char* DisplayServer::server_create_names[DisplayServer::MAX_SERVERS] = {"headless"};
DisplayServer::CreateFunction DisplayServer::server_create_functions[DisplayServer::MAX_SERVERS] = {
	&DisplayServerHeadless::create_func};
DisplayServer::GetRenderingDriversFunction
	DisplayServer::server_get_drivers_functions[DisplayServer::MAX_SERVERS] = {
		&DisplayServerHeadless::get_rendering_drivers_func};

int DisplayServer::server_create_count = 1;

DisplayServerDriver::DisplayServerDriver()
{
	DisplayServer::_bind_driver(this);
}

DisplayServerDriver::~DisplayServerDriver()
{
	DisplayServer::_unbind_driver(this);
}

bool DisplayServerDriver::tts_is_speaking() const
{
	WARN_PRINT("TTS is not supported by this display server.");
	return false;
}

bool DisplayServerDriver::tts_is_paused() const
{
	WARN_PRINT("TTS is not supported by this display server.");
	return false;
}

void DisplayServerDriver::tts_pause() { WARN_PRINT("TTS is not supported by this display server."); }

void DisplayServerDriver::tts_resume() { WARN_PRINT("TTS is not supported by this display server."); }

void DisplayServerDriver::tts_speak(const String& p_text, const String& p_voice, int p_volume,
	float p_pitch, float p_rate, int64_t p_utterance_id, bool p_interrupt)
{
	WARN_PRINT("TTS is not supported by this display server.");
}

PackedStringArray DisplayServerDriver::tts_get_voices_for_language(const String& p_language) const
{
	return PackedStringArray();
}

void DisplayServerDriver::tts_post_utterance_event(
	DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos)
{
}

void DisplayServerDriver::tts_stop() { WARN_PRINT("TTS is not supported by this display server."); }

bool DisplayServerDriver::_get_window_early_clear_override(Color& r_color)
{
	if (DisplayServer::window_early_clear_override_enabled) {
		r_color = DisplayServer::window_early_clear_override_color;
		return true;
	}
	else if (Renderer::data) {
		r_color = Renderer::get_default_clear_color();
		return true;
	}
	else {
		return false;
	}
}

void DisplayServer::set_early_window_clear_color_override(bool p_enabled, Color p_color)
{
	window_early_clear_override_enabled = p_enabled;
	window_early_clear_override_color = p_color;
}

void DisplayServerDriver::mouse_set_mode(DisplayServerEnums::MouseMode p_mode)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

DisplayServerEnums::MouseMode DisplayServerDriver::mouse_get_mode() const
{
	return DisplayServerEnums::MOUSE_MODE_VISIBLE;
}

void DisplayServerDriver::mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

DisplayServerEnums::MouseMode DisplayServerDriver::mouse_get_mode_override() const
{
	return DisplayServerEnums::MOUSE_MODE_VISIBLE;
}

void DisplayServerDriver::mouse_set_mode_override_enabled(bool p_override_enabled)
{
	WARN_PRINT("Mouse is not supported by this display server.");
}

bool DisplayServerDriver::mouse_is_mode_override_enabled() const { return false; }

void DisplayServerDriver::warp_mouse(const Point2i& p_position) {}

Point2i DisplayServerDriver::mouse_get_position() const
{
	ERR_FAIL_V_MSG(Point2i(), "Mouse is not supported by this display server.");
}

void DisplayServerDriver::clipboard_set(const String& p_text)
{
	WARN_PRINT("Clipboard is not supported by this display server.");
}

String DisplayServerDriver::clipboard_get() const
{
	ERR_FAIL_V_MSG(String(), "Clipboard is not supported by this display server.");
}

Ref<Image> DisplayServerDriver::clipboard_get_image() const
{
	ERR_FAIL_V_MSG(Ref<Image>(), "Clipboard is not supported by this display server.");
}

bool DisplayServerDriver::clipboard_has() const { return !clipboard_get().is_empty(); }

bool DisplayServerDriver::clipboard_has_image() const { return clipboard_get_image().is_valid(); }

void DisplayServerDriver::clipboard_set_primary(const String& p_text)
{
	WARN_PRINT("Primary clipboard is not supported by this display server.");
}

String DisplayServerDriver::clipboard_get_primary() const
{
	ERR_FAIL_V_MSG(String(), "Primary clipboard is not supported by this display server.");
}

void DisplayServerDriver::screen_set_orientation(
	DisplayServerEnums::ScreenOrientation p_orientation, int p_screen)
{
	WARN_PRINT("Orientation not supported by this display server.");
}

DisplayServerEnums::ScreenOrientation DisplayServerDriver::screen_get_orientation(int p_screen) const
{
	return DisplayServerEnums::SCREEN_LANDSCAPE;
}

float DisplayServerDriver::screen_get_scale(int p_screen) const { return 1.0f; }

bool DisplayServerDriver::is_touchscreen_available() const
{
	return Input::is_initialized() && Input::is_emulating_touch_from_mouse();
}

void DisplayServerDriver::screen_set_keep_on(bool p_enable)
{
	WARN_PRINT("Keeping screen on not supported by this display server.");
}

bool DisplayServerDriver::screen_is_kept_on() const { return false; }

int DisplayServerDriver::get_screen_from_rect(const Rect2& p_rect) const
{
	int nearest_area = 0;
	int pos_screen = DisplayServerEnums::INVALID_SCREEN;
	for (int i = 0; i < get_screen_count(); i++) {
		Rect2i r;
		r.position = screen_get_position(i);
		r.size = screen_get_size(i);
		Rect2 inters = r.intersection(p_rect);
		int area = inters.size.width * inters.size.height;
		if (area > nearest_area) {
			pos_screen = i;
			nearest_area = area;
		}
	}
	return pos_screen;
}

DisplayServerEnums::WindowID DisplayServerDriver::create_sub_window(DisplayServerEnums::WindowMode p_mode,
	DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Rect2i& p_rect,
	bool p_exclusive, DisplayServerEnums::WindowID p_transient_parent)
{
	ERR_FAIL_V_MSG(
		DisplayServerEnums::INVALID_WINDOW_ID, "Sub-windows not supported by this display server.");
}

void DisplayServerDriver::show_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_MSG("Sub-windows not supported by this display server.");
}

void DisplayServerDriver::delete_sub_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_MSG("Sub-windows not supported by this display server.");
}

void DisplayServerDriver::window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive)
{
	// Do nothing, if not supported.
}

void DisplayServerDriver::window_set_mouse_passthrough(
	const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_MSG("Mouse passthrough not supported by this display server.");
}

void DisplayServerDriver::gl_window_make_current(DisplayServerEnums::WindowID p_window_id)
{
	// noop except in gles
}

void DisplayServerDriver::window_set_ime_active(
	const bool p_active, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("IME not supported by this display server.");
}

void DisplayServerDriver::window_set_ime_position(
	const Point2i& p_pos, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("IME not supported by this display server.");
}

#ifndef DISABLE_DEPRECATED

RID DisplayServerDriver::accessibility_create_element(
	DisplayServerEnums::WindowID p_window, DisplayServerEnums::AccessibilityRole p_role)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_element(
			p_window, (AccessibilityServerEnums::AccessibilityRole)p_role);
	}
	else {
		return RID();
	}
}

RID DisplayServerDriver::accessibility_create_sub_element(
	const RID& p_parent_rid, DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_sub_element(
			p_parent_rid, (AccessibilityServerEnums::AccessibilityRole)p_role, p_insert_pos);
	}
	else {
		return RID();
	}
}

RID DisplayServerDriver::accessibility_create_sub_text_edit_elements(const RID& p_parent_rid,
	const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::create_sub_text_edit_elements(
			p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, p_is_last_line);
	}
	else {
		return RID();
	}
}

bool DisplayServerDriver::accessibility_has_element(const RID& p_id) const
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::has_element(p_id);
	}
	else {
		return false;
	}
}

void DisplayServerDriver::accessibility_free_element(const RID& p_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::free_element(p_id);
	}
}

void DisplayServerDriver::accessibility_update_set_focus(const RID& p_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_focus(p_id);
	}
}

RID DisplayServerDriver::accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id) const
{
	if (AccessibilityServer::is_initialized()) {
		return AccessibilityServer::get_window_root(p_window_id);
	}
	else {
		return RID();
	}
}

void DisplayServerDriver::accessibility_set_window_rect(
	DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::set_window_rect(p_window_id, p_rect_out, p_rect_in);
	}
}

void DisplayServerDriver::accessibility_set_window_focused(
	DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::set_window_focused(p_window_id, p_focused);
	}
}

void DisplayServerDriver::accessibility_window_activation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::window_activation_completed(p_window_id);
	}
}

void DisplayServerDriver::accessibility_window_deactivation_completed(
	DisplayServerEnums::WindowID p_window_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::window_deactivation_completed(p_window_id);
	}
}

void DisplayServerDriver::accessibility_update_set_role(
	const RID& p_id, DisplayServerEnums::AccessibilityRole p_role)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_role(
			p_id, (AccessibilityServerEnums::AccessibilityRole)p_role);
	}
}

void DisplayServerDriver::accessibility_update_set_name(const RID& p_id, const String& p_name)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_name(p_id, p_name);
	}
}

void DisplayServerDriver::accessibility_update_set_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_extra_info(
	const RID& p_id, const String& p_name_extra_info)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_extra_info(p_id, p_name_extra_info);
	}
}

void DisplayServerDriver::accessibility_update_set_value(const RID& p_id, const String& p_value)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_value(p_id, p_value);
	}
}

void DisplayServerDriver::accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_tooltip(p_id, p_tooltip);
	}
}

void DisplayServerDriver::accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_bounds(p_id, p_rect);
	}
}

void DisplayServerDriver::accessibility_update_set_transform(
	const RID& p_id, const Transform2D& p_transform)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_transform(p_id, p_transform);
	}
}

void DisplayServerDriver::accessibility_update_add_child(const RID& p_id, const RID& p_child_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_child(p_id, p_child_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_controls(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_controls(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_details(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_details(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_described_by(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_described_by(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_flow_to(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_flow_to(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_labeled_by(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_labeled_by(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_add_related_radio_group(
	const RID& p_id, const RID& p_related_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_related_radio_group(p_id, p_related_id);
	}
}

void DisplayServerDriver::accessibility_update_set_active_descendant(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_active_descendant(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_next_on_line(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_previous_on_line(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_previous_on_line(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_member_of(p_id, p_group_id);
	}
}

void DisplayServerDriver::accessibility_update_set_in_page_link_target(
	const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_in_page_link_target(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_error_message(p_id, p_other_id);
	}
}

void DisplayServerDriver::accessibility_update_set_live(
	const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_live(
			p_id, (AccessibilityServerEnums::AccessibilityLiveMode)p_live);
	}
}

void DisplayServerDriver::accessibility_update_add_custom_action(
	const RID& p_id, int p_action_id, const String& p_action_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_add_custom_action(
			p_id, p_action_id, p_action_description);
	}
}

void DisplayServerDriver::accessibility_update_set_table_row_count(const RID& p_id, int p_count)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_row_count(p_id, p_count);
	}
}

void DisplayServerDriver::accessibility_update_set_table_column_count(const RID& p_id, int p_count)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_column_count(p_id, p_count);
	}
}

void DisplayServerDriver::accessibility_update_set_table_row_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_row_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_column_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_column_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_cell_position(
	const RID& p_id, int p_row_index, int p_column_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_cell_position(
			p_id, p_row_index, p_column_index);
	}
}

void DisplayServerDriver::accessibility_update_set_table_cell_span(
	const RID& p_id, int p_row_span, int p_column_span)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_table_cell_span(
			p_id, p_row_span, p_column_span);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_count(const RID& p_id, int p_size)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_count(p_id, p_size);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_index(const RID& p_id, int p_index)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_index(p_id, p_index);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_level(const RID& p_id, int p_level)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_level(p_id, p_level);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_selected(p_id, p_selected);
	}
}

void DisplayServerDriver::accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_item_expanded(p_id, p_expanded);
	}
}

void DisplayServerDriver::accessibility_update_set_popup_type(
	const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_popup_type(
			p_id, (AccessibilityServerEnums::AccessibilityPopupType)p_popup);
	}
}

void DisplayServerDriver::accessibility_update_set_checked(const RID& p_id, bool p_checekd)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_checked(p_id, p_checekd);
	}
}

void DisplayServerDriver::accessibility_update_set_num_value(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_value(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_num_step(const RID& p_id, double p_step)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_step(p_id, p_step);
	}
}

void DisplayServerDriver::accessibility_update_set_num_jump(const RID& p_id, double p_jump)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_num_jump(p_id, p_jump);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_x(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_x(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_x_range(
	const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_x_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_y(const RID& p_id, double p_position)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_y(p_id, p_position);
	}
}

void DisplayServerDriver::accessibility_update_set_scroll_y_range(
	const RID& p_id, double p_min, double p_max)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_scroll_y_range(p_id, p_min, p_max);
	}
}

void DisplayServerDriver::accessibility_update_set_text_decorations(
	const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_decorations(
			p_id, p_underline, p_strikethrough, p_overline, Color(0, 0, 0, 1));
	}
}

void DisplayServerDriver::accessibility_update_set_text_align(
	const RID& p_id, HorizontalAlignment p_align)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_align(p_id, p_align);
	}
}

void DisplayServerDriver::accessibility_update_set_text_selection(const RID& p_id,
	const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_selection(
			p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
	}
}

void DisplayServerDriver::accessibility_update_set_flag(
	const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_flag(
			p_id, (AccessibilityServerEnums::AccessibilityFlags)p_flag, p_value);
	}
}

void DisplayServerDriver::accessibility_update_set_classname(const RID& p_id, const String& p_classname)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_classname(p_id, p_classname);
	}
}

void DisplayServerDriver::accessibility_update_set_placeholder(
	const RID& p_id, const String& p_placeholder)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_placeholder(p_id, p_placeholder);
	}
}

void DisplayServerDriver::accessibility_update_set_language(const RID& p_id, const String& p_language)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_language(p_id, p_language);
	}
}

void DisplayServerDriver::accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_text_orientation(p_id, p_vertical);
	}
}

void DisplayServerDriver::accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_list_orientation(p_id, p_vertical);
	}
}

void DisplayServerDriver::accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_shortcut(p_id, p_shortcut);
	}
}

void DisplayServerDriver::accessibility_update_set_url(const RID& p_id, const String& p_url)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_url(p_id, p_url);
	}
}

void DisplayServerDriver::accessibility_update_set_role_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_role_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_state_description(
	const RID& p_id, const String& p_description)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_state_description(p_id, p_description);
	}
}

void DisplayServerDriver::accessibility_update_set_color_value(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_color_value(p_id, p_color);
	}
}

void DisplayServerDriver::accessibility_update_set_background_color(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_background_color(p_id, p_color);
	}
}

void DisplayServerDriver::accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	if (AccessibilityServer::is_initialized()) {
		AccessibilityServer::update_set_foreground_color(p_id, p_color);
	}
}

#endif // DISABLE_DEPRECATED

Point2i DisplayServerDriver::ime_get_selection() const
{
	ERR_FAIL_V_MSG(
		Point2i(), "IME or NOTIFICATION_WM_IME_UPDATE not supported by this display server.");
}

String DisplayServerDriver::ime_get_text() const
{
	ERR_FAIL_V_MSG(
		String(), "IME or NOTIFICATION_WM_IME_UPDATE not supported by this display server.");
}

void DisplayServerDriver::virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect,
	DisplayServerEnums::VirtualKeyboardType p_type, int p_max_length, int p_cursor_start,
	int p_cursor_end)
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
}

void DisplayServerDriver::virtual_keyboard_hide()
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
}

// returns height of the currently shown keyboard (0 if keyboard is hidden)
int DisplayServerDriver::virtual_keyboard_get_height() const
{
	WARN_PRINT("Virtual keyboard not supported by this display server.");
	return 0;
}

bool DisplayServerDriver::has_hardware_keyboard() const { return true; }

void DisplayServerDriver::cursor_set_shape(DisplayServerEnums::CursorShape p_shape)
{
	WARN_PRINT("Cursor shape not supported by this display server.");
}

DisplayServerEnums::CursorShape DisplayServerDriver::cursor_get_shape() const
{
	return DisplayServerEnums::CURSOR_ARROW;
}

void DisplayServerDriver::cursor_set_custom_image(const Ref<Resource>& p_cursor,
	DisplayServerEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	WARN_PRINT("Custom cursor shape not supported by this display server.");
}

bool DisplayServerDriver::get_swap_cancel_ok() { return false; }

void DisplayServerDriver::enable_for_stealing_focus(ProcessID pid) {}

Error DisplayServerDriver::embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid,
	const Rect2i& p_rect, bool p_visible, bool p_grab_focus)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

Error DisplayServerDriver::request_close_embedded_process(ProcessID p_pid)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

Error DisplayServerDriver::remove_embedded_process(ProcessID p_pid)
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return ERR_UNAVAILABLE;
}

ProcessID DisplayServerDriver::get_focused_process_id()
{
	WARN_PRINT("Embedded process not supported by this display server.");
	return 0;
}

void DisplayServerDriver::beep() const {}

int DisplayServerDriver::keyboard_get_layout_count() const { return 0; }

int DisplayServerDriver::keyboard_get_current_layout() const { return -1; }

void DisplayServerDriver::keyboard_set_current_layout(int p_index) {}

String DisplayServerDriver::keyboard_get_layout_language(int p_index) const { return ""; }

String DisplayServerDriver::keyboard_get_layout_name(int p_index) const { return "Not supported"; }

Key DisplayServerDriver::keyboard_get_keycode_from_physical(Key p_keycode) const
{
	ERR_FAIL_V_MSG(p_keycode, "Not supported by this display server.");
}

Key DisplayServerDriver::keyboard_get_label_from_physical(Key p_keycode) const
{
	ERR_FAIL_V_MSG(p_keycode, "Not supported by this display server.");
}

void DisplayServerDriver::show_emoji_and_symbol_picker() const {}

void DisplayServerDriver::force_process_and_drop_events() {}

void DisplayServerDriver::release_rendering_thread()
{
	WARN_PRINT("Rendering thread not supported by this display server.");
}

void DisplayServerDriver::swap_buffers()
{
	WARN_PRINT("Swap buffers not supported by this display server.");
}

void DisplayServerDriver::set_native_icon(const String& p_filename)
{
	WARN_PRINT("Native icon not supported by this display server.");
}

void DisplayServerDriver::set_icon(const Ref<Image>& p_icon)
{
	WARN_PRINT("Icon not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_icon(
	DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_tooltip(
	DisplayServerEnums::IndicatorID p_id, const String& p_tooltip)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

void DisplayServerDriver::status_indicator_set_menu(
	DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

Rect2 DisplayServerDriver::status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id) const
{
	WARN_PRINT("Status indicator not supported by this display server.");
	return Rect2();
}

void DisplayServerDriver::delete_status_indicator(DisplayServerEnums::IndicatorID p_id)
{
	WARN_PRINT("Status indicator not supported by this display server.");
}

int64_t DisplayServerDriver::window_get_native_handle(
	DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window) const
{
	WARN_PRINT("Native handle not supported by this display server.");
	return 0;
}

void DisplayServerDriver::window_set_vsync_mode(
	DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("Changing the V-Sync mode is not supported by this display server.");
}

DisplayServerEnums::VSyncMode DisplayServerDriver::window_get_vsync_mode(
	DisplayServerEnums::WindowID p_window) const
{
	WARN_PRINT("Changing the V-Sync mode is not supported by this display server.");
	return DisplayServerEnums::VSyncMode::VSYNC_ENABLED;
}

bool DisplayServerDriver::window_is_hdr_output_supported(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

void DisplayServerDriver::window_request_hdr_output(
	const bool p_enable, DisplayServerEnums::WindowID p_window)
{
	if (p_enable) {
		WARN_PRINT("HDR output requested, but it is not supported by this display server.");
	}
}

bool DisplayServerDriver::window_is_hdr_output_requested(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

bool DisplayServerDriver::window_is_hdr_output_enabled(DisplayServerEnums::WindowID p_window) const
{
	return false;
}

void DisplayServerDriver::window_set_hdr_output_reference_luminance(
	const float p_reference_luminance, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT("Attempting to set reference luminance, but HDR output is not supported by this "
			   "display server.");
}

float DisplayServerDriver::window_get_hdr_output_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return -1.0f;
}

float DisplayServerDriver::window_get_hdr_output_current_reference_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return 0.0f;
}

void DisplayServerDriver::window_set_hdr_output_max_luminance(
	const float p_max_luminance, DisplayServerEnums::WindowID p_window)
{
	WARN_PRINT(
		"Attempting to set max luminance, but HDR output is not supported by this display server.");
}

float DisplayServerDriver::window_get_hdr_output_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return -1.0f;
}

float DisplayServerDriver::window_get_hdr_output_current_max_luminance(
	DisplayServerEnums::WindowID p_window) const
{
	return 0.0f;
}

float DisplayServerDriver::window_get_output_max_linear_value(DisplayServerEnums::WindowID p_window) const
{
	return 1.0f;
}

DisplayServerEnums::WindowID DisplayServerDriver::get_focused_window() const
{
	return DisplayServerEnums::MAIN_WINDOW_ID; // Proper value for single windows.
}

void DisplayServerDriver::set_context(DisplayServerEnums::Context p_context) {}

Ref<Image> DisplayServerDriver::_get_cursor_image_from_resource(
	const Ref<Resource>& p_cursor, const Vector2& p_hotspot)
{
	Ref<Image> image;
	ERR_FAIL_COND_V_MSG(p_hotspot.x < 0 || p_hotspot.y < 0, image, "Hotspot outside cursor image.");

	Ref<Texture2D> texture = p_cursor;
	if (texture.is_valid()) {
		image = texture->get_image();
	}
	else {
		image = p_cursor;
	}
	ERR_FAIL_COND_V(image.is_null(), image);

	Size2 image_size = image->get_size();
	ERR_FAIL_COND_V_MSG(p_hotspot.x > image_size.width || p_hotspot.y > image_size.height, image,
		"Hotspot outside cursor image.");
	ERR_FAIL_COND_V_MSG(image_size.width > 256 || image_size.height > 256, image,
		"Cursor image too big. Max supported size is 256x256.");
	return image;
}

uint32_t DisplayServerDriver::mouse_get_button_state() const { return 0; }

void DisplayServer::_bind_driver(DisplayServerDriver* p_driver)
{
	driver = p_driver;
	Input::set_mouse_mode_func = _input_set_mouse_mode;
	Input::get_mouse_mode_func = _input_get_mouse_mode;
	Input::set_mouse_mode_override_func = _input_set_mouse_mode_override;
	Input::get_mouse_mode_override_func = _input_get_mouse_mode_override;
	Input::set_mouse_mode_override_enabled_func = _input_set_mouse_mode_override_enabled;
	Input::is_mouse_mode_override_enabled_func = _input_is_mouse_mode_override_enabled;
	Input::warp_mouse_func = _input_warp;
	Input::get_current_cursor_shape_func = _input_get_current_cursor_shape;
	Input::set_custom_mouse_cursor_func = _input_set_custom_mouse_cursor_func;
}

void DisplayServer::_unbind_driver(DisplayServerDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

void DisplayServer::register_create_function(
	const char* p_name, CreateFunction p_function, GetRenderingDriversFunction p_get_drivers)
{
	ERR_FAIL_COND(server_create_count == MAX_SERVERS);
	// Headless display server is always last
	server_create_names[server_create_count] = server_create_names[server_create_count - 1];
	server_create_functions[server_create_count] = server_create_functions[server_create_count - 1];
	server_get_drivers_functions[server_create_count] = server_get_drivers_functions[server_create_count - 1];
	server_create_names[server_create_count - 1] = p_name;
	server_create_functions[server_create_count - 1] = p_function;
	server_get_drivers_functions[server_create_count - 1] = p_get_drivers;
	server_create_count++;
}

int DisplayServer::get_create_function_count() { return server_create_count; }

const char* DisplayServer::get_create_function_name(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	return server_create_names[p_index];
}

Vector<String> DisplayServer::get_create_function_rendering_drivers(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, Vector<String>());
	return server_get_drivers_functions[p_index]();
}

DisplayServerDriver* DisplayServer::create(int p_index, const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
	DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
	DisplayServerDriver* drv = server_create_functions[p_index](
		p_rendering_driver, p_mode, p_vsync_mode, p_flags, p_position, p_resolution, p_screen,
		p_context, p_parent_window, r_error);
	if (r_error != OK) {
		if (drv) {
			memdelete(drv);
		}
		return nullptr;
	}
	if (drv) {
		_bind_driver(drv);
	}
	return drv;
}

void DisplayServer::finalize()
{
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
}

void DisplayServer::_input_set_mouse_mode(InputClassEnums::MouseMode p_mode)
{
	if (driver) {
		driver->mouse_set_mode(DisplayServerEnums::MouseMode(p_mode));
	}
}

InputClassEnums::MouseMode DisplayServer::_input_get_mouse_mode()
{
	if (driver) {
		return InputClassEnums::MouseMode(driver->mouse_get_mode());
	}
	return InputClassEnums::MouseMode(DisplayServerEnums::MOUSE_MODE_VISIBLE);
}

void DisplayServer::_input_set_mouse_mode_override(InputClassEnums::MouseMode p_mode)
{
	if (driver) {
		driver->mouse_set_mode_override(DisplayServerEnums::MouseMode(p_mode));
	}
}

InputClassEnums::MouseMode DisplayServer::_input_get_mouse_mode_override()
{
	if (driver) {
		return InputClassEnums::MouseMode(driver->mouse_get_mode_override());
	}
	return InputClassEnums::MouseMode(DisplayServerEnums::MOUSE_MODE_VISIBLE);
}

void DisplayServer::_input_set_mouse_mode_override_enabled(bool p_enabled)
{
	if (driver) {
		driver->mouse_set_mode_override_enabled(p_enabled);
	}
}

bool DisplayServer::_input_is_mouse_mode_override_enabled()
{
	return driver ? driver->mouse_is_mode_override_enabled() : false;
}

void DisplayServer::_input_warp(const Vector2& p_to_pos)
{
	if (driver) {
		driver->warp_mouse(p_to_pos);
	}
}

InputClassEnums::CursorShape DisplayServer::_input_get_current_cursor_shape()
{
	if (driver) {
		return (InputClassEnums::CursorShape)driver->cursor_get_shape();
	}
	return (InputClassEnums::CursorShape)DisplayServerEnums::CURSOR_ARROW;
}

void DisplayServer::_input_set_custom_mouse_cursor_func(
	const Ref<Resource>& p_image, InputClassEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	if (driver) {
		driver->cursor_set_custom_image(
			p_image, (DisplayServerEnums::CursorShape)p_shape, p_hotspot);
	}
}

bool DisplayServer::is_rendering_device_supported()
{
#if defined(RD_ENABLED)
	if (RD::data) {
		return true;
	}

	if (supported_rendering_device == DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS) {
		return true;
	}
	else if (supported_rendering_device ==
			   DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE) {
		return false;
	}

	Error err;

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED)
	// On some drivers combining OpenGL and RenderingDevice can result in crash, offload the check
	// to the subprocess.
	List<String> arguments;
	arguments.push_back("--test-rd-support");
	if (is_initialized()) {
		arguments.push_back("--display-driver");
		arguments.push_back(get_name().to_lower());
	}

	String pipe;
	int exitcode = 0;
	err = OS::execute(
		OS::get_executable_path(), arguments, &pipe, &exitcode);
	if (err == OK && exitcode == 0) {
		supported_rendering_device = DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS;
		return true;
	}
	else {
		supported_rendering_device = DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE;
	}
#else // WINDOWS_ENABLED

	RenderingContextDriver* rcd = nullptr;

#if defined(VULKAN_ENABLED)
	rcd = memnew(RenderingContextDriverVulkan);
#endif
#ifdef D3D12_ENABLED
	if (rcd == nullptr) {
		rcd = memnew(RenderingContextDriverD3D12);
	}
#endif
#ifdef METAL_ENABLED
	if (rcd == nullptr) {
		GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wunguarded-availability")
		// Eliminate "RenderingContextDriverMetal is only available on iOS 14.0 or newer".
		rcd = memnew(RenderingContextDriverMetal);
		GODOT_CLANG_WARNING_POP
	}
#endif

	if (rcd != nullptr) {
		err = rcd->initialize();
		if (err == OK) {
			err = RenderingDevice::initialize(rcd, rcd->device_get(0));
			RenderingDevice::finalize();
			if (err == OK) {
				// Creating a RenderingDevice is quite slow.
				// Cache the result for future usage, so that it's much faster on subsequent calls.
				supported_rendering_device =
					DisplayServerEnums::RenderingDeviceCreationStatus::SUCCESS;
				memdelete(rcd);
				rcd = nullptr;
				return true;
			}
			else {
				supported_rendering_device =
					DisplayServerEnums::RenderingDeviceCreationStatus::FAILURE;
			}
		}

		memdelete(rcd);
		rcd = nullptr;
	}

#endif // WINDOWS_ENABLED
#endif // RD_ENABLED
	return false;
}

bool DisplayServer::can_create_rendering_device() { return true; }

String DisplayServer::get_name()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->get_name();
}

void DisplayServer::set_context(DisplayServerEnums::Context p_context)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_context(p_context);
}

void DisplayServer::set_native_icon(const String& p_filename)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_native_icon(p_filename);
}

void DisplayServer::set_icon(const Ref<Image>& p_icon)
{
	ERR_FAIL_COND(!is_initialized());
	driver->set_icon(p_icon);
}

bool DisplayServer::has_feature(DisplayServerEnums::Feature p_feature)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->has_feature(p_feature);
}

void DisplayServer::process_events()
{
	ERR_FAIL_COND(!is_initialized());
	driver->process_events();
}

void DisplayServer::force_process_and_drop_events()
{
	ERR_FAIL_COND(!is_initialized());
	driver->force_process_and_drop_events();
}

void DisplayServer::release_rendering_thread()
{
	ERR_FAIL_COND(!is_initialized());
	driver->release_rendering_thread();
}

void DisplayServer::swap_buffers()
{
	ERR_FAIL_COND(!is_initialized());
	driver->swap_buffers();
}

void DisplayServer::beep()
{
	ERR_FAIL_COND(!is_initialized());
	driver->beep();
}

bool DisplayServer::tts_is_speaking()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->tts_is_speaking();
}

bool DisplayServer::tts_is_paused()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->tts_is_paused();
}

PackedStringArray DisplayServer::tts_get_voices_for_language(const String& p_language)
{
	ERR_FAIL_COND_V(!is_initialized(), PackedStringArray());
	return driver->tts_get_voices_for_language(p_language);
}

void DisplayServer::tts_speak(const String& p_text, const String& p_voice, int p_volume, float p_pitch, float p_rate, int64_t p_utterance_id, bool p_interrupt)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_speak(p_text, p_voice, p_volume, p_pitch, p_rate, p_utterance_id, p_interrupt);
}

void DisplayServer::tts_pause()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_pause();
}

void DisplayServer::tts_resume()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_resume();
}

void DisplayServer::tts_stop()
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_stop();
}

void DisplayServer::tts_post_utterance_event(DisplayServerEnums::TTSUtteranceEvent p_event, int64_t p_id, int p_pos)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tts_post_utterance_event(p_event, p_id, p_pos);
}

bool DisplayServer::is_dark_mode_supported()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_dark_mode_supported();
}

bool DisplayServer::is_dark_mode()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_dark_mode();
}

Color DisplayServer::get_accent_color()
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->get_accent_color();
}

Color DisplayServer::get_base_color()
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->get_base_color();
}

void DisplayServer::mouse_set_mode(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode(p_mode);
}

DisplayServerEnums::MouseMode DisplayServer::mouse_get_mode()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::MOUSE_MODE_VISIBLE);
	return driver->mouse_get_mode();
}

void DisplayServer::mouse_set_mode_override(DisplayServerEnums::MouseMode p_mode)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode_override(p_mode);
}

DisplayServerEnums::MouseMode DisplayServer::mouse_get_mode_override()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::MOUSE_MODE_VISIBLE);
	return driver->mouse_get_mode_override();
}

void DisplayServer::mouse_set_mode_override_enabled(bool p_override_enabled)
{
	ERR_FAIL_COND(!is_initialized());
	driver->mouse_set_mode_override_enabled(p_override_enabled);
}

bool DisplayServer::mouse_is_mode_override_enabled()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->mouse_is_mode_override_enabled();
}

void DisplayServer::warp_mouse(const Point2i& p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->warp_mouse(p_position);
}

Point2i DisplayServer::mouse_get_position()
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->mouse_get_position();
}

uint32_t DisplayServer::mouse_get_button_state()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->mouse_get_button_state();
}

void DisplayServer::cursor_set_shape(DisplayServerEnums::CursorShape p_shape)
{
	ERR_FAIL_COND(!is_initialized());
	driver->cursor_set_shape(p_shape);
}

DisplayServerEnums::CursorShape DisplayServer::cursor_get_shape()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::CURSOR_ARROW);
	return driver->cursor_get_shape();
}

void DisplayServer::cursor_set_custom_image(const Ref<Resource>& p_cursor, DisplayServerEnums::CursorShape p_shape, const Vector2& p_hotspot)
{
	ERR_FAIL_COND(!is_initialized());
	driver->cursor_set_custom_image(p_cursor, p_shape, p_hotspot);
}

Point2i DisplayServer::ime_get_selection()
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->ime_get_selection();
}

String DisplayServer::ime_get_text()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->ime_get_text();
}

void DisplayServer::virtual_keyboard_show(const String& p_existing_text, const Rect2& p_screen_rect, DisplayServerEnums::VirtualKeyboardType p_type, int p_max_length, int p_cursor_start, int p_cursor_end)
{
	ERR_FAIL_COND(!is_initialized());
	driver->virtual_keyboard_show(p_existing_text, p_screen_rect, p_type, p_max_length, p_cursor_start, p_cursor_end);
}

void DisplayServer::virtual_keyboard_hide()
{
	ERR_FAIL_COND(!is_initialized());
	driver->virtual_keyboard_hide();
}

int DisplayServer::virtual_keyboard_get_height()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->virtual_keyboard_get_height();
}

bool DisplayServer::has_hardware_keyboard()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->has_hardware_keyboard();
}

int DisplayServer::keyboard_get_layout_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->keyboard_get_layout_count();
}

int DisplayServer::keyboard_get_current_layout()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->keyboard_get_current_layout();
}

void DisplayServer::keyboard_set_current_layout(int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->keyboard_set_current_layout(p_index);
}

String DisplayServer::keyboard_get_layout_language(int p_index)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->keyboard_get_layout_language(p_index);
}

String DisplayServer::keyboard_get_layout_name(int p_index)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->keyboard_get_layout_name(p_index);
}

Key DisplayServer::keyboard_get_keycode_from_physical(Key p_keycode)
{
	ERR_FAIL_COND_V(!is_initialized(), p_keycode);
	return driver->keyboard_get_keycode_from_physical(p_keycode);
}

Key DisplayServer::keyboard_get_label_from_physical(Key p_keycode)
{
	ERR_FAIL_COND_V(!is_initialized(), p_keycode);
	return driver->keyboard_get_label_from_physical(p_keycode);
}

int DisplayServer::tablet_get_driver_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->tablet_get_driver_count();
}

String DisplayServer::tablet_get_driver_name(int p_driver)
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->tablet_get_driver_name(p_driver);
}

String DisplayServer::tablet_get_current_driver()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->tablet_get_current_driver();
}

void DisplayServer::tablet_set_current_driver(const String& p_driver)
{
	ERR_FAIL_COND(!is_initialized());
	driver->tablet_set_current_driver(p_driver);
}

void DisplayServer::clipboard_set(const String& p_text)
{
	ERR_FAIL_COND(!is_initialized());
	driver->clipboard_set(p_text);
}

String DisplayServer::clipboard_get()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->clipboard_get();
}

Ref<Image> DisplayServer::clipboard_get_image()
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->clipboard_get_image();
}

bool DisplayServer::clipboard_has()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->clipboard_has();
}

bool DisplayServer::clipboard_has_image()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->clipboard_has_image();
}

void DisplayServer::clipboard_set_primary(const String& p_text)
{
	ERR_FAIL_COND(!is_initialized());
	driver->clipboard_set_primary(p_text);
}

String DisplayServer::clipboard_get_primary()
{
	ERR_FAIL_COND_V(!is_initialized(), String());
	return driver->clipboard_get_primary();
}

Rect2i DisplayServer::get_display_safe_area(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->get_display_safe_area(p_screen);
}

int DisplayServer::get_screen_count()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_screen_count();
}

int DisplayServer::get_primary_screen()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_primary_screen();
}

int DisplayServer::get_keyboard_focus_screen()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_keyboard_focus_screen();
}

int DisplayServer::get_screen_from_rect(const Rect2& p_rect)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_screen_from_rect(p_rect);
}

Point2i DisplayServer::screen_get_position(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->screen_get_position(p_screen);
}

Size2i DisplayServer::screen_get_size(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->screen_get_size(p_screen);
}

Rect2i DisplayServer::screen_get_usable_rect(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->screen_get_usable_rect(p_screen);
}

int DisplayServer::screen_get_dpi(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->screen_get_dpi(p_screen);
}

float DisplayServer::screen_get_scale(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->screen_get_scale(p_screen);
}

float DisplayServer::screen_get_max_scale()
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->screen_get_max_scale();
}

float DisplayServer::screen_get_refresh_rate(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), SCREEN_REFRESH_RATE_FALLBACK);
	return driver->screen_get_refresh_rate(p_screen);
}

Color DisplayServer::screen_get_pixel(const Point2i& p_position)
{
	ERR_FAIL_COND_V(!is_initialized(), Color());
	return driver->screen_get_pixel(p_position);
}

Ref<Image> DisplayServer::screen_get_image(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->screen_get_image(p_screen);
}

Ref<Image> DisplayServer::screen_get_image_rect(const Rect2i& p_rect)
{
	ERR_FAIL_COND_V(!is_initialized(), Ref<Image>());
	return driver->screen_get_image_rect(p_rect);
}

bool DisplayServer::is_touchscreen_available()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_touchscreen_available();
}

void DisplayServer::screen_set_orientation(DisplayServerEnums::ScreenOrientation p_orientation, int p_screen)
{
	ERR_FAIL_COND(!is_initialized());
	driver->screen_set_orientation(p_orientation, p_screen);
}

DisplayServerEnums::ScreenOrientation DisplayServer::screen_get_orientation(int p_screen)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::SCREEN_LANDSCAPE);
	return driver->screen_get_orientation(p_screen);
}

void DisplayServer::screen_set_keep_on(bool p_enable)
{
	ERR_FAIL_COND(!is_initialized());
	driver->screen_set_keep_on(p_enable);
}

bool DisplayServer::screen_is_kept_on()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->screen_is_kept_on();
}

Vector<DisplayServerEnums::WindowID> DisplayServer::get_window_list()
{
	ERR_FAIL_COND_V(!is_initialized(), Vector<DisplayServerEnums::WindowID>());
	return driver->get_window_list();
}

DisplayServerEnums::WindowID DisplayServer::create_sub_window(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Rect2i& p_rect, bool p_exclusive, DisplayServerEnums::WindowID p_transient_parent)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->create_sub_window(p_mode, p_vsync_mode, p_flags, p_rect, p_exclusive, p_transient_parent);
}

void DisplayServer::show_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->show_window(p_id);
}

void DisplayServer::delete_sub_window(DisplayServerEnums::WindowID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->delete_sub_window(p_id);
}

DisplayServerEnums::WindowID DisplayServer::window_get_active_popup()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->window_get_active_popup();
}

void DisplayServer::window_set_popup_safe_rect(DisplayServerEnums::WindowID p_window, const Rect2i& p_rect)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_popup_safe_rect(p_window, p_rect);
}

Rect2i DisplayServer::window_get_popup_safe_rect(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2i());
	return driver->window_get_popup_safe_rect(p_window);
}

int64_t DisplayServer::window_get_native_handle(DisplayServerEnums::HandleType p_handle_type, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->window_get_native_handle(p_handle_type, p_window);
}

DisplayServerEnums::WindowID DisplayServer::get_window_at_screen_position(const Point2i& p_position)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->get_window_at_screen_position(p_position);
}

void DisplayServer::window_set_title(const String& p_title, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_title(p_title, p_window);
}

Size2i DisplayServer::window_get_title_size(const String& p_title, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_title_size(p_title, p_window);
}

void DisplayServer::window_set_mouse_passthrough(const Vector<Vector2>& p_region, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_mouse_passthrough(p_region, p_window);
}

int DisplayServer::window_get_current_screen(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->window_get_current_screen(p_window);
}

void DisplayServer::window_set_current_screen(int p_screen, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_current_screen(p_screen, p_window);
}

Point2i DisplayServer::window_get_position(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->window_get_position(p_window);
}

Point2i DisplayServer::window_get_position_with_decorations(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Point2i());
	return driver->window_get_position_with_decorations(p_window);
}

void DisplayServer::window_set_position(const Point2i& p_position, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_position(p_position, p_window);
}

void DisplayServer::window_set_transient(DisplayServerEnums::WindowID p_window, DisplayServerEnums::WindowID p_parent)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_transient(p_window, p_parent);
}

void DisplayServer::window_set_exclusive(DisplayServerEnums::WindowID p_window, bool p_exclusive)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_exclusive(p_window, p_exclusive);
}

void DisplayServer::window_set_max_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_max_size(p_size, p_window);
}

Size2i DisplayServer::window_get_max_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_max_size(p_window);
}

void DisplayServer::window_set_min_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_min_size(p_size, p_window);
}

Size2i DisplayServer::window_get_min_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_min_size(p_window);
}

void DisplayServer::window_set_size(const Size2i p_size, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_size(p_size, p_window);
}

Size2i DisplayServer::window_get_size(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_size(p_window);
}

Size2i DisplayServer::window_get_size_with_decorations(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Size2i());
	return driver->window_get_size_with_decorations(p_window);
}

float DisplayServer::window_get_scale(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->window_get_scale(p_window);
}

void DisplayServer::window_set_mode(DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_mode(p_mode, p_window);
}

DisplayServerEnums::WindowMode DisplayServer::window_get_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::WINDOW_MODE_WINDOWED);
	return driver->window_get_mode(p_window);
}

void DisplayServer::window_set_vsync_mode(DisplayServerEnums::VSyncMode p_vsync_mode, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_vsync_mode(p_vsync_mode, p_window);
}

DisplayServerEnums::VSyncMode DisplayServer::window_get_vsync_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::VSyncMode::VSYNC_ENABLED);
	return driver->window_get_vsync_mode(p_window);
}

bool DisplayServer::window_is_hdr_output_supported(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_supported(p_window);
}

void DisplayServer::window_request_hdr_output(const bool p_enable, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_request_hdr_output(p_enable, p_window);
}

bool DisplayServer::window_is_hdr_output_requested(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_requested(p_window);
}

bool DisplayServer::window_is_hdr_output_enabled(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_hdr_output_enabled(p_window);
}

void DisplayServer::window_set_hdr_output_reference_luminance(const float p_reference_luminance, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_hdr_output_reference_luminance(p_reference_luminance, p_window);
}

float DisplayServer::window_get_hdr_output_reference_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), -1.0f);
	return driver->window_get_hdr_output_reference_luminance(p_window);
}

float DisplayServer::window_get_hdr_output_current_reference_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0.0f);
	return driver->window_get_hdr_output_current_reference_luminance(p_window);
}

void DisplayServer::window_set_hdr_output_max_luminance(const float p_max_luminance, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_hdr_output_max_luminance(p_max_luminance, p_window);
}

float DisplayServer::window_get_hdr_output_max_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), -1.0f);
	return driver->window_get_hdr_output_max_luminance(p_window);
}

float DisplayServer::window_get_hdr_output_current_max_luminance(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 0.0f);
	return driver->window_get_hdr_output_current_max_luminance(p_window);
}

void DisplayServer::window_set_icon(const Ref<Image>& p_icon, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_icon(p_icon, p_window);
}

float DisplayServer::window_get_output_max_linear_value(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), 1.0f);
	return driver->window_get_output_max_linear_value(p_window);
}

bool DisplayServer::window_is_maximize_allowed(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_maximize_allowed(p_window);
}

void DisplayServer::window_set_flag(DisplayServerEnums::WindowFlags p_flag, bool p_enabled, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_flag(p_flag, p_enabled, p_window);
}

bool DisplayServer::window_get_flag(DisplayServerEnums::WindowFlags p_flag, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_get_flag(p_flag, p_window);
}

void DisplayServer::window_request_attention(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_request_attention(p_window);
}

void DisplayServer::window_set_taskbar_progress_value(float p_value, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_taskbar_progress_value(p_value, p_window);
}

void DisplayServer::window_set_taskbar_progress_state(DisplayServerEnums::ProgressState p_state, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_taskbar_progress_state(p_state, p_window);
}

void DisplayServer::window_move_to_foreground(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_move_to_foreground(p_window);
}

bool DisplayServer::window_is_focused(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_is_focused(p_window);
}

DisplayServerEnums::WindowID DisplayServer::get_focused_window()
{
	ERR_FAIL_COND_V(!is_initialized(), DisplayServerEnums::INVALID_WINDOW_ID);
	return driver->get_focused_window();
}

void DisplayServer::window_set_window_buttons_offset(const Vector2i& p_offset, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_window_buttons_offset(p_offset, p_window);
}

Vector3i DisplayServer::window_get_safe_title_margins(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), Vector3i());
	return driver->window_get_safe_title_margins(p_window);
}

bool DisplayServer::window_can_draw(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_can_draw(p_window);
}

bool DisplayServer::can_any_window_draw()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->can_any_window_draw();
}

void DisplayServer::window_set_ime_active(const bool p_active, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_ime_active(p_active, p_window);
}

void DisplayServer::window_set_ime_position(const Point2i& p_pos, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_ime_position(p_pos, p_window);
}

bool DisplayServer::window_maximize_on_title_dbl_click()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_maximize_on_title_dbl_click();
}

bool DisplayServer::window_minimize_on_title_dbl_click()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->window_minimize_on_title_dbl_click();
}

void DisplayServer::window_start_drag(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_start_drag(p_window);
}

void DisplayServer::window_set_color(const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_set_color(p_color);
}

void DisplayServer::window_start_resize(DisplayServerEnums::WindowResizeEdge p_edge, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->window_start_resize(p_edge, p_window);
}

void DisplayServer::gl_window_make_current(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->gl_window_make_current(p_window_id);
}

bool DisplayServer::is_window_transparency_available()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_window_transparency_available();
}

void DisplayServer::enable_for_stealing_focus(ProcessID pid)
{
	ERR_FAIL_COND(!is_initialized());
	driver->enable_for_stealing_focus(pid);
}

Error DisplayServer::embed_process(DisplayServerEnums::WindowID p_window, ProcessID p_pid, const Rect2i& p_rect, bool p_visible, bool p_grab_focus)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->embed_process(p_window, p_pid, p_rect, p_visible, p_grab_focus);
}

Error DisplayServer::request_close_embedded_process(ProcessID p_pid)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->request_close_embedded_process(p_pid);
}

Error DisplayServer::remove_embedded_process(ProcessID p_pid)
{
	ERR_FAIL_COND_V(!is_initialized(), ERR_UNAVAILABLE);
	return driver->remove_embedded_process(p_pid);
}

ProcessID DisplayServer::get_focused_process_id()
{
	ERR_FAIL_COND_V(!is_initialized(), 0);
	return driver->get_focused_process_id();
}

bool DisplayServer::get_swap_cancel_ok()
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->get_swap_cancel_ok();
}

void DisplayServer::show_emoji_and_symbol_picker()
{
	ERR_FAIL_COND(!is_initialized());
	driver->show_emoji_and_symbol_picker();
}

void DisplayServer::status_indicator_set_icon(DisplayServerEnums::IndicatorID p_id, const Ref<Texture2D>& p_icon)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_icon(p_id, p_icon);
}

void DisplayServer::status_indicator_set_tooltip(DisplayServerEnums::IndicatorID p_id, const String& p_tooltip)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_tooltip(p_id, p_tooltip);
}

void DisplayServer::status_indicator_set_menu(DisplayServerEnums::IndicatorID p_id, const RID& p_menu_rid)
{
	ERR_FAIL_COND(!is_initialized());
	driver->status_indicator_set_menu(p_id, p_menu_rid);
}

Rect2 DisplayServer::status_indicator_get_rect(DisplayServerEnums::IndicatorID p_id)
{
	ERR_FAIL_COND_V(!is_initialized(), Rect2());
	return driver->status_indicator_get_rect(p_id);
}

void DisplayServer::delete_status_indicator(DisplayServerEnums::IndicatorID p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->delete_status_indicator(p_id);
}

bool DisplayServer::is_in_pip_mode(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->is_in_pip_mode(p_window);
}

void DisplayServer::pip_mode_enter(DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_enter(p_window);
}

void DisplayServer::pip_mode_set_aspect_ratio(int p_numerator, int p_denominator, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_set_aspect_ratio(p_numerator, p_denominator, p_window);
}

void DisplayServer::pip_mode_set_auto_enter_on_background(bool p_auto_enter_on_background, DisplayServerEnums::WindowID p_window)
{
	ERR_FAIL_COND(!is_initialized());
	driver->pip_mode_set_auto_enter_on_background(p_auto_enter_on_background, p_window);
}

int DisplayServer::accessibility_should_increase_contrast()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_increase_contrast();
}

int DisplayServer::accessibility_should_reduce_animation()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_reduce_animation();
}

int DisplayServer::accessibility_should_reduce_transparency()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_should_reduce_transparency();
}

int DisplayServer::accessibility_screen_reader_active()
{
	ERR_FAIL_COND_V(!is_initialized(), -1);
	return driver->accessibility_screen_reader_active();
}

#ifndef DISABLE_DEPRECATED
RID DisplayServer::accessibility_create_element(DisplayServerEnums::WindowID p_window_id, DisplayServerEnums::AccessibilityRole p_role)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_element(p_window_id, p_role);
}

RID DisplayServer::accessibility_create_sub_element(const RID& p_parent_rid, DisplayServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_sub_element(p_parent_rid, p_role, p_insert_pos);
}

RID DisplayServer::accessibility_create_sub_text_edit_elements(const RID& p_parent_rid, const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_create_sub_text_edit_elements(p_parent_rid, p_shaped_text, p_min_height, p_insert_pos, p_is_last_line);
}

bool DisplayServer::accessibility_has_element(const RID& p_id)
{
	ERR_FAIL_COND_V(!is_initialized(), false);
	return driver->accessibility_has_element(p_id);
}

void DisplayServer::accessibility_free_element(const RID& p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_free_element(p_id);
}

void DisplayServer::accessibility_update_set_focus(const RID& p_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_focus(p_id);
}

RID DisplayServer::accessibility_get_window_root(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND_V(!is_initialized(), RID());
	return driver->accessibility_get_window_root(p_window_id);
}

void DisplayServer::accessibility_set_window_rect(DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_set_window_rect(p_window_id, p_rect_out, p_rect_in);
}

void DisplayServer::accessibility_set_window_focused(DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_set_window_focused(p_window_id, p_focused);
}

void DisplayServer::accessibility_window_activation_completed(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_window_activation_completed(p_window_id);
}

void DisplayServer::accessibility_window_deactivation_completed(DisplayServerEnums::WindowID p_window_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_window_deactivation_completed(p_window_id);
}

void DisplayServer::accessibility_update_set_role(const RID& p_id, DisplayServerEnums::AccessibilityRole p_role)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_role(p_id, p_role);
}

void DisplayServer::accessibility_update_set_name(const RID& p_id, const String& p_name)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_name(p_id, p_name);
}

void DisplayServer::accessibility_update_set_extra_info(const RID& p_id, const String& p_name_extra_info)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_extra_info(p_id, p_name_extra_info);
}

void DisplayServer::accessibility_update_set_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_value(const RID& p_id, const String& p_value)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_value(p_id, p_value);
}

void DisplayServer::accessibility_update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_tooltip(p_id, p_tooltip);
}

void DisplayServer::accessibility_update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_bounds(p_id, p_rect);
}

void DisplayServer::accessibility_update_set_transform(const RID& p_id, const Transform2D& p_transform)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_transform(p_id, p_transform);
}

void DisplayServer::accessibility_update_add_child(const RID& p_id, const RID& p_child_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_child(p_id, p_child_id);
}

void DisplayServer::accessibility_update_add_related_controls(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_controls(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_details(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_details(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_described_by(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_described_by(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_flow_to(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_flow_to(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_labeled_by(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_labeled_by(p_id, p_related_id);
}

void DisplayServer::accessibility_update_add_related_radio_group(const RID& p_id, const RID& p_related_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_related_radio_group(p_id, p_related_id);
}

void DisplayServer::accessibility_update_set_active_descendant(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_active_descendant(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_next_on_line(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_previous_on_line(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_previous_on_line(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_member_of(p_id, p_group_id);
}

void DisplayServer::accessibility_update_set_in_page_link_target(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_in_page_link_target(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_error_message(p_id, p_other_id);
}

void DisplayServer::accessibility_update_set_live(const RID& p_id, DisplayServerEnums::AccessibilityLiveMode p_live)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_live(p_id, p_live);
}

void DisplayServer::accessibility_update_add_custom_action(const RID& p_id, int p_action_id, const String& p_action_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_add_custom_action(p_id, p_action_id, p_action_description);
}

void DisplayServer::accessibility_update_set_table_row_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_row_count(p_id, p_count);
}

void DisplayServer::accessibility_update_set_table_column_count(const RID& p_id, int p_count)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_column_count(p_id, p_count);
}

void DisplayServer::accessibility_update_set_table_row_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_row_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_table_column_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_column_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_table_cell_position(const RID& p_id, int p_row_index, int p_column_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_cell_position(p_id, p_row_index, p_column_index);
}

void DisplayServer::accessibility_update_set_table_cell_span(const RID& p_id, int p_row_span, int p_column_span)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_table_cell_span(p_id, p_row_span, p_column_span);
}

void DisplayServer::accessibility_update_set_list_item_count(const RID& p_id, int p_size)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_count(p_id, p_size);
}

void DisplayServer::accessibility_update_set_list_item_index(const RID& p_id, int p_index)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_index(p_id, p_index);
}

void DisplayServer::accessibility_update_set_list_item_level(const RID& p_id, int p_level)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_level(p_id, p_level);
}

void DisplayServer::accessibility_update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_selected(p_id, p_selected);
}

void DisplayServer::accessibility_update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_item_expanded(p_id, p_expanded);
}

void DisplayServer::accessibility_update_set_popup_type(const RID& p_id, DisplayServerEnums::AccessibilityPopupType p_popup)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_popup_type(p_id, p_popup);
}

void DisplayServer::accessibility_update_set_checked(const RID& p_id, bool p_checekd)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_checked(p_id, p_checekd);
}

void DisplayServer::accessibility_update_set_num_value(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_value(p_id, p_position);
}

void DisplayServer::accessibility_update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_num_step(const RID& p_id, double p_step)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_step(p_id, p_step);
}

void DisplayServer::accessibility_update_set_num_jump(const RID& p_id, double p_jump)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_num_jump(p_id, p_jump);
}

void DisplayServer::accessibility_update_set_scroll_x(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_x(p_id, p_position);
}

void DisplayServer::accessibility_update_set_scroll_x_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_x_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_scroll_y(const RID& p_id, double p_position)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_y(p_id, p_position);
}

void DisplayServer::accessibility_update_set_scroll_y_range(const RID& p_id, double p_min, double p_max)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_scroll_y_range(p_id, p_min, p_max);
}

void DisplayServer::accessibility_update_set_text_decorations(const RID& p_id, bool p_underline, bool p_strikethrough, bool p_overline)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_decorations(p_id, p_underline, p_strikethrough, p_overline);
}

void DisplayServer::accessibility_update_set_text_align(const RID& p_id, HorizontalAlignment p_align)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_align(p_id, p_align);
}

void DisplayServer::accessibility_update_set_text_selection(const RID& p_id, const RID& p_text_start_id, int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_selection(p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
}

void DisplayServer::accessibility_update_set_flag(const RID& p_id, DisplayServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_flag(p_id, p_flag, p_value);
}

void DisplayServer::accessibility_update_set_classname(const RID& p_id, const String& p_classname)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_classname(p_id, p_classname);
}

void DisplayServer::accessibility_update_set_placeholder(const RID& p_id, const String& p_placeholder)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_placeholder(p_id, p_placeholder);
}

void DisplayServer::accessibility_update_set_language(const RID& p_id, const String& p_language)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_language(p_id, p_language);
}

void DisplayServer::accessibility_update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_text_orientation(p_id, p_vertical);
}

void DisplayServer::accessibility_update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_list_orientation(p_id, p_vertical);
}

void DisplayServer::accessibility_update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_shortcut(p_id, p_shortcut);
}

void DisplayServer::accessibility_update_set_url(const RID& p_id, const String& p_url)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_url(p_id, p_url);
}

void DisplayServer::accessibility_update_set_role_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_role_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_state_description(const RID& p_id, const String& p_description)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_state_description(p_id, p_description);
}

void DisplayServer::accessibility_update_set_color_value(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_color_value(p_id, p_color);
}

void DisplayServer::accessibility_update_set_background_color(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_background_color(p_id, p_color);
}

void DisplayServer::accessibility_update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	ERR_FAIL_COND(!is_initialized());
	driver->accessibility_update_set_foreground_color(p_id, p_color);
}
#endif // DISABLE_DEPRECATED

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

AccessibilityServerDriver::AccessibilityServerDriver()
{
	AccessibilityServer::_bind_driver(this);
}

AccessibilityServerDriver::~AccessibilityServerDriver()
{
	AccessibilityServer::_unbind_driver(this);
}

void AccessibilityServer::_bind_driver(AccessibilityServerDriver* p_driver)
{
	driver = p_driver;
}

void AccessibilityServer::_unbind_driver(AccessibilityServerDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

AccessibilityServerDriver* AccessibilityServer::create(int p_index, Error& r_error)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
	AccessibilityServerDriver* drv = server_create_functions[p_index].second(r_error);
	if (r_error != OK) {
		if (drv) {
			memdelete(drv);
		}
		return nullptr;
	}
	if (drv) {
		_bind_driver(drv);
	}
	return drv;
}

void AccessibilityServer::finalize()
{
	if (driver) {
		memdelete(driver);
		driver = nullptr;
	}
}

void AccessibilityServer::register_create_function(const char* p_name, CreateFunction p_function)
{
	ERR_FAIL_COND(server_create_count == MAX_SERVERS);
	// Dummy server is always last
	server_create_functions[server_create_count] = server_create_functions[server_create_count - 1];
	server_create_functions[server_create_count - 1].first = p_name;
	server_create_functions[server_create_count - 1].second = p_function;
	server_create_count++;
}

int AccessibilityServer::get_create_function_count() { return server_create_count; }

const char* AccessibilityServer::get_create_function_name(int p_index)
{
	ERR_FAIL_INDEX_V(p_index, server_create_count, nullptr);
	return server_create_functions[p_index].first;
}

bool AccessibilityServer::is_supported()
{
	return is_initialized() ? driver->is_supported() : false;
}

bool AccessibilityServer::window_create(DisplayServerEnums::WindowID p_window_id, void* p_handle)
{
	return is_initialized() ? driver->window_create(p_window_id, p_handle) : true;
}

void AccessibilityServer::window_destroy(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_destroy(p_window_id);
	}
}

RID AccessibilityServer::create_element(
	DisplayServerEnums::WindowID p_window_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	return is_initialized() ? driver->create_element(p_window_id, p_role) : RID();
}

RID AccessibilityServer::create_sub_element(const RID& p_parent_rid,
	AccessibilityServerEnums::AccessibilityRole p_role, int p_insert_pos)
{
	return is_initialized() ? driver->create_sub_element(p_parent_rid, p_role, p_insert_pos)
							: RID();
}

RID AccessibilityServer::create_sub_text_edit_elements(const RID& p_parent_rid,
	const RID& p_shaped_text, float p_min_height, int p_insert_pos, bool p_is_last_line)
{
	return is_initialized() ? driver->create_sub_text_edit_elements(
								  p_parent_rid, p_shaped_text, p_min_height, p_insert_pos,
								  p_is_last_line)
							: RID();
}

bool AccessibilityServer::has_element(const RID& p_id)
{
	return is_initialized() ? driver->has_element(p_id) : false;
}

void AccessibilityServer::free_element(const RID& p_id)
{
	if (is_initialized()) {
		driver->free_element(p_id);
	}
}

RID AccessibilityServer::get_window_root(DisplayServerEnums::WindowID p_window_id)
{
	return is_initialized() ? driver->get_window_root(p_window_id) : RID();
}

void AccessibilityServer::update_set_focus(const RID& p_id)
{
	if (is_initialized()) {
		driver->update_set_focus(p_id);
	}
}

void AccessibilityServer::set_window_rect(
	DisplayServerEnums::WindowID p_window_id, const Rect2& p_rect_out, const Rect2& p_rect_in)
{
	if (is_initialized()) {
		driver->set_window_rect(p_window_id, p_rect_out, p_rect_in);
	}
}

void AccessibilityServer::set_window_focused(
	DisplayServerEnums::WindowID p_window_id, bool p_focused)
{
	if (is_initialized()) {
		driver->set_window_focused(p_window_id, p_focused);
	}
}

void AccessibilityServer::window_activation_completed(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_activation_completed(p_window_id);
	}
}

void AccessibilityServer::window_deactivation_completed(DisplayServerEnums::WindowID p_window_id)
{
	if (is_initialized()) {
		driver->window_deactivation_completed(p_window_id);
	}
}

void AccessibilityServer::update_set_role(
	const RID& p_id, AccessibilityServerEnums::AccessibilityRole p_role)
{
	if (is_initialized()) {
		driver->update_set_role(p_id, p_role);
	}
}

void AccessibilityServer::update_set_name(const RID& p_id, const String& p_name)
{
	if (is_initialized()) {
		driver->update_set_name(p_id, p_name);
	}
}

void AccessibilityServer::update_set_braille_label(const RID& p_id, const String& p_name)
{
	if (is_initialized()) {
		driver->update_set_braille_label(p_id, p_name);
	}
}

void AccessibilityServer::update_set_braille_role_description(
	const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_braille_role_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_extra_info(
	const RID& p_id, const String& p_name_extra_info)
{
	if (is_initialized()) {
		driver->update_set_extra_info(p_id, p_name_extra_info);
	}
}

void AccessibilityServer::update_set_description(const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_value(const RID& p_id, const String& p_value)
{
	if (is_initialized()) {
		driver->update_set_value(p_id, p_value);
	}
}

void AccessibilityServer::update_set_tooltip(const RID& p_id, const String& p_tooltip)
{
	if (is_initialized()) {
		driver->update_set_tooltip(p_id, p_tooltip);
	}
}

void AccessibilityServer::update_set_bounds(const RID& p_id, const Rect2& p_rect)
{
	if (is_initialized()) {
		driver->update_set_bounds(p_id, p_rect);
	}
}

void AccessibilityServer::update_set_transform(const RID& p_id, const Transform2D& p_transform)
{
	if (is_initialized()) {
		driver->update_set_transform(p_id, p_transform);
	}
}

void AccessibilityServer::update_add_child(const RID& p_id, const RID& p_child_id)
{
	if (is_initialized()) {
		driver->update_add_child(p_id, p_child_id);
	}
}

void AccessibilityServer::update_add_related_controls(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_controls(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_details(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_details(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_described_by(
	const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_described_by(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_flow_to(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_flow_to(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_labeled_by(const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_labeled_by(p_id, p_related_id);
	}
}

void AccessibilityServer::update_add_related_radio_group(
	const RID& p_id, const RID& p_related_id)
{
	if (is_initialized()) {
		driver->update_add_related_radio_group(p_id, p_related_id);
	}
}

void AccessibilityServer::update_set_active_descendant(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_active_descendant(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_next_on_line(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_next_on_line(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_previous_on_line(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_previous_on_line(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_member_of(const RID& p_id, const RID& p_group_id)
{
	if (is_initialized()) {
		driver->update_set_member_of(p_id, p_group_id);
	}
}

void AccessibilityServer::update_set_in_page_link_target(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_in_page_link_target(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_error_message(const RID& p_id, const RID& p_other_id)
{
	if (is_initialized()) {
		driver->update_set_error_message(p_id, p_other_id);
	}
}

void AccessibilityServer::update_set_live(
	const RID& p_id, AccessibilityServerEnums::AccessibilityLiveMode p_live)
{
	if (is_initialized()) {
		driver->update_set_live(p_id, p_live);
	}
}

void AccessibilityServer::update_add_custom_action(
	const RID& p_id, int p_action_id, const String& p_action_description)
{
	if (is_initialized()) {
		driver->update_add_custom_action(p_id, p_action_id, p_action_description);
	}
}

void AccessibilityServer::update_set_table_row_count(const RID& p_id, int p_count)
{
	if (is_initialized()) {
		driver->update_set_table_row_count(p_id, p_count);
	}
}

void AccessibilityServer::update_set_table_column_count(const RID& p_id, int p_count)
{
	if (is_initialized()) {
		driver->update_set_table_column_count(p_id, p_count);
	}
}

void AccessibilityServer::update_set_table_row_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_table_row_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_table_column_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_table_column_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_table_cell_position(
	const RID& p_id, int p_row_index, int p_column_index)
{
	if (is_initialized()) {
		driver->update_set_table_cell_position(p_id, p_row_index, p_column_index);
	}
}

void AccessibilityServer::update_set_table_cell_span(
	const RID& p_id, int p_row_span, int p_column_span)
{
	if (is_initialized()) {
		driver->update_set_table_cell_span(p_id, p_row_span, p_column_span);
	}
}

void AccessibilityServer::update_set_list_item_count(const RID& p_id, int p_size)
{
	if (is_initialized()) {
		driver->update_set_list_item_count(p_id, p_size);
	}
}

void AccessibilityServer::update_set_list_item_index(const RID& p_id, int p_index)
{
	if (is_initialized()) {
		driver->update_set_list_item_index(p_id, p_index);
	}
}

void AccessibilityServer::update_set_list_item_level(const RID& p_id, int p_level)
{
	if (is_initialized()) {
		driver->update_set_list_item_level(p_id, p_level);
	}
}

void AccessibilityServer::update_set_list_item_selected(const RID& p_id, bool p_selected)
{
	if (is_initialized()) {
		driver->update_set_list_item_selected(p_id, p_selected);
	}
}

void AccessibilityServer::update_set_list_item_expanded(const RID& p_id, bool p_expanded)
{
	if (is_initialized()) {
		driver->update_set_list_item_expanded(p_id, p_expanded);
	}
}

void AccessibilityServer::update_set_popup_type(
	const RID& p_id, AccessibilityServerEnums::AccessibilityPopupType p_popup)
{
	if (is_initialized()) {
		driver->update_set_popup_type(p_id, p_popup);
	}
}

void AccessibilityServer::update_set_checked(const RID& p_id, bool p_checekd)
{
	if (is_initialized()) {
		driver->update_set_checked(p_id, p_checekd);
	}
}

void AccessibilityServer::update_set_num_value(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_num_value(p_id, p_position);
	}
}

void AccessibilityServer::update_set_num_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_num_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_num_step(const RID& p_id, double p_step)
{
	if (is_initialized()) {
		driver->update_set_num_step(p_id, p_step);
	}
}

void AccessibilityServer::update_set_num_jump(const RID& p_id, double p_jump)
{
	if (is_initialized()) {
		driver->update_set_num_jump(p_id, p_jump);
	}
}

void AccessibilityServer::update_set_scroll_x(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_scroll_x(p_id, p_position);
	}
}

void AccessibilityServer::update_set_scroll_x_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_scroll_x_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_scroll_y(const RID& p_id, double p_position)
{
	if (is_initialized()) {
		driver->update_set_scroll_y(p_id, p_position);
	}
}

void AccessibilityServer::update_set_scroll_y_range(const RID& p_id, double p_min, double p_max)
{
	if (is_initialized()) {
		driver->update_set_scroll_y_range(p_id, p_min, p_max);
	}
}

void AccessibilityServer::update_set_text_decorations(const RID& p_id, bool p_underline,
	bool p_strikethrough, bool p_overline, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_text_decorations(
			p_id, p_underline, p_strikethrough, p_overline, p_color);
	}
}

void AccessibilityServer::update_set_text_align(const RID& p_id, HorizontalAlignment p_align)
{
	if (is_initialized()) {
		driver->update_set_text_align(p_id, p_align);
	}
}

void AccessibilityServer::update_set_text_selection(const RID& p_id, const RID& p_text_start_id,
	int p_start_char, const RID& p_text_end_id, int p_end_char)
{
	if (is_initialized()) {
		driver->update_set_text_selection(
			p_id, p_text_start_id, p_start_char, p_text_end_id, p_end_char);
	}
}

void AccessibilityServer::update_set_flag(
	const RID& p_id, AccessibilityServerEnums::AccessibilityFlags p_flag, bool p_value)
{
	if (is_initialized()) {
		driver->update_set_flag(p_id, p_flag, p_value);
	}
}

void AccessibilityServer::update_set_classname(const RID& p_id, const String& p_classname)
{
	if (is_initialized()) {
		driver->update_set_classname(p_id, p_classname);
	}
}

void AccessibilityServer::update_set_placeholder(const RID& p_id, const String& p_placeholder)
{
	if (is_initialized()) {
		driver->update_set_placeholder(p_id, p_placeholder);
	}
}

void AccessibilityServer::update_set_language(const RID& p_id, const String& p_language)
{
	if (is_initialized()) {
		driver->update_set_language(p_id, p_language);
	}
}

void AccessibilityServer::update_set_text_orientation(const RID& p_id, bool p_vertical)
{
	if (is_initialized()) {
		driver->update_set_text_orientation(p_id, p_vertical);
	}
}

void AccessibilityServer::update_set_list_orientation(const RID& p_id, bool p_vertical)
{
	if (is_initialized()) {
		driver->update_set_list_orientation(p_id, p_vertical);
	}
}

void AccessibilityServer::update_set_shortcut(const RID& p_id, const String& p_shortcut)
{
	if (is_initialized()) {
		driver->update_set_shortcut(p_id, p_shortcut);
	}
}

void AccessibilityServer::update_set_url(const RID& p_id, const String& p_url)
{
	if (is_initialized()) {
		driver->update_set_url(p_id, p_url);
	}
}

void AccessibilityServer::update_set_role_description(const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_role_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_state_description(
	const RID& p_id, const String& p_description)
{
	if (is_initialized()) {
		driver->update_set_state_description(p_id, p_description);
	}
}

void AccessibilityServer::update_set_color_value(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_color_value(p_id, p_color);
	}
}

void AccessibilityServer::update_set_background_color(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_background_color(p_id, p_color);
	}
}

void AccessibilityServer::update_set_foreground_color(const RID& p_id, const Color& p_color)
{
	if (is_initialized()) {
		driver->update_set_foreground_color(p_id, p_color);
	}
}

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

DisplayServerDriver* DisplayServerHeadless::create_func(const String& p_rendering_driver,
	DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode,
	uint32_t p_flags, const Vector2i* p_position, const Vector2i& p_resolution, int p_screen,
	DisplayServerEnums::Context p_context, int64_t p_parent_window, Error& r_error)
{
	r_error = OK;
	RasterizerDummy::make_current();
	return memnew(DisplayServerHeadless());
}

void DisplayServerHeadless::_dispatch_input_events(const InputEvent& p_event)
{
	if (DisplayServerHeadless* ds = DisplayServer::driver_as<DisplayServerHeadless>()) {
		ds->_dispatch_input_event(p_event);
	}
}

void DisplayServerHeadless::process_events() { Input::flush_buffered_events(); }

DisplayServerHeadless::DisplayServerHeadless()
{
	NativeMenu::initialize();
	Input::set_event_dispatch_function(_dispatch_input_events);
}

DisplayServerHeadless::~DisplayServerHeadless()
{
	NativeMenu::finalize();
}

void DisplayServerHeadless::_dispatch_input_event(const InputEvent&) {}

#include "servers/display/display_server.h"

NativeMenuDriver::NativeMenuDriver() { NativeMenu::_bind_driver(this); }

NativeMenuDriver::~NativeMenuDriver() { NativeMenu::_unbind_driver(this); }

bool NativeMenuDriver::has_feature(Feature p_feature) const
{
	(void)p_feature;
	return false;
}

bool NativeMenuDriver::has_system_menu(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	return false;
}

RID NativeMenuDriver::get_system_menu(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

String NativeMenuDriver::get_system_menu_name(SystemMenus p_menu_id) const
{
	switch (p_menu_id) {
	case MAIN_MENU_ID:
		return "Main menu";
	case APPLICATION_MENU_ID:
		return "Application menu";
	case WINDOW_MENU_ID:
		return "Window menu";
	case HELP_MENU_ID:
		return "Help menu";
	case DOCK_MENU_ID:
		return "Dock menu";
	default:
		return "Invalid";
	}
}

String NativeMenuDriver::get_system_menu_text(SystemMenus p_menu_id) const
{
	(void)p_menu_id;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

void NativeMenuDriver::set_system_menu_text(SystemMenus p_menu_id, const String& p_name)
{
	(void)p_menu_id;
	(void)p_name;
	WARN_PRINT("Global menus are not supported on this platform.");
}

RID NativeMenuDriver::create_menu()
{
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

bool NativeMenuDriver::has_menu(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::free_menu(const RID& p_rid)
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

Size2 NativeMenuDriver::get_size(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Size2();
}

void NativeMenuDriver::popup(const RID& p_rid, const Vector2i& p_position)
{
	(void)p_rid;
	(void)p_position;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_interface_direction(const RID& p_rid, bool p_is_rtl)
{
	(void)p_rid;
	(void)p_is_rtl;
	WARN_PRINT("Global menus are not supported on this platform.");
}

bool NativeMenuDriver::is_opened(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::set_minimum_width(const RID& p_rid, float p_width)
{
	(void)p_rid;
	(void)p_width;
	WARN_PRINT("Global menus are not supported on this platform.");
}

float NativeMenuDriver::get_minimum_width(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0.f;
}

int NativeMenuDriver::add_separator(const RID& p_rid, int p_index)
{
	(void)p_rid;
	(void)p_index;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::find_item_index_with_text(const RID& p_rid, const String& p_text) const
{
	(void)p_rid;
	(void)p_text;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::find_item_index_with_submenu(
	const RID& p_rid, const RID& p_submenu_rid) const
{
	if (!has_menu(p_rid) || !has_menu(p_submenu_rid)) {
		return -1;
	}
	int count = get_item_count(p_rid);
	for (int i = 0; i < count; i++) {
		if (p_submenu_rid == get_item_submenu(p_rid, i)) {
			return i;
		}
	}
	return -1;
}

bool NativeMenuDriver::is_item_checked(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_indeterminate(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_checkable(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_radio_checkable(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

String NativeMenuDriver::get_item_text(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

RID NativeMenuDriver::get_item_submenu(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return RID();
}

Key NativeMenuDriver::get_item_accelerator(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Key::NONE;
}

bool NativeMenuDriver::is_item_disabled(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

bool NativeMenuDriver::is_item_hidden(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

String NativeMenuDriver::get_item_tooltip(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return String();
}

int NativeMenuDriver::get_item_state(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::get_item_max_states(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

Ref<Texture2D> NativeMenuDriver::get_item_icon(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return Ref<Texture2D>();
}

int NativeMenuDriver::get_item_indentation_level(const RID& p_rid, int p_idx) const
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0;
}

void NativeMenuDriver::set_item_checked(const RID& p_rid, int p_idx, bool p_checked)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checked;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_indeterminate;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checkable;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_checkable;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_text(const RID& p_rid, int p_idx, const String& p_text)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_text;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_submenu_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_keycode;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_disabled;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_hidden;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_tooltip;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_state(const RID& p_rid, int p_idx, int p_state)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_state;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_max_states(const RID& p_rid, int p_idx, int p_max_states)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_max_states;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_icon;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::set_item_indentation_level(const RID& p_rid, int p_idx, int p_level)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_level;
	WARN_PRINT("Global menus are not supported on this platform.");
}

int NativeMenuDriver::set_item_index(const RID& p_rid, int p_idx, int p_target_idx)
{
	(void)p_rid;
	(void)p_idx;
	(void)p_target_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
	return -1;
}

int NativeMenuDriver::get_item_count(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return 0;
}

bool NativeMenuDriver::is_system_menu(const RID& p_rid) const
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
	return false;
}

void NativeMenuDriver::remove_item(const RID& p_rid, int p_idx)
{
	(void)p_rid;
	(void)p_idx;
	WARN_PRINT("Global menus are not supported on this platform.");
}

void NativeMenuDriver::clear(const RID& p_rid)
{
	(void)p_rid;
	WARN_PRINT("Global menus are not supported on this platform.");
}

/* NativeMenu Static Dispatch */

void NativeMenu::_bind_driver(NativeMenuDriver* p_driver)
{
	driver = p_driver;
}

void NativeMenu::_unbind_driver(NativeMenuDriver* p_driver)
{
	if (driver == p_driver) {
		driver = nullptr;
	}
}

void NativeMenu::initialize()
{
	if (!driver) {
		memnew(NativeMenuDriver);
	}
}

void NativeMenu::finalize()
{
	if (driver) {
		NativeMenuDriver* drv = driver;
		driver = nullptr;
		memdelete(drv);
	}
}

bool NativeMenu::has_feature(Feature p_feature)
{
	return is_initialized() ? driver->has_feature(p_feature) : false;
}

bool NativeMenu::has_system_menu(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->has_system_menu(p_menu_id) : false;
}

RID NativeMenu::get_system_menu(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu(p_menu_id) : RID();
}

String NativeMenu::get_system_menu_name(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu_name(p_menu_id) : String();
}

String NativeMenu::get_system_menu_text(SystemMenus p_menu_id)
{
	return is_initialized() ? driver->get_system_menu_text(p_menu_id) : String();
}

void NativeMenu::set_system_menu_text(SystemMenus p_menu_id, const String& p_name)
{
	if (is_initialized()) {
		driver->set_system_menu_text(p_menu_id, p_name);
	}
}

RID NativeMenu::create_menu() { return is_initialized() ? driver->create_menu() : RID(); }

bool NativeMenu::has_menu(const RID& p_rid)
{
	return is_initialized() ? driver->has_menu(p_rid) : false;
}

void NativeMenu::free_menu(const RID& p_rid)
{
	if (is_initialized()) {
		driver->free_menu(p_rid);
	}
}

Size2 NativeMenu::get_size(const RID& p_rid)
{
	return is_initialized() ? driver->get_size(p_rid) : Size2();
}

void NativeMenu::popup(const RID& p_rid, const Vector2i& p_position)
{
	if (is_initialized()) {
		driver->popup(p_rid, p_position);
	}
}

void NativeMenu::set_interface_direction(const RID& p_rid, bool p_is_rtl)
{
	if (is_initialized()) {
		driver->set_interface_direction(p_rid, p_is_rtl);
	}
}

void NativeMenu::set_minimum_width(const RID& p_rid, float p_width)
{
	if (is_initialized()) {
		driver->set_minimum_width(p_rid, p_width);
	}
}

float NativeMenu::get_minimum_width(const RID& p_rid)
{
	return is_initialized() ? driver->get_minimum_width(p_rid) : 0.f;
}

bool NativeMenu::is_opened(const RID& p_rid)
{
	return is_initialized() ? driver->is_opened(p_rid) : false;
}

int NativeMenu::add_separator(const RID& p_rid, int p_index)
{
	return is_initialized() ? driver->add_separator(p_rid, p_index) : -1;
}

int NativeMenu::find_item_index_with_text(const RID& p_rid, const String& p_text)
{
	return is_initialized() ? driver->find_item_index_with_text(p_rid, p_text) : -1;
}

int NativeMenu::find_item_index_with_submenu(const RID& p_rid, const RID& p_submenu_rid)
{
	return is_initialized() ? driver->find_item_index_with_submenu(p_rid, p_submenu_rid) : -1;
}

bool NativeMenu::is_item_checked(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_checked(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_indeterminate(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_indeterminate(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_checkable(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_checkable(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_radio_checkable(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_radio_checkable(p_rid, p_idx) : false;
}

String NativeMenu::get_item_text(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_text(p_rid, p_idx) : String();
}

RID NativeMenu::get_item_submenu(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_submenu(p_rid, p_idx) : RID();
}

Key NativeMenu::get_item_accelerator(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_accelerator(p_rid, p_idx) : Key::NONE;
}

bool NativeMenu::is_item_disabled(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_disabled(p_rid, p_idx) : false;
}

bool NativeMenu::is_item_hidden(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->is_item_hidden(p_rid, p_idx) : false;
}

String NativeMenu::get_item_tooltip(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_tooltip(p_rid, p_idx) : String();
}

int NativeMenu::get_item_state(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_state(p_rid, p_idx) : -1;
}

int NativeMenu::get_item_max_states(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_max_states(p_rid, p_idx) : -1;
}

Ref<Texture2D> NativeMenu::get_item_icon(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_icon(p_rid, p_idx) : Ref<Texture2D>();
}

int NativeMenu::get_item_indentation_level(const RID& p_rid, int p_idx)
{
	return is_initialized() ? driver->get_item_indentation_level(p_rid, p_idx) : 0;
}

void NativeMenu::set_item_checked(const RID& p_rid, int p_idx, bool p_checked)
{
	if (is_initialized()) {
		driver->set_item_checked(p_rid, p_idx, p_checked);
	}
}

void NativeMenu::set_item_indeterminate(const RID& p_rid, int p_idx, bool p_indeterminate)
{
	if (is_initialized()) {
		driver->set_item_indeterminate(p_rid, p_idx, p_indeterminate);
	}
}

void NativeMenu::set_item_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	if (is_initialized()) {
		driver->set_item_checkable(p_rid, p_idx, p_checkable);
	}
}

void NativeMenu::set_item_radio_checkable(const RID& p_rid, int p_idx, bool p_checkable)
{
	if (is_initialized()) {
		driver->set_item_radio_checkable(p_rid, p_idx, p_checkable);
	}
}

void NativeMenu::set_item_text(const RID& p_rid, int p_idx, const String& p_text)
{
	if (is_initialized()) {
		driver->set_item_text(p_rid, p_idx, p_text);
	}
}

void NativeMenu::set_item_submenu(const RID& p_rid, int p_idx, const RID& p_submenu_rid)
{
	if (is_initialized()) {
		driver->set_item_submenu(p_rid, p_idx, p_submenu_rid);
	}
}

void NativeMenu::set_item_accelerator(const RID& p_rid, int p_idx, Key p_keycode)
{
	if (is_initialized()) {
		driver->set_item_accelerator(p_rid, p_idx, p_keycode);
	}
}

void NativeMenu::set_item_disabled(const RID& p_rid, int p_idx, bool p_disabled)
{
	if (is_initialized()) {
		driver->set_item_disabled(p_rid, p_idx, p_disabled);
	}
}

void NativeMenu::set_item_hidden(const RID& p_rid, int p_idx, bool p_hidden)
{
	if (is_initialized()) {
		driver->set_item_hidden(p_rid, p_idx, p_hidden);
	}
}

void NativeMenu::set_item_tooltip(const RID& p_rid, int p_idx, const String& p_tooltip)
{
	if (is_initialized()) {
		driver->set_item_tooltip(p_rid, p_idx, p_tooltip);
	}
}

void NativeMenu::set_item_state(const RID& p_rid, int p_idx, int p_state)
{
	if (is_initialized()) {
		driver->set_item_state(p_rid, p_idx, p_state);
	}
}

void NativeMenu::set_item_max_states(const RID& p_rid, int p_idx, int p_max_states)
{
	if (is_initialized()) {
		driver->set_item_max_states(p_rid, p_idx, p_max_states);
	}
}

void NativeMenu::set_item_icon(const RID& p_rid, int p_idx, const Ref<Texture2D>& p_icon)
{
	if (is_initialized()) {
		driver->set_item_icon(p_rid, p_idx, p_icon);
	}
}

void NativeMenu::set_item_indentation_level(const RID& p_rid, int p_idx, int p_level)
{
	if (is_initialized()) {
		driver->set_item_indentation_level(p_rid, p_idx, p_level);
	}
}

int NativeMenu::set_item_index(const RID& p_rid, int p_idx, int p_target_idx)
{
	return is_initialized() ? driver->set_item_index(p_rid, p_idx, p_target_idx) : -1;
}

int NativeMenu::get_item_count(const RID& p_rid)
{
	return is_initialized() ? driver->get_item_count(p_rid) : 0;
}

bool NativeMenu::is_system_menu(const RID& p_rid)
{
	return is_initialized() ? driver->is_system_menu(p_rid) : false;
}

void NativeMenu::remove_item(const RID& p_rid, int p_idx)
{
	if (is_initialized()) {
		driver->remove_item(p_rid, p_idx);
	}
}

void NativeMenu::clear(const RID& p_rid)
{
	if (is_initialized()) {
		driver->clear(p_rid);
	}
}

#if defined(MODULE_GLSLANG_ENABLED)
#include "servers/display/display_server.h"

#ifdef D3D12_ENABLED
#endif

VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wshadow")

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <glslang/SPIRV/GlslangToSpv.h>

VLTR_GCC_WARNING_POP

Vector<uint8_t> compile_glslang_shader(RenderingDeviceCommons::ShaderStage p_stage,
	const String& p_source_code, RenderingDeviceCommons::ShaderLanguageVersion p_language_version,
	RenderingDeviceCommons::ShaderSpirvVersion p_spirv_version, String* r_error)
{
	Vector<uint8_t> ret;
	EShLanguage stages[RenderingDeviceCommons::SHADER_STAGE_MAX] = {
		EShLangVertex,
		EShLangFragment,
		EShLangTessControl,
		EShLangTessEvaluation,
		EShLangCompute,
		EShLangRayGen,
		EShLangAnyHit,
		EShLangClosestHit,
		EShLangMiss,
		EShLangIntersect,
	};

	int ClientInputSemanticsVersion = 100; // maps to, say, #define VULKAN 100

	// The enum values can be converted directly.
	glslang::EShTargetClientVersion ClientVersion =
		(glslang::EShTargetClientVersion)p_language_version;
	glslang::EShTargetLanguageVersion TargetVersion =
		(glslang::EShTargetLanguageVersion)p_spirv_version;

	glslang::TShader shader(stages[p_stage]);
	CharString cs = p_source_code.utf8();
	const char* cs_strings = cs.get_data();
	std::string preamble = "";

	shader.setStrings(&cs_strings, 1);
	shader.setEnvInput(glslang::EShSourceGlsl, stages[p_stage], glslang::EShClientVulkan,
		ClientInputSemanticsVersion);
	shader.setEnvClient(glslang::EShClientVulkan, ClientVersion);
	shader.setEnvTarget(glslang::EShTargetSpv, TargetVersion);

	if (!preamble.empty()) {
		shader.setPreamble(preamble.c_str());
	}

	bool generate_spirv_debug_info = Engine::is_generate_spirv_debug_info_enabled();
#ifdef D3D12_ENABLED
	if (OS::get_current_rendering_driver_name() == "d3d12") {
		// SPIRV to DXIL conversion does not support debug info.
		generate_spirv_debug_info = false;
	}
#endif

	EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules);
	if (generate_spirv_debug_info) {
		messages = (EShMessages)(messages | EShMsgDebugInfo);
	}
	const int DefaultVersion = 100;

	// parse
	if (!shader.parse(GetDefaultResources(), DefaultVersion, false, messages)) {
		if (r_error) {
			(*r_error) = "Failed parse:\n";
			(*r_error) += shader.getInfoLog();
			(*r_error) += "\n";
			(*r_error) += shader.getInfoDebugLog();
		}
		return ret;
	}

	// link
	glslang::TProgram program;
	program.addShader(&shader);

	if (!program.link(messages)) {
		if (r_error) {
			(*r_error) = "Failed link:\n";
			(*r_error) += program.getInfoLog();
			(*r_error) += "\n";
			(*r_error) += program.getInfoDebugLog();
		}

		return ret;
	}

	std::vector<uint32_t> SpirV;
	spv::SpvBuildLogger logger;
	glslang::SpvOptions spvOptions;

	if (generate_spirv_debug_info) {
		spvOptions.generateDebugInfo = true;
		spvOptions.emitNonSemanticShaderDebugInfo = true;
		spvOptions.emitNonSemanticShaderDebugSource = true;
	}

	glslang::GlslangToSpv(*program.getIntermediate(stages[p_stage]), SpirV, &logger, &spvOptions);

	ret.resize(SpirV.size() * sizeof(uint32_t));
	{
		uint8_t* w = ret.ptrw();
		memcpy(w, &SpirV[0], SpirV.size() * sizeof(uint32_t));
	}

	return ret;
}

void initialize_glslang_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	// Initialize in case it's not initialized. This is done once per thread
	// and it's safe to call multiple times.
	glslang::InitializeProcess();
}

void uninitialize_glslang_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_CORE) {
		return;
	}

	glslang::FinalizeProcess();
}
#endif // defined(MODULE_GLSLANG_ENABLED)

#include "core/version_generated.gen.h"

#if defined(MODULE_SVG_ENABLED)
#include "servers/display/display_server.h"

#include <thorvg.h>

HashMap<Color, Color> ImageLoader::svg_forced_color_map = HashMap<Color, Color>();

void ImageLoader::set_forced_color_map(const HashMap<Color, Color> &p_color_map) {
	svg_forced_color_map = p_color_map;
}

void ImageLoader::_svg_replace_color_property(const HashMap<Color, Color> &p_color_map, const String &p_prefix, String &r_string) {
	// Replace colors in the SVG based on what is passed in `p_color_map`.
	// Used to change the colors of editor icons based on the used theme.
	// The strings being replaced are typically of the form:
	//   fill="#5abbef"
	// But can also be 3-letter codes, include alpha, be "none" or a named color
	// string ("blue"). So we convert to Godot Color to compare with `p_color_map`.

	const int prefix_len = p_prefix.length();
	int pos = r_string.find(p_prefix);
	while (pos != -1) {
		pos += prefix_len; // Skip prefix.
		int end_pos = r_string.find_char('"', pos);
		ERR_FAIL_COND_MSG(end_pos == -1, vformat("Malformed SVG string after property \"%s\".", p_prefix));
		const String color_code = r_string.substr(pos, end_pos - pos);
		if (color_code != "none" && !color_code.begins_with("url(")) {
			const Color color = Color(color_code); // Handles both HTML codes and named colors.
			if (p_color_map.has(color)) {
				r_string = r_string.left(pos) + "#" + p_color_map[color].to_html(false) + r_string.substr(end_pos);
			}
		}
		// Search for other occurrences.
		pos = r_string.find(p_prefix, pos);
	}
}

Ref<Image> ImageLoader::load_mem_svg(const uint8_t *p_svg, int p_size, float p_scale) {
	Ref<Image> img;
	img.instantiate();

	Error err = create_image_from_utf8_buffer(img, p_svg, p_size, p_scale, false);
	ERR_FAIL_COND_V_MSG(err != OK, Ref<Image>(), vformat("ImageLoader: Failed to create SVG from buffer, error code %d.", err));

	return img;
}

Error ImageLoader::create_image_from_utf8_buffer(Ref<Image> p_image, const uint8_t *p_buffer, int p_buffer_size, float p_scale, bool p_upsample) {
	ERR_FAIL_COND_V_MSG(Math::is_zero_approx(p_scale), ERR_INVALID_PARAMETER, "ImageLoader: Can't load SVG with a scale of 0.");

	tvg::Picture *picture = tvg::Picture::gen();

	tvg::Result result = picture->load((const char *)p_buffer, p_buffer_size, "svg", nullptr, true);
	if (result != tvg::Result::Success) {
		tvg::Paint::rel(picture);
		return ERR_INVALID_DATA;
	}
	float fw, fh;
	picture->size(&fw, &fh);

	uint32_t width = MAX(1, std::round(fw * p_scale));
	uint32_t height = MAX(1, std::round(fh * p_scale));

	const uint32_t max_dimension = 16384;
	if (width > max_dimension || height > max_dimension) {
		WARN_PRINT(vformat(
				String::utf8("ImageLoader: Target canvas dimensions %d×%d (with scale %.2f) exceed the max supported dimensions %d×%d. The target canvas will be scaled down."),
				width, height, p_scale, max_dimension, max_dimension));
		width = MIN(width, max_dimension);
		height = MIN(height, max_dimension);
	}

	picture->size(width, height);

	uint32_t threads = OS::get_processor_count();
	tvg::Initializer::init(threads);
	std::unique_ptr<tvg::SwCanvas> sw_canvas(tvg::SwCanvas::gen());
	Vector<uint8_t> buffer;
	buffer.resize(sizeof(uint32_t) * width * height);

	tvg::Result res = sw_canvas->target((uint32_t *)buffer.ptrw(), width, width, height, tvg::ColorSpace::ABGR8888S);
	if (res != tvg::Result::Success) {
		tvg::Paint::rel(picture);
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't set target on ThorVG canvas, error code %d.", res));
	}

	res = sw_canvas->add(picture);
	if (res != tvg::Result::Success) {
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't insert ThorVG picture on canvas, error code %d.", res));
	}

	res = sw_canvas->draw(true);
	if (res != tvg::Result::Success) {
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't draw ThorVG pictures on canvas, error code %d.", res));
	}

	res = sw_canvas->sync();
	if (res != tvg::Result::Success) {
		ERR_FAIL_V_MSG(FAILED, vformat("ImageLoader: Couldn't sync ThorVG canvas, error code %d.", res));
	}

	p_image->set_data(width, height, false, Image::FORMAT_RGBA8, buffer);

	return OK;
}

Error ImageLoader::create_image_from_utf8_buffer(Ref<Image> p_image, const PackedByteArray &p_buffer, float p_scale, bool p_upsample) {
	return create_image_from_utf8_buffer(p_image, p_buffer.ptr(), p_buffer.size(), p_scale, p_upsample);
}

Error ImageLoader::create_image_from_string(Ref<Image> p_image, String p_string, float p_scale, bool p_upsample, const HashMap<Color, Color> &p_color_map) {
	if (p_color_map.size()) {
		_svg_replace_color_property(p_color_map, "stop-color=\"", p_string);
		_svg_replace_color_property(p_color_map, "fill=\"", p_string);
		_svg_replace_color_property(p_color_map, "stroke=\"", p_string);
	}

	PackedByteArray bytes = p_string.to_utf8_buffer();

	return create_image_from_utf8_buffer(p_image, bytes, p_scale, p_upsample);
}

static Error _svg_load_image(Ref<Image> p_image, Ref<FileAccess> p_fileaccess, uint32_t p_flags, float p_scale) {
	const uint64_t len = p_fileaccess->get_length() - p_fileaccess->get_position();
	Vector<uint8_t> buffer;
	buffer.resize(len);
	p_fileaccess->get_buffer(buffer.ptrw(), buffer.size());

	String svg;
	Error err = svg.append_utf8((const char *)buffer.ptr(), buffer.size());
	if (err != OK) {
		return err;
	}

	if (p_flags & ImageFormatLoader::FLAG_CONVERT_COLORS) {
		err = ImageLoader::create_image_from_string(p_image, svg, p_scale, false, ImageLoader::svg_forced_color_map);
	} else {
		err = ImageLoader::create_image_from_string(p_image, svg, p_scale, false, HashMap<Color, Color>());
	}

	if (err != OK) {
		return err;
	} else if (p_image->is_empty()) {
		return ERR_INVALID_DATA;
	}

	if (p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR) {
		p_image->srgb_to_linear();
	}
	return OK;
}

#ifdef THREADS_ENABLED
#define TVG_THREADS 1
#else
#define TVG_THREADS 0
#endif

static const char *const _svg_exts[] = { "svg", nullptr };
static Ref<ImageFormatLoader> image_loader_svg;

void initialize_svg_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (tvg::Initializer::init(TVG_THREADS) != tvg::Result::Success) {
		return;
	}

	Image::_svg_scalable_mem_loader_func = ImageLoader::load_mem_svg;
	image_loader_svg = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_svg_load_image, _svg_exts)));
	ImageLoader::add_image_format_loader(image_loader_svg);
}

void uninitialize_svg_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	if (image_loader_svg.is_null()) {
		// It failed to initialize so it was not added.
		return;
	}

	ImageLoader::remove_image_format_loader(image_loader_svg);
	image_loader_svg.unref();
	tvg::Initializer::term();
}
#endif // defined(MODULE_SVG_ENABLED)
#include "servers/display/display_server.h"

////////////////////////////////////////////////////////
// CameraServer

void CameraServer::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
	_initialize_backend();
}

void CameraServer::finalize()
{
	if (!data) {
		return;
	}
	_finalize_backend();
	memdelete(data);
	data = nullptr;
}

void CameraServer::set_monitoring_feeds_state(bool p_monitoring_feeds)
{
	ERR_FAIL_NULL(data);
	data->monitoring_feeds = p_monitoring_feeds;
}

void CameraServer::_default_set_monitoring_feeds(bool p_monitoring_feeds)
{
	set_monitoring_feeds_state(p_monitoring_feeds);
}

int CameraServer::get_free_id()
{
	ERR_FAIL_NULL_V(data, 0);
	MutexLock lock(_thread_safe_);
	bool id_exists = true;
	int newid = 0;

	// find a free id
	while (id_exists) {
		newid++;
		id_exists = false;
		for (int i = 0; i < data->feeds.size() && !id_exists; i++) {
			if (data->feeds[i]->get_id() == newid) {
				id_exists = true;
			}
		}
	}

	return newid;
}

int CameraServer::get_feed_index(int p_id)
{
	ERR_FAIL_NULL_V(data, -1);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, -1,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	for (int i = 0; i < data->feeds.size(); i++) {
		if (data->feeds[i]->get_id() == p_id) {
			return i;
		}
	}

	return -1;
}

Ref<CameraFeed> CameraServer::get_feed_by_id(int p_id)
{
	ERR_FAIL_NULL_V(data, nullptr);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, nullptr,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	int index = get_feed_index(p_id);

	if (index == -1) {
		return nullptr;
	}
	else {
		return data->feeds[index];
	}
}

void CameraServer::add_feed(const Ref<CameraFeed>& p_feed)
{
	ERR_FAIL_COND(p_feed.is_null());
	ERR_FAIL_NULL(data);

	MutexLock lock(_thread_safe_);
	data->feeds.push_back(p_feed);
}

void CameraServer::remove_feed(const Ref<CameraFeed>& p_feed)
{
	ERR_FAIL_COND(p_feed.is_null());
	ERR_FAIL_NULL(data);

	MutexLock lock(_thread_safe_);
	for (int i = 0; i < data->feeds.size(); i++) {
		if (data->feeds[i] == p_feed) {
			data->feeds.remove_at(i);
			break;
		}
	}
}

Ref<CameraFeed> CameraServer::get_feed(int p_index)
{
	ERR_FAIL_NULL_V(data, nullptr);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, nullptr,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	ERR_FAIL_INDEX_V(p_index, data->feeds.size(), nullptr);

	return data->feeds[p_index];
}

int CameraServer::get_feed_count()
{
	ERR_FAIL_NULL_V(data, 0);
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, 0,
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	return data->feeds.size();
}

RID CameraServer::feed_texture(int p_id, CameraServer::FeedImage p_texture)
{
	ERR_FAIL_NULL_V(data, RID());
	ERR_FAIL_COND_V_MSG(!data->monitoring_feeds, RID(),
		"CameraServer is not actively monitoring feeds; call set_monitoring_feeds(true) first.");

	MutexLock lock(_thread_safe_);
	int index = get_feed_index(p_id);
	ERR_FAIL_COND_V(index == -1, RID());

	Ref<CameraFeed> feed = get_feed(index);

	return feed->get_texture(p_texture);
}

#include "servers/display/display_server.h"

int CameraFeed::get_id() const { return id; }

bool CameraFeed::is_active() const { return active; }

void CameraFeed::set_active(bool p_is_active)
{
	if (p_is_active == active) {
		// all good
	}
	else if (p_is_active) {
		// attempt to activate this feed
		if (activate_feed()) {
			active = true;
		}
	}
	else {
		// just deactivate it
		deactivate_feed();
		active = false;
	}
}

String CameraFeed::get_name() const { return name; }

void CameraFeed::set_name(String p_name) { name = p_name; }

int CameraFeed::get_base_width() const { return base_width; }

int CameraFeed::get_base_height() const { return base_height; }

CameraFeed::FeedDataType CameraFeed::get_datatype() const { return datatype; }

CameraFeed::FeedPosition CameraFeed::get_position() const { return position; }

void CameraFeed::set_position(CameraFeed::FeedPosition p_position) { position = p_position; }

Transform2D CameraFeed::get_transform() const { return transform; }

void CameraFeed::set_transform(const Transform2D& p_transform) { transform = p_transform; }

RID CameraFeed::get_texture(CameraServer::FeedImage p_which) { return texture[p_which]; }

uint64_t CameraFeed::get_texture_tex_id(CameraServer::FeedImage p_which)
{
	return Renderer::texture_get_native_handle(texture[p_which]);
}

CameraFeed::CameraFeed()
{
	// initialize our feed
	id = CameraServer::get_free_id();
	base_width = 0;
	base_height = 0;
	name = "???";
	active = false;
	datatype = CameraFeed::FEED_RGB;
	position = CameraFeed::FEED_UNSPECIFIED;
	transform = Transform2D(1.0, 0.0, 0.0, -1.0, 0.0, 1.0);
	texture[CameraServer::FEED_Y_IMAGE] =
		Renderer::texture_2d_placeholder_create();
	texture[CameraServer::FEED_CBCR_IMAGE] =
		Renderer::texture_2d_placeholder_create();
}

CameraFeed::CameraFeed(String p_name, FeedPosition p_position)
{
	// initialize our feed
	id = CameraServer::get_free_id();
	base_width = 0;
	base_height = 0;
	name = p_name;
	active = false;
	datatype = CameraFeed::FEED_NOIMAGE;
	position = p_position;
	transform = Transform2D(1.0, 0.0, 0.0, -1.0, 0.0, 1.0);
	texture[CameraServer::FEED_Y_IMAGE] =
		Renderer::texture_2d_placeholder_create();
	texture[CameraServer::FEED_CBCR_IMAGE] =
		Renderer::texture_2d_placeholder_create();
}

CameraFeed::FeedFormat CameraFeed::get_format() const
{
	return (selected_format >= 0 && selected_format < formats.size()) ? formats[selected_format] : FeedFormat{};
}

void CameraFeed::set_rgb_image(Ref<Image> const&) {}

void CameraFeed::set_ycbcr_images(Ref<Image> const&, Ref<Image> const&) {}

#include "core/version_generated.gen.h"

#if defined(MODULE_CAMERA_ENABLED)
#include "servers/display/display_server.h"

#if defined(LINUXBSD_ENABLED)
#include "servers/display/display_server.h"

class CameraFeed;

using StreamingBuffer = Pair<void*, size_t>;

#include <linux/videodev2.h>
#include "servers/display/display_server.h"

struct CameraFeed::PlatformData
{
	CameraFeed* owner = nullptr;
	SafeFlag exit_flag;
	Thread* thread = nullptr;
	String device_name;
	int file_descriptor = -1;
	StreamingBuffer* buffers = nullptr;
	unsigned int buffer_count = 0;

	static void update_buffer_thread_func(void* p_func);

	void _update_buffer();
	void _query_device(const String& p_device_name);
	void _add_format(v4l2_fmtdesc description, v4l2_frmsize_discrete size, int frame_numerator,
		int frame_denominator);
	bool _request_buffers();
	bool _start_capturing();
	void _read_frame();
	void _stop_capturing();
	void _unmap_buffers(unsigned int p_count);
	void _start_thread();
	bool activate();
	void deactivate() {}
};
namespace CameraLinux
{
void camera_thread_func(void* p_userdata);
void _update_devices();
bool _has_device(const String& p_device_name);
void _add_device(const String& p_device_name);
int _open_device(const String& p_device_name);
bool _is_active(const String& p_device_name);
bool _is_video_capture_device(int p_file_descriptor);
bool _can_query_format(int p_file_descriptor, int p_type);
void initialize();
void finalize();
void set_monitoring_feeds(bool p_monitoring_feeds);
} // namespace CameraLinux
#endif
#if defined(WINDOWS_ENABLED)
#include "servers/display/display_server.h"

namespace CameraWindows
{
void add_active_cameras();
void initialize();
inline void finalize() {}
inline void set_monitoring_feeds(bool p_monitoring_feeds)
{
	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
}
} // namespace CameraWindows
#endif
#if defined(MACOS_ENABLED)
#include "servers/display/display_server.h"
#endif
#if defined(ANDROID_ENABLED)
#include "servers/display/display_server.h"

#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraError.h>
#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraMetadataTags.h>
#include <media/NdkImageReader.h>

#include <optional>

using CameraRotationParams = Pair<int, int>;

struct CameraFeed::PlatformData {
	CameraFeed *owner = nullptr;
	String camera_id;
	int32_t orientation = 0;
	Ref<Image> image_y;
	Ref<Image> image_uv;
	Vector<uint8_t> data_y;
	Vector<uint8_t> data_uv;
	Vector<uint8_t> scratch_y;
	Vector<uint8_t> scratch_uv;

	ACameraManager *manager = nullptr;
	ACameraMetadata *metadata = nullptr;
	ACameraDevice *device = nullptr;
	AImageReader *reader = nullptr;
	ACameraCaptureSession *session = nullptr;
	ACaptureRequest *request = nullptr;
	ACaptureSessionOutput *session_output = nullptr;
	ACaptureSessionOutputContainer *session_output_container = nullptr;
	ACameraOutputTarget *camera_output_target = nullptr;
	Mutex callback_mutex;
	Semaphore session_closed_semaphore;
	SafeFlag is_deactivating;
	SafeFlag session_close_pending;
	SafeFlag device_error_occurred;
	bool was_active_before_pause = false;

	ACameraDevice_stateCallbacks device_callbacks = {};
	AImageReader_ImageListener image_listener = {};
	ACameraCaptureSession_stateCallbacks session_callbacks = {};

	void _add_formats();
	void _set_rotation();
	void refresh_camera_metadata();
	bool activate();
	void deactivate();
	void handle_pause();
	void handle_resume();
	void handle_rotation_change();
	~PlatformData();

	static std::optional<int> calculate_rotation(const CameraRotationParams &p_params);
	static int normalize_angle(int p_angle);
	static int get_display_rotation();
	static int get_app_orientation();
	static void compact_stride_inplace(uint8_t *data, size_t width, int height, size_t stride);

	static void onError(void *context, ACameraDevice *p_device, int error);
	static void onDisconnected(void *context, ACameraDevice *p_device);
	static void onImage(void *context, AImageReader *p_reader);
	static void onSessionReady(void *context, ACameraCaptureSession *session);
	static void onSessionActive(void *context, ACameraCaptureSession *session);
	static void onSessionClosed(void *context, ACameraCaptureSession *session);
};

namespace CameraAndroid
{
void update_feeds();
void remove_all_feeds();
void initialize();
void finalize();
void set_monitoring_feeds(bool p_monitoring_feeds);
void handle_application_pause();
void handle_application_resume();
void handle_display_rotation_change(int p_orientation);
} // namespace CameraAndroid
#endif

void initialize_camera_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

#if defined(LINUXBSD_ENABLED)
	CameraServer::bind(&CameraLinux::initialize, &CameraLinux::finalize, &CameraLinux::set_monitoring_feeds);
#endif
#if defined(WINDOWS_ENABLED)
	CameraServer::bind(&CameraWindows::initialize, &CameraWindows::finalize, &CameraWindows::set_monitoring_feeds);
#endif
#if defined(MACOS_ENABLED)
	CameraServer::bind(&CameraApple::initialize, &CameraApple::finalize, &CameraApple::set_monitoring_feeds, &CameraApple::handle_application_pause, &CameraApple::handle_application_resume, &CameraApple::handle_display_rotation_change);
#endif
#if defined(ANDROID_ENABLED)
	CameraServer::bind(&CameraAndroid::initialize, &CameraAndroid::finalize, &CameraAndroid::set_monitoring_feeds, &CameraAndroid::handle_application_pause, &CameraAndroid::handle_application_resume, &CameraAndroid::handle_display_rotation_change);
#endif
}

void uninitialize_camera_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

#if defined(LINUXBSD_ENABLED)
#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

void CameraLinux::camera_thread_func(void* p_userdata)
{
	(void)p_userdata;
	_update_devices();
}

void CameraLinux::_update_devices()
{
	ERR_FAIL_NULL(CameraServer::data);
	ERR_FAIL_NULL(CameraServer::data);

	while (!CameraServer::data->exit_flag.is_set()) {
		{
			MutexLock lock(CameraServer::data->camera_mutex);

			for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
				Ref<CameraFeed> feed = CameraServer::data->feeds[i];
				if (feed.is_null()) {
					continue;
				}
				String device_name = feed->get_device_name();
				if (!_is_active(device_name)) {
					CameraServer::remove_feed(feed);
				}
			}

			struct dirent** devices;
			int count = scandir("/dev", &devices, nullptr, alphasort);

			if (count != -1) {
				for (int i = 0; i < count; i++) {
					struct dirent* device = devices[i];
					if (strncmp(device->d_name, "video", 5) == 0) {
						String device_name = String("/dev/") + String(device->d_name);
						if (!_has_device(device_name)) {
							_add_device(device_name);
						}
					}
					free(device);
				}
			}

			free(devices);
		}
		usleep(1000000);
	}
}

bool CameraLinux::_has_device(const String& p_device_name)
{
	ERR_FAIL_NULL_V(CameraServer::data, false);

	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_null()) {
			continue;
		}
		if (feed->get_device_name() == p_device_name) {
			return true;
		}
	}
	return false;
}

void CameraLinux::_add_device(const String& p_device_name)
{
	int file_descriptor = _open_device(p_device_name);

	if (file_descriptor != -1) {
		if (_is_video_capture_device(file_descriptor)) {
			Ref<CameraFeed> feed;
			feed.instantiate();
			feed->init_linux(p_device_name);
			CameraServer::add_feed(feed);
		}
	}

	close(file_descriptor);
}

int CameraLinux::_open_device(const String& p_device_name)
{
	struct stat s;

	if (stat(p_device_name.ascii().get_data(), &s) == -1) {
		return -1;
	}

	if (!S_ISCHR(s.st_mode)) {
		return -1;
	}

	return open(p_device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
}

// TODO any cheaper/cleaner way to check if file descriptor is invalid?
bool CameraLinux::_is_active(const String& p_device_name)
{
	struct v4l2_capability capability;
	bool result = false;
	int file_descriptor = _open_device(p_device_name);
	if (file_descriptor != -1 && ioctl(file_descriptor, VIDIOC_QUERYCAP, &capability) != -1) {
		result = true;
	}
	close(file_descriptor);
	return result;
}

bool CameraLinux::_is_video_capture_device(int p_file_descriptor)
{
	struct v4l2_capability capability;

	if (ioctl(p_file_descriptor, VIDIOC_QUERYCAP, &capability) == -1) {
		return false;
	}

	if (!(capability.capabilities & V4L2_CAP_VIDEO_CAPTURE)) {
		return false;
	}

	if (!(capability.capabilities & V4L2_CAP_STREAMING)) {
		return false;
	}

	return _can_query_format(p_file_descriptor, V4L2_BUF_TYPE_VIDEO_CAPTURE);
}

bool CameraLinux::_can_query_format(int p_file_descriptor, int p_type)
{
	struct v4l2_format format;
	memset(&format, 0, sizeof(format));
	format.type = p_type;

	return ioctl(p_file_descriptor, VIDIOC_G_FMT, &format) != -1;
}

void CameraLinux::initialize() {}

void CameraLinux::finalize()
{
	if (!CameraServer::data) {
		return;
	}
	CameraServer::data->exit_flag.set();
	if (CameraServer::data->camera_thread.is_started()) {
		CameraServer::data->camera_thread.wait_to_finish();
	}
}

void CameraLinux::set_monitoring_feeds(bool p_monitoring_feeds)
{
	ERR_FAIL_NULL(CameraServer::data);
	if (p_monitoring_feeds == CameraServer::is_monitoring_feeds()) {
		return;
	}

	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
	if (p_monitoring_feeds) {
		CameraServer::data->exit_flag.clear();
		CameraServer::data->camera_thread.start(CameraLinux::camera_thread_func, nullptr);
	}
	else {
		CameraServer::data->exit_flag.set();
		if (CameraServer::data->camera_thread.is_started()) {
			CameraServer::data->camera_thread.wait_to_finish();
		}
	}
}

#include <sys/mman.h>
#include "servers/display/display_server.h"

void CameraFeed::PlatformData::update_buffer_thread_func(void* p_func)
{
	if (p_func) {
		CameraFeed::PlatformData* camera_feed_linux = (CameraFeed::PlatformData*)p_func;
		camera_feed_linux->_update_buffer();
	}
}

void CameraFeed::PlatformData::_update_buffer()
{
	while (!exit_flag.is_set()) {
		_read_frame();
		usleep(10000);
	}
}

void CameraFeed::PlatformData::_query_device(const String& p_device_name)
{
	file_descriptor = open(p_device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
	ERR_FAIL_COND_MSG(file_descriptor == -1,
		vformat("Cannot open file descriptor for %s. Error: %d.", p_device_name, errno));

	struct v4l2_capability capability;
	if (ioctl(file_descriptor, VIDIOC_QUERYCAP, &capability) == -1) {
		ERR_FAIL_MSG(vformat("Cannot query device. Error: %d.", errno));
	}
	owner->name = String((char*)capability.card);

	for (int index = 0;; index++) {
		struct v4l2_fmtdesc fmtdesc;
		memset(&fmtdesc, 0, sizeof(fmtdesc));
		fmtdesc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		fmtdesc.index = index;

		if (ioctl(file_descriptor, VIDIOC_ENUM_FMT, &fmtdesc) == -1) {
			break;
		}

		for (int res_index = 0;; res_index++) {
			struct v4l2_frmsizeenum frmsizeenum;
			memset(&frmsizeenum, 0, sizeof(frmsizeenum));
			frmsizeenum.pixel_format = fmtdesc.pixelformat;
			frmsizeenum.index = res_index;

			if (ioctl(file_descriptor, VIDIOC_ENUM_FRAMESIZES, &frmsizeenum) == -1) {
				break;
			}

			for (int framerate_index = 0;; framerate_index++) {
				struct v4l2_frmivalenum frmivalenum;
				memset(&frmivalenum, 0, sizeof(frmivalenum));
				frmivalenum.pixel_format = fmtdesc.pixelformat;
				frmivalenum.width = frmsizeenum.discrete.width;
				frmivalenum.height = frmsizeenum.discrete.height;
				frmivalenum.index = framerate_index;

				if (ioctl(file_descriptor, VIDIOC_ENUM_FRAMEINTERVALS, &frmivalenum) == -1) {
					if (framerate_index == 0) {
						_add_format(fmtdesc, frmsizeenum.discrete, -1, 1);
					}
					break;
				}

				_add_format(fmtdesc, frmsizeenum.discrete, frmivalenum.discrete.numerator,
					frmivalenum.discrete.denominator);
			}
		}
	}

	close(file_descriptor);
}

void CameraFeed::PlatformData::_add_format(v4l2_fmtdesc p_description, v4l2_frmsize_discrete p_size,
	int p_frame_numerator, int p_frame_denominator)
{
	FeedFormat feed_format;
	std::get<0>(feed_format) = p_size.width;
	std::get<1>(feed_format) = p_size.height;
	std::get<2>(feed_format) = String((char*)p_description.description);
	std::get<3>(feed_format) = p_frame_numerator;
	std::get<4>(feed_format) = p_frame_denominator;
	std::get<5>(feed_format) = p_description.pixelformat;
	print_verbose(vformat("%s %dx%d@%d/%dfps", (char*)p_description.description, p_size.width,
		p_size.height, p_frame_denominator, p_frame_numerator));
	owner->formats.push_back(feed_format);
}

bool CameraFeed::PlatformData::_request_buffers()
{
	struct v4l2_requestbuffers requestbuffers;

	memset(&requestbuffers, 0, sizeof(requestbuffers));
	requestbuffers.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	requestbuffers.memory = V4L2_MEMORY_MMAP;
	requestbuffers.count = 4;

	if (ioctl(file_descriptor, VIDIOC_REQBUFS, &requestbuffers) == -1) {
		ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_REQBUFS) error: %d.", errno));
	}

	ERR_FAIL_COND_V_MSG(requestbuffers.count < 2, false, "Not enough buffers granted.");

	buffer_count = requestbuffers.count;
	buffers = new StreamingBuffer[buffer_count];

	for (unsigned int i = 0; i < buffer_count; i++) {
		struct v4l2_buffer buffer;

		memset(&buffer, 0, sizeof(buffer));
		buffer.type = requestbuffers.type;
		buffer.memory = V4L2_MEMORY_MMAP;
		buffer.index = i;

		if (ioctl(file_descriptor, VIDIOC_QUERYBUF, &buffer) == -1) {
			delete[] buffers;
			ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_QUERYBUF) error: %d.", errno));
		}

		buffers[i].second = buffer.length;
		buffers[i].first = mmap(nullptr, buffer.length, PROT_READ | PROT_WRITE, MAP_SHARED,
			file_descriptor, buffer.m.offset);

		if (buffers[i].first == MAP_FAILED) {
			_unmap_buffers(i);
			delete[] buffers;
			ERR_FAIL_V_MSG(false, "Mapping buffers failed.");
		}
	}

	return true;
}

bool CameraFeed::PlatformData::_start_capturing()
{
	for (unsigned int i = 0; i < buffer_count; i++) {
		struct v4l2_buffer buffer;

		memset(&buffer, 0, sizeof(buffer));
		buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		buffer.memory = V4L2_MEMORY_MMAP;
		buffer.index = i;

		if (ioctl(file_descriptor, VIDIOC_QBUF, &buffer) == -1) {
			ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_QBUF) error: %d.", errno));
		}
	}

	enum v4l2_buf_type type;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	if (ioctl(file_descriptor, VIDIOC_STREAMON, &type) == -1) {
		ERR_FAIL_V_MSG(false, vformat("ioctl(VIDIOC_STREAMON) error: %d.", errno));
	}

	return true;
}

void CameraFeed::PlatformData::_read_frame()
{
	struct v4l2_buffer buffer;
	memset(&buffer, 0, sizeof(buffer));
	buffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	buffer.memory = V4L2_MEMORY_MMAP;

	if (ioctl(file_descriptor, VIDIOC_DQBUF, &buffer) == -1) {
		if (errno != EAGAIN) {
			print_error(vformat("ioctl(VIDIOC_DQBUF) error: %d.", errno));
			exit_flag.set();
		}
		return;
	}


	if (ioctl(file_descriptor, VIDIOC_QBUF, &buffer) == -1) {
		print_error(vformat("ioctl(VIDIOC_QBUF) error: %d.", errno));
	}
}

void CameraFeed::PlatformData::_stop_capturing()
{
	enum v4l2_buf_type type;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	if (ioctl(file_descriptor, VIDIOC_STREAMOFF, &type) == -1) {
		print_error(vformat("ioctl(VIDIOC_STREAMOFF) error: %d.", errno));
	}
}

void CameraFeed::PlatformData::_unmap_buffers(unsigned int p_count)
{
	for (unsigned int i = 0; i < p_count; i++) {
		munmap(buffers[i].first, buffers[i].second);
	}
}

void CameraFeed::PlatformData::_start_thread()
{
	exit_flag.clear();
	thread = memnew(Thread);
	thread->start(CameraFeed::PlatformData::update_buffer_thread_func, this);
}

bool CameraFeed::PlatformData::activate()
{
	ERR_FAIL_COND_V_MSG(
		owner->selected_format == -1, false, "CameraFeed format needs to be set before activating.");
	file_descriptor = open(device_name.ascii().get_data(), O_RDWR | O_NONBLOCK, 0);
	if (_request_buffers() && _start_capturing()) {
		_start_thread();
		return true;
	}
	ERR_FAIL_V_MSG(false, "Could not activate feed.");
}

void CameraFeed::init_linux(const String& p_device_name)
{
	impl = memnew(PlatformData);
	impl->owner = this;
	impl->device_name = p_device_name;
	impl->_query_device(p_device_name);
}
#endif // defined(LINUXBSD_ENABLED)

#if defined(WINDOWS_ENABLED)

#include "servers/display/display_server.h"

///@TODO sorry guys, I got about 80% through implementing this using DirectShow only
// to find out Microsoft deprecated half the API and its replacement is as confusing
// as they could make it. Joey suggested looking into libuvc which offers a more direct
// route to webcams over USB and this is very promising but it wouldn't compile on
// windows for me...I've gutted the classes I implemented DirectShow in just to have
// a skeleton for someone to work on, mail me for more details or if you want a copy....

//////////////////////////////////////////////////////////////////////////
// CameraFeedWindows - Subclass for our camera feed on windows

/// @TODO need to implement this


//////////////////////////////////////////////////////////////////////////
// CameraWindows - Subclass for our camera server on windows

void CameraWindows::add_active_cameras() {
	///@TODO scan through any active cameras and create CameraFeedWindows objects for them
}

void CameraWindows::initialize() {
	// Find cameras active right now
	add_active_cameras();

	// need to add something that will react to devices being connected/removed...
}
#endif // defined(WINDOWS_ENABLED)

#if defined(ANDROID_ENABLED)

#include "servers/display/display_server.h"

// Scope guard to ensure AImage instances are always deleted.
class ScopedAImage {
	AImage *image = nullptr;

public:
	ScopedAImage() = default;
	~ScopedAImage() {
		reset();
	}

	ScopedAImage(const ScopedAImage &) = delete;
	ScopedAImage &operator=(const ScopedAImage &) = delete;

	AImage **out() {
		return &image;
	}

	AImage *get() const {
		return image;
	}

	void reset(AImage *p_image = nullptr) {
		if (image != nullptr) {
			AImage_delete(image);
		}
		image = p_image;
	}
};

//////////////////////////////////////////////////////////////////////////
// Helper functions
//
// The following code enables you to view the contents of a media type while
// debugging.

#ifndef IF_EQUAL_RETURN
#define MAKE_FORMAT_CONST(suffix) AIMAGE_FORMAT_##suffix
#define IF_EQUAL_RETURN(param, val) \
	if (MAKE_FORMAT_CONST(val) == param) \
	return #val
#endif

String GetFormatName(const int32_t &format) {
	IF_EQUAL_RETURN(format, YUV_420_888);
	IF_EQUAL_RETURN(format, RGB_888);
	IF_EQUAL_RETURN(format, RGBA_8888);

	return "Unsupported";
}

//////////////////////////////////////////////////////////////////////////
void CameraFeed::init_android(void *p_manager, void *p_metadata, const char *p_id, FeedPosition p_position, int32_t p_orientation) {
	name = p_id;
	position = p_position;
	impl = memnew(PlatformData);
	impl->owner = this;
	impl->manager = static_cast<ACameraManager *>(p_manager);
	impl->metadata = static_cast<ACameraMetadata *>(p_metadata);
	impl->camera_id = p_id;
	impl->orientation = p_orientation;
	impl->_set_rotation();
	impl->_add_formats();
	impl->device_callbacks.context = impl;
	impl->device_callbacks.onDisconnected = PlatformData::onDisconnected;
	impl->device_callbacks.onError = PlatformData::onError;
	impl->image_listener.context = impl;
	impl->image_listener.onImageAvailable = PlatformData::onImage;
	impl->session_callbacks.context = impl;
	impl->session_callbacks.onReady = PlatformData::onSessionReady;
	impl->session_callbacks.onActive = PlatformData::onSessionActive;
	impl->session_callbacks.onClosed = PlatformData::onSessionClosed;
}

CameraFeed::PlatformData::~PlatformData() {
	if (owner && owner->is_active()) {
		deactivate();
	}
	if (metadata != nullptr) {
		ACameraMetadata_free(metadata);
		metadata = nullptr;
	}
}

void CameraFeed::handle_pause() {
	if (impl) {
		impl->handle_pause();
	}
}

void CameraFeed::handle_resume() {
	if (impl) {
		impl->handle_resume();
	}
}

void CameraFeed::handle_rotation_change() {
	if (impl) {
		impl->handle_rotation_change();
	}
}

void CameraFeed::PlatformData::refresh_camera_metadata() {
	ERR_FAIL_NULL_MSG(manager, vformat("Camera %s: Cannot refresh metadata, manager is null.", camera_id));

	if (metadata != nullptr) {
		ACameraMetadata_free(metadata);
		metadata = nullptr;
	}

	camera_status_t status = ACameraManager_getCameraCharacteristics(manager, camera_id.utf8().get_data(), &metadata);
	if (status != ACAMERA_OK || metadata == nullptr) {
		ERR_FAIL_MSG(vformat("Camera %s: Failed to refresh metadata (status: %d).", camera_id, status));
	}

	ACameraMetadata_const_entry orientation_entry;
	status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SENSOR_ORIENTATION, &orientation_entry);
	if (status == ACAMERA_OK) {
		orientation = orientation_entry.data.i32[0];
		print_verbose(vformat("Camera %s: Orientation updated to %d.", camera_id, orientation));
	} else {
		ERR_PRINT(vformat("Camera %s: Failed to get sensor orientation after refresh (status: %d).", camera_id, status));
	}

	owner->formats.clear();
	_add_formats();

	print_verbose(vformat("Camera %s: Metadata refreshed successfully.", camera_id));
}

void CameraFeed::PlatformData::_set_rotation() {
	if (!metadata) {
		print_verbose(vformat("Camera %s: Metadata is null in _set_rotation, attempting refresh.", camera_id));
		refresh_camera_metadata();
	}

	float image_rotation = 0.0f;
	std::optional<int> result;

	if (metadata) {
		CameraRotationParams params = {orientation, get_app_orientation()};

		result = calculate_rotation(params);
	} else {
		ERR_PRINT(vformat("Camera %s: Cannot update rotation, metadata unavailable after refresh, using fallback.", camera_id));
	}

	if (result.has_value()) {
		image_rotation = static_cast<float>(result.value());
	} else {
		int display_rotation = DisplayServer::driver_as<DisplayServerAndroid>()->get_display_rotation();
		switch (display_rotation) {
			case 90:
				display_rotation = 270;
				break;
			case 270:
				display_rotation = 90;
				break;
			default:
				break;
		}

		int sign = owner->position == CameraFeed::FEED_FRONT ? 1 : -1;
		image_rotation = (orientation - display_rotation * sign + 360) % 360;
	}

	owner->transform = Transform2D();
	owner->transform = owner->transform.rotated(Math::deg_to_rad(image_rotation));
}

void CameraFeed::PlatformData::_add_formats() {
	// Get supported owner->formats
	ACameraMetadata_const_entry owner->formats;
	camera_status_t status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS, &owner->formats);

	if (status == ACAMERA_OK) {
		for (uint32_t f = 0; f < owner->formats.count; f += 4) {
			// Only support output streams
			int32_t input = owner->formats.data.i32[f + 3];
			if (input) {
				continue;
			}

			// Get format and resolution
			int32_t format = owner->formats.data.i32[f + 0];
			if (format == AIMAGE_FORMAT_YUV_420_888 ||
					format == AIMAGE_FORMAT_RGBA_8888 ||
					format == AIMAGE_FORMAT_RGB_888) {
				CameraFeed::FeedFormat feed_format;
				std::get<0>(feed_format) = owner->formats.data.i32[f + 1];
				std::get<1>(feed_format) = owner->formats.data.i32[f + 2];
				std::get<2>(feed_format) = GetFormatName(format);
				std::get<5>(feed_format) = format;
				this->formats.append(feed_format);
			}
		}
	}
}

bool CameraFeed::PlatformData::activate() {
	ERR_FAIL_COND_V_MSG(owner->formats.is_empty(), false, "No camera owner->formats available.");
	ERR_FAIL_INDEX_V_MSG(owner->selected_format, owner->formats.size(), false,
			vformat("CameraFeed format needs to be set before activating. Selected format index: %d (owner->formats size: %d)", owner->selected_format, owner->formats.size()));
	if (owner->is_active()) {
		owner->deactivate_feed();
	};

	// Clear deactivation and error flags before starting activation.
	is_deactivating.clear();
	device_error_occurred.clear();

	// Request permission
	if (!OS::request_permission("CAMERA")) {
		return false;
	}

	// Open device
	device_callbacks = {
		.context = this,
		.onDisconnected = onDisconnected,
		.onError = onError,
	};
	camera_status_t c_status = ACameraManager_openCamera(manager, camera_id.utf8().get_data(), &device_callbacks, &device);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to open camera (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create image reader
	const FeedFormat &feed_format = owner->formats[owner->selected_format];
	media_status_t m_status = AImageReader_new(std::get<0>(feed_format), std::get<1>(feed_format), std::get<5>(feed_format), 1, &reader);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to create image reader (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Get image listener
	image_listener = {
		.context = this,
		.onImageAvailable = onImage,
	};
	m_status = AImageReader_setImageListener(reader, &image_listener);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to set image listener (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Get image surface
	ANativeWindow *surface;
	m_status = AImageReader_getWindow(reader, &surface);
	if (m_status != AMEDIA_OK) {
		print_error(vformat("Camera %s: Failed to get image surface (status: %d)", camera_id, m_status));
		owner->deactivate_feed();
		return false;
	}

	// Prepare session outputs
	c_status = ACaptureSessionOutput_create(surface, &session_output);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create session output (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureSessionOutputContainer_create(&session_output_container);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create session output container (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureSessionOutputContainer_add(session_output_container, session_output);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to add session output to container (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create capture session
	session_callbacks = {
		.context = this,
		.onClosed = onSessionClosed,
		.onReady = onSessionReady,
		.onActive = onSessionActive
	};
	c_status = ACameraDevice_createCaptureSession(device, session_output_container, &session_callbacks, &session);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create capture session (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Create capture request
	c_status = ACameraDevice_createCaptureRequest(device, TEMPLATE_PREVIEW, &request);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create capture request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Set capture target
	c_status = ACameraOutputTarget_create(surface, &camera_output_target);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to create camera output target (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	c_status = ACaptureRequest_addTarget(request, camera_output_target);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to add target to capture request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	// Start capture
	c_status = ACameraCaptureSession_setRepeatingRequest(session, nullptr, 1, &request, nullptr);
	if (c_status != ACAMERA_OK) {
		print_error(vformat("Camera %s: Failed to start repeating request (status: %d)", camera_id, c_status));
		owner->deactivate_feed();
		return false;
	}

	return true;
}

void CameraFeed::PlatformData::handle_pause() {
	if (owner->is_active()) {
		was_active_before_pause = true;
		print_verbose(vformat("Camera %s: Pausing (was owner->active).", camera_id));
		owner->deactivate_feed();
	} else {
		was_active_before_pause = false;
	}
}

void CameraFeed::PlatformData::handle_resume() {
	if (was_active_before_pause) {
		print_verbose(vformat("Camera %s: Resuming.", camera_id));
		owner->activate_feed();
		was_active_before_pause = false;
	}
}

void CameraFeed::PlatformData::handle_rotation_change() {
	if (!owner->is_active()) {
		return;
	}

	print_verbose(vformat("Camera %s: Handling rotation change.", camera_id));
	refresh_camera_metadata();
	_set_rotation();
}

// In-place stride compaction (handles row padding).
void CameraFeed::PlatformData::compact_stride_inplace(uint8_t *data, size_t width, int height, size_t stride) {
	if (stride <= width) {
		return;
	}

	uint8_t *src_row = data + stride;
	uint8_t *dst_row = data + width;

	for (int y = 1; y < height; y++) {
		memmove(dst_row, src_row, width);
		src_row += stride;
		dst_row += width;
	}
}

void CameraFeed::PlatformData::onImage(void *context, AImageReader *p_reader) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);

	// Check deactivation flag before acquiring mutex to avoid using resources
	// that may be deleted during owner->deactivate_feed(). This is a racy check but
	// safe because we only transition is_deactivating from false->true during
	// deactivation, and back to false only at the start of activation.
	if (feed->is_deactivating.is_set()) {
		// Don't try to acquire images - the reader may be deleted.
		// Android will clean up pending images when the reader is deleted.
		return;
	}

	MutexLock lock(feed->callback_mutex);

	// Re-check after acquiring mutex in case deactivation started while waiting.
	if (feed->is_deactivating.is_set()) {
		return;
	}

	// If feed is not owner->active, we must still acquire and discard the image to
	// free the buffer slot. Otherwise, with maxImages=1, the buffer stays full
	// and no new frames will arrive (onImage won't be called again).
	// This can happen when a frame arrives between owner->activate_feed() returning
	// and owner->active=true being set in the base class.
	if (!feed->owner->is_active()) {
		AImage *pending_image = nullptr;
		if (AImageReader_acquireNextImage(p_reader, &pending_image) == AMEDIA_OK && pending_image != nullptr) {
			AImage_delete(pending_image);
		}
		return;
	}

	Vector<uint8_t> data_y;
	Vector<uint8_t> data_uv;

	// Get image
	ScopedAImage image_guard;
	media_status_t status = AImageReader_acquireNextImage(p_reader, image_guard.out());
	ERR_FAIL_COND(status != AMEDIA_OK);
	AImage *image = image_guard.get();

	// Get image data
	uint8_t *data = nullptr;
	int len = 0;
	int32_t pixel_stride, row_stride;
	FeedFormat format = feed->get_format();
	int width = std::get<0>(format);
	int height = std::get<1>(format);

	switch (std::get<5>(format)) {
		case AIMAGE_FORMAT_YUV_420_888: {
			int32_t y_row_stride;
			AImage_getPlaneRowStride(image, 0, &y_row_stride);
			AImage_getPlaneData(image, 0, &data, &len);

			if (len <= 0) {
				return;
			}

			int64_t y_size = Image::get_image_data_size(width, height, Image::FORMAT_R8, false);

			if (y_row_stride == width && len == y_size) {
				data_y.resize(y_size);
				memcpy(data_y.ptrw(), data, y_size);
			} else {
				// Validate buffer size before compaction to prevent out-of-bounds read.
				int64_t required_y_len = (int64_t)y_row_stride * (height - 1) + width;
				if (len < required_y_len) {
					return;
				}
				if (feed->scratch_y.size() < len) {
					feed->scratch_y.resize(len);
				}
				memcpy(feed->scratch_y.ptrw(), data, len);
				CameraFeed::PlatformData::compact_stride_inplace(feed->scratch_y.ptrw(), width, height, y_row_stride);
				data_y.resize(y_size);
				memcpy(data_y.ptrw(), feed->scratch_y.ptr(), y_size);
			}

			AImage_getPlanePixelStride(image, 1, &pixel_stride);
			AImage_getPlaneRowStride(image, 1, &row_stride);
			AImage_getPlaneData(image, 1, &data, &len);

			if (len <= 0) {
				return;
			}

			int64_t uv_size = Image::get_image_data_size(width / 2, height / 2, Image::FORMAT_RG8, false);

			int uv_width = width / 2;
			int uv_height = height / 2;

			uint8_t *data_v = nullptr;
			int32_t v_pixel_stride = 0;
			int32_t v_row_stride = 0;
			int len_v = 0;

			if (pixel_stride != 2) {
				AImage_getPlanePixelStride(image, 2, &v_pixel_stride);
				AImage_getPlaneRowStride(image, 2, &v_row_stride);
				AImage_getPlaneData(image, 2, &data_v, &len_v);
				if (len_v <= 0) {
					return;
				}
			}

			if (pixel_stride == 2 && row_stride == uv_width * 2 && len == uv_size) {
				data_uv.resize(uv_size);
				memcpy(data_uv.ptrw(), data, uv_size);
			} else if (pixel_stride == 2) {
				// Allow 1-2 byte tolerance for UV buffer (some devices omit final bytes).
				int64_t required_uv_len = (int64_t)row_stride * (uv_height - 1) + uv_width * 2;
				const int64_t UV_TOLERANCE = 2;
				if (len < required_uv_len - UV_TOLERANCE) {
					return;
				}

				if (feed->scratch_uv.size() < required_uv_len) {
					feed->scratch_uv.resize(required_uv_len);
				}
				if (len < required_uv_len) {
					memset(feed->scratch_uv.ptrw() + len, 128, required_uv_len - len);
				}
				memcpy(feed->scratch_uv.ptrw(), data, len);
				if (row_stride != uv_width * 2) {
					CameraFeed::PlatformData::compact_stride_inplace(feed->scratch_uv.ptrw(), uv_width * 2, uv_height, row_stride);
				}
				data_uv.resize(uv_size);
				memcpy(data_uv.ptrw(), feed->scratch_uv.ptr(), uv_size);
			} else {
				if (data_v && len_v > 0) {
					data_uv.resize(uv_size);
					uint8_t *dst = data_uv.ptrw();
					uint8_t *src_u = data;
					uint8_t *src_v = data_v;
					for (int row = 0; row < uv_height; row++) {
						for (int col = 0; col < uv_width; col++) {
							dst[col * 2] = src_u[col * pixel_stride];
							dst[col * 2 + 1] = src_v[col * v_pixel_stride];
						}
						dst += uv_width * 2;
						src_u += row_stride;
						src_v += v_row_stride;
					}
				} else {
					data_uv.resize(uv_size);
					memset(data_uv.ptrw(), 128, uv_size);
				}
			}

			// Defer to main thread to avoid race conditions with Renderer.
			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_R8, data_y);

			feed->image_uv.instantiate();
			feed->image_uv->initialize_data(width / 2, height / 2, false, Image::FORMAT_RG8, data_uv);

			feed->call_deferred("set_ycbcr_images", feed->image_y, feed->image_uv);
			break;
		}
		case AIMAGE_FORMAT_RGBA_8888: {
			AImage_getPlaneData(image, 0, &data, &len);
			if (len <= 0) {
				return;
			}
			int64_t size = Image::get_image_data_size(width, height, Image::FORMAT_RGBA8, false);
			data_y.resize(len > size ? len : size);
			memcpy(data_y.ptrw(), data, len);

			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_RGBA8, data_y);

			feed->call_deferred("set_rgb_image", feed->image_y);
			break;
		}
		case AIMAGE_FORMAT_RGB_888: {
			AImage_getPlaneData(image, 0, &data, &len);
			if (len <= 0) {
				return;
			}
			int64_t size = Image::get_image_data_size(width, height, Image::FORMAT_RGB8, false);
			data_y.resize(len > size ? len : size);
			memcpy(data_y.ptrw(), data, len);

			feed->image_y.instantiate();
			feed->image_y->initialize_data(width, height, false, Image::FORMAT_RGB8, data_y);

			feed->call_deferred("set_rgb_image", feed->image_y);
			break;
		}
		default:
			return;
	}

	if (!feed->formats.is_empty()) {
		if (feed->metadata != nullptr) {
			feed->_set_rotation();
		} else {
			print_verbose(vformat("Camera %s: Metadata invalidated in onImage, attempting refresh.", feed->camera_id));
			feed->refresh_camera_metadata();
			if (feed->metadata != nullptr && !feed->formats.is_empty()) {
				feed->_set_rotation();
			}
		}
	}

	// Release image happens automatically via ScopedAImage.
}

void CameraFeed::PlatformData::onSessionReady(void *context, ACameraCaptureSession *session) {
	print_verbose("Capture session ready");
}

void CameraFeed::PlatformData::onSessionActive(void *context, ACameraCaptureSession *session) {
	print_verbose("Capture session owner->active");
}

void CameraFeed::PlatformData::onSessionClosed(void *context, ACameraCaptureSession *p_session) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	// Only post if owner->deactivate_feed() is waiting for us. This prevents
	// spurious posts from error-triggered session closes that could
	// desynchronize the semaphore count.
	if (feed->session_close_pending.is_set()) {
		feed->session_closed_semaphore.post();
	}
}

void CameraFeed::PlatformData::deactivate() {
	// Signal that deactivation is in progress. This prevents onImage callbacks
	// from using resources that may be deleted during cleanup.
	is_deactivating.set();

	// First, remove image listener to prevent new callbacks.
	if (reader != nullptr) {
		AImageReader_setImageListener(reader, nullptr);
	}

	// Stop and close capture session.
	// Must wait for session to fully close before closing device.
	if (session != nullptr) {
		ACameraCaptureSession_stopRepeating(session);

		// If an error occurred, the session may have already been closed by
		// Android. In that case, ACameraCaptureSession_close() may not trigger
		// onSessionClosed, so we skip waiting to avoid a deadlock.
		bool skip_wait = device_error_occurred.is_set();

		if (!skip_wait) {
			// Set flag before closing to indicate we're waiting for the callback.
			// This ensures we only wait for the post from THIS close operation.
			session_close_pending.set();
		}

		ACameraCaptureSession_close(session);

		if (!skip_wait) {
			// Wait for onSessionClosed callback to ensure session is fully closed
			// before proceeding to close the device.
			session_closed_semaphore.wait();
			session_close_pending.clear();
		}

		session = nullptr;
	}

	// Now safe to acquire lock and clean up resources.
	// No new callbacks will be triggered after this point.
	MutexLock lock(callback_mutex);

	if (device != nullptr) {
		ACameraDevice_close(device);
		device = nullptr;
	}

	if (reader != nullptr) {
		AImageReader_delete(reader);
		reader = nullptr;
	}

	if (request != nullptr) {
		ACaptureRequest_free(request);
		request = nullptr;
	}

	if (camera_output_target != nullptr) {
		ACameraOutputTarget_free(camera_output_target);
		camera_output_target = nullptr;
	}

	if (session_output_container != nullptr) {
		ACaptureSessionOutputContainer_free(session_output_container);
		session_output_container = nullptr;
	}

	if (session_output != nullptr) {
		ACaptureSessionOutput_free(session_output);
		session_output = nullptr;
	}
}

void CameraFeed::PlatformData::onError(void *context, ACameraDevice *p_device, int error) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	print_error(vformat("Camera %s error: %d", feed->camera_id, error));
	// Mark that an error occurred. This signals to owner->deactivate_feed() that
	// the session may have been closed by Android, so we shouldn't wait
	// for onSessionClosed.
	feed->device_error_occurred.set();
	onDisconnected(context, p_device);
}

void CameraFeed::PlatformData::onDisconnected(void *context, ACameraDevice *p_device) {
	CameraFeed::PlatformData *feed = static_cast<CameraFeed::PlatformData *>(context);
	// Defer to main thread to avoid reentrancy issues when called from
	// ACameraDevice_close() during owner->deactivate_feed().
	feed->call_deferred("set_active", false);
}

//////////////////////////////////////////////////////////////////////////
// CameraAndroid - Subclass for our camera server on Android

void CameraAndroid::initialize() {}

void CameraAndroid::finalize() {
	if (!CameraServer::data) {
		return;
	}
	remove_all_feeds();
}

void CameraAndroid::update_feeds() {
	ERR_FAIL_NULL(CameraServer::data);

	ACameraIdList *cameraIds = nullptr;
	camera_status_t c_status = ACameraManager_getCameraIdList(static_cast<ACameraManager *>(CameraServer::data->camera_manager), &cameraIds);
	ERR_FAIL_COND(c_status != ACAMERA_OK);

	// Deactivate all feeds before removing to ensure proper cleanup.
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid() && feed->is_active()) {
			feed->deactivate_feed();
		}
	}

	// remove existing devices
	for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
		CameraServer::remove_feed(CameraServer::data->feeds[i]);
	}

	for (int c = 0; c < cameraIds->numCameras; ++c) {
		const char *id = cameraIds->cameraIds[c];
		ACameraMetadata *metadata = nullptr;
		ACameraManager_getCameraCharacteristics(static_cast<ACameraManager *>(CameraServer::data->camera_manager), id, &metadata);
		if (!metadata) {
			continue;
		}

		// Get sensor orientation
		ACameraMetadata_const_entry orientation;
		c_status = ACameraMetadata_getConstEntry(metadata, ACAMERA_SENSOR_ORIENTATION, &orientation);
		int32_t cameraOrientation;
		if (c_status == ACAMERA_OK) {
			cameraOrientation = orientation.data.i32[0];
		} else {
			cameraOrientation = 0;
			print_error(vformat("Unable to get sensor orientation: %s", id));
		}

		// Get position
		ACameraMetadata_const_entry lensInfo;
		CameraFeed::FeedPosition position = CameraFeed::FEED_UNSPECIFIED;
		camera_status_t status;
		status = ACameraMetadata_getConstEntry(metadata, ACAMERA_LENS_FACING, &lensInfo);
		if (status != ACAMERA_OK) {
			ACameraMetadata_free(metadata);
			continue;
		}
		uint8_t lens_facing = static_cast<acamera_metadata_enum_android_lens_facing_t>(lensInfo.data.u8[0]);
		if (lens_facing == ACAMERA_LENS_FACING_FRONT) {
			position = CameraFeed::FEED_FRONT;
		} else if (lens_facing == ACAMERA_LENS_FACING_BACK) {
			position = CameraFeed::FEED_BACK;
		} else {
			ACameraMetadata_free(metadata);
			continue;
		}

		Ref<CameraFeed> feed;
		feed.instantiate();
		feed->init_android(static_cast<ACameraManager *>(CameraServer::data->camera_manager), metadata, id, position, cameraOrientation);
		CameraServer::add_feed(feed);
	}

	ACameraManager_deleteCameraIdList(cameraIds);
}

void CameraAndroid::remove_all_feeds() {
	ERR_FAIL_NULL(CameraServer::data);

	// Deactivate all feeds before removing to ensure proper cleanup.
	// This prevents "Device is closed but session is not notified" warnings
	// that can occur if feeds are destroyed while still active.
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid() && feed->is_active()) {
			feed->deactivate_feed();
		}
	}

	// remove existing devices
	for (int i = CameraServer::data->feeds.size() - 1; i >= 0; i--) {
		CameraServer::remove_feed(CameraServer::data->feeds[i]);
	}

	if (static_cast<ACameraManager *>(CameraServer::data->camera_manager) != nullptr) {
		ACameraManager_delete(static_cast<ACameraManager *>(CameraServer::data->camera_manager));
		CameraServer::static_cast<ACameraManager *>(CameraServer::data->camera_manager) = nullptr;
	}
}

void CameraAndroid::set_monitoring_feeds(bool p_monitoring_feeds) {
	if (p_monitoring_feeds == CameraServer::is_monitoring_feeds()) {
		return;
	}

	CameraServer::set_monitoring_feeds_state(p_monitoring_feeds);
	if (p_monitoring_feeds) {
		if (static_cast<ACameraManager *>(CameraServer::data->camera_manager) == nullptr) {
			CameraServer::static_cast<ACameraManager *>(CameraServer::data->camera_manager) = ACameraManager_create();
		}

		// Update feeds
		update_feeds();
	} else {
		remove_all_feeds();
	}
}

void CameraAndroid::handle_application_pause() {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_pause();
		}
	}
}

void CameraAndroid::handle_application_resume() {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_resume();
		}
	}
}

void CameraAndroid::handle_display_rotation_change(int) {
	ERR_FAIL_NULL(CameraServer::data);
	for (int i = 0; i < CameraServer::data->feeds.size(); i++) {
		Ref<CameraFeed> feed = CameraServer::data->feeds[i];
		if (feed.is_valid()) {
			feed->handle_rotation_change();
		}
	}
}

std::optional<int> CameraFeed::PlatformData::calculate_rotation(const CameraRotationParams &p_params) {
	if (p_params.first < 0 || p_params.first > 270 || p_params.first % 90 != 0) {
		return std::nullopt;
	}

	int rotation_angle = p_params.first - p_params.second;
	return normalize_angle(rotation_angle);
}

int CameraFeed::PlatformData::normalize_angle(int p_angle) {
	while (p_angle < 0) {
		p_angle += 360;
	}
	return p_angle % 360;
}

int CameraFeed::PlatformData::get_display_rotation() {
	return DisplayServer::driver_as<DisplayServerAndroid>()->get_display_rotation();
}

int CameraFeed::PlatformData::get_app_orientation() {
	GodotIOJavaWrapper *godot_io_java = OS_Android::get_godot_io_java();
	ERR_FAIL_NULL_V(godot_io_java, 0);

	int orientation = godot_io_java->get_screen_orientation();
	switch (orientation) {
		case 0: // SCREEN_LANDSCAPE
			return 90;
		case 1: // SCREEN_PORTRAIT
			return 0;
		case 2: // SCREEN_REVERSE_LANDSCAPE
			return 270;
		case 3: // SCREEN_REVERSE_PORTRAIT
			return 180;
		case 4: // SCREEN_SENSOR_LANDSCAPE
		case 5: // SCREEN_SENSOR_PORTRAIT
		case 6: // SCREEN_SENSOR
		default:
			return get_display_rotation();
	}
}
#endif // defined(ANDROID_ENABLED)
#endif // defined(MODULE_CAMERA_ENABLED)

CameraFeed::~CameraFeed()
{
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		if (is_active()) {
			deactivate_feed();
		}
		memdelete(impl);
		impl = nullptr;
	}
#endif
	// Free our textures
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(texture[CameraServer::FEED_Y_IMAGE]);
	Renderer::free_rid(texture[CameraServer::FEED_CBCR_IMAGE]);
}

String CameraFeed::get_device_name() const
{
#if defined(MODULE_CAMERA_ENABLED) && defined(LINUXBSD_ENABLED)
	if (impl) {
		return impl->device_name;
	}
#endif
	return name;
}

bool CameraFeed::activate_feed()
{
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		return impl->activate();
	}
#endif
	return false;
}

void CameraFeed::deactivate_feed()
{
#if defined(MODULE_CAMERA_ENABLED) && (defined(LINUXBSD_ENABLED) || defined(ANDROID_ENABLED))
	if (impl) {
		impl->deactivate();
	}
#endif
}

#if defined(MODULE_REGEX_ENABLED)
#include "servers/display/display_server.h"

extern "C"
{
#include <pcre2.h>
}

static void* _regex_malloc(PCRE2_SIZE size, void* user) { return memalloc(size); }

static void _regex_free(void* ptr, void* user)
{
	if (ptr) {
		memfree(ptr);
	}
}

String RegExMatch::get_subject() const { return subject; }

int RegExMatch::get_group_count() const
{
	if (data.is_empty()) {
		return 0;
	}
	return data.size() - 1;
}

PackedStringArray RegExMatch::get_strings() const
{
	PackedStringArray result;

	int size = data.size();

	for (int i = 0; i < size; i++) {
		int start = data[i].first;

		if (start == -1) {
			result.append(String());
			continue;
		}

		int length = data[i].second - start;

		result.append(subject.substr(start, length));
	}

	return result;
}

void RegEx::_pattern_info(uint32_t what, void* where) const
{
	pcre2_pattern_info_32((pcre2_code_32*)code, what, where);
}

Ref<RegEx> RegEx::create_from_string(const String& p_pattern, bool p_show_error)
{
	Ref<RegEx> ret;
	ret.instantiate();
	ret->compile(p_pattern, p_show_error);
	return ret;
}

void RegEx::clear()
{
	if (code) {
		pcre2_code_free_32((pcre2_code_32*)code);
		code = nullptr;
	}
}

Error RegEx::compile(const String& p_pattern, bool p_show_error)
{
	pattern = p_pattern;
	clear();

	int err;
	PCRE2_SIZE offset;
	uint32_t flags = PCRE2_DUPNAMES;

	pcre2_general_context_32* gctx = (pcre2_general_context_32*)general_ctx;
	pcre2_compile_context_32* cctx = pcre2_compile_context_create_32(gctx);
	PCRE2_SPTR32 p = (PCRE2_SPTR32)pattern.get_data();

	code = pcre2_compile_32(p, pattern.length(), flags, &err, &offset, cctx);

	pcre2_compile_context_free_32(cctx);

	if (!code) {
		if (p_show_error) {
			PCRE2_UCHAR32 buf[256];
			pcre2_get_error_message_32(err, buf, 256);
			String message = String::num_int64(offset) + ": " + String((const char32_t*)buf);
			ERR_PRINT(message);
		}
		return FAILED;
	}
	return OK;
}

Ref<RegExMatch> RegEx::search(const String& p_subject, int p_offset, int p_end) const
{
	ERR_FAIL_COND_V(!is_valid(), nullptr);
	ERR_FAIL_COND_V_MSG(p_offset < 0, nullptr, "RegEx search offset must be >= 0");

	Ref<RegExMatch> result = memnew(RegExMatch);

	int length = p_subject.length();
	if (p_end >= 0 && p_end < length) {
		length = p_end;
	}

	pcre2_code_32* c = (pcre2_code_32*)code;
	pcre2_general_context_32* gctx = (pcre2_general_context_32*)general_ctx;
	pcre2_match_context_32* mctx = pcre2_match_context_create_32(gctx);
	PCRE2_SPTR32 s = (PCRE2_SPTR32)p_subject.get_data();

	pcre2_match_data_32* match = pcre2_match_data_create_from_pattern_32(c, gctx);

	int res = pcre2_match_32(c, s, length, p_offset, 0, match, mctx);

	if (res < 0) {
		pcre2_match_data_free_32(match);
		pcre2_match_context_free_32(mctx);

		return nullptr;
	}

	uint32_t size = pcre2_get_ovector_count_32(match);
	PCRE2_SIZE* ovector = pcre2_get_ovector_pointer_32(match);

	result->data.resize(size);

	for (uint32_t i = 0; i < size; i++) {
		result->data.write[i].first = ovector[i * 2];
		result->data.write[i].second = ovector[i * 2 + 1];
	}

	pcre2_match_data_free_32(match);
	pcre2_match_context_free_32(mctx);

	result->subject = p_subject;

	uint32_t count;
	const char32_t* table;
	uint32_t entry_size;

	_pattern_info(PCRE2_INFO_NAMECOUNT, &count);
	_pattern_info(PCRE2_INFO_NAMETABLE, &table);
	_pattern_info(PCRE2_INFO_NAMEENTRYSIZE, &entry_size);

	for (uint32_t i = 0; i < count; i++) {
		char32_t id = table[i * entry_size];
		if (result->data[id].first == -1) {
			continue;
		}
		String name = &table[i * entry_size + 1];
		if (result->names.has(name)) {
			continue;
		}

		result->names.insert(name, id);
	}

	return result;
}

int RegEx::_sub(const String& p_subject, const String& p_replacement, int p_offset, int p_end,
	uint32_t p_flags, String& r_output) const
{
	// `safety_zone` is the number of chars we allocate in addition to the number of chars expected
	// in order to guard against the PCRE API writing one additional `\0` at the end. PCRE's API
	// docs are unclear on whether PCRE understands outlength in `pcre2_substitute(`) as counting an
	// implicit additional terminating char or not. Always allocating one char more than telling
	// PCRE has us on the safe side.
	const int safety_zone = 1;

	PCRE2_SIZE olength =
		p_subject.length() + 1; // Space for output string and one terminating `\0` character.
	Vector<char32_t> output;
	output.resize(olength + safety_zone);

	PCRE2_SIZE length = p_subject.length();
	if (p_end >= 0 && (uint32_t)p_end < length) {
		length = p_end;
	}

	pcre2_code_32* c = (pcre2_code_32*)code;
	pcre2_general_context_32* gctx = (pcre2_general_context_32*)general_ctx;
	pcre2_match_context_32* mctx = pcre2_match_context_create_32(gctx);
	PCRE2_SPTR32 s = (PCRE2_SPTR32)p_subject.get_data();
	PCRE2_SPTR32 r = (PCRE2_SPTR32)p_replacement.get_data();
	PCRE2_UCHAR32* o = (PCRE2_UCHAR32*)output.ptrw();

	pcre2_match_data_32* match = pcre2_match_data_create_from_pattern_32(c, gctx);

	int res = pcre2_substitute_32(
		c, s, length, p_offset, p_flags, match, mctx, r, p_replacement.length(), o, &olength);

	if (res == PCRE2_ERROR_NOMEMORY) {
		output.resize(olength + safety_zone);
		o = (PCRE2_UCHAR32*)output.ptrw();
		res = pcre2_substitute_32(
			c, s, length, p_offset, p_flags, match, mctx, r, p_replacement.length(), o, &olength);
	}

	pcre2_match_data_free_32(match);
	pcre2_match_context_free_32(mctx);

	if (res >= 0) {
		r_output = String::utf32(Span(output.ptr(), olength)) + p_subject.substr(length);
	}

	return res;
}

String RegEx::sub(
	const String& p_subject, const String& p_replacement, bool p_all, int p_offset, int p_end) const
{
	ERR_FAIL_COND_V(!is_valid(), String());
	ERR_FAIL_COND_V_MSG(p_offset < 0, String(), "RegEx sub offset must be >= 0");

	uint32_t flags = PCRE2_SUBSTITUTE_OVERFLOW_LENGTH | PCRE2_SUBSTITUTE_UNSET_EMPTY;
	if (p_all) {
		flags |= PCRE2_SUBSTITUTE_GLOBAL;
	}

	String output;
	const int res = _sub(p_subject, p_replacement,
p_offset, p_end, flags, output);

	if (res < 0) {
		PCRE2_UCHAR32 buf[256];
		pcre2_get_error_message_32(res, buf, 256);
		String message = "PCRE2 Error: " + String((const char32_t*)buf);
		ERR_PRINT(message);

		if (res == PCRE2_ERROR_NOSUBSTRING) {
			flags |= PCRE2_SUBSTITUTE_UNKNOWN_UNSET;
			_sub(p_subject, p_replacement, p_offset, p_end, flags, output);
		}
	}

	return output;
}

bool RegEx::is_valid() const { return (code != nullptr); }

String RegEx::get_pattern() const { return pattern; }

int RegEx::get_group_count() const
{
	ERR_FAIL_COND_V(!is_valid(), 0);

	uint32_t count;

	_pattern_info(PCRE2_INFO_CAPTURECOUNT, &count);

	return count;
}

PackedStringArray RegEx::get_names() const
{
	PackedStringArray result;

	ERR_FAIL_COND_V(!is_valid(), result);

	uint32_t count;
	const char32_t* table;
	uint32_t entry_size;

	_pattern_info(PCRE2_INFO_NAMECOUNT, &count);
	_pattern_info(PCRE2_INFO_NAMETABLE, &table);
	_pattern_info(PCRE2_INFO_NAMEENTRYSIZE, &entry_size);

	for (uint32_t i = 0; i < count; i++) {
		String name = &table[i * entry_size + 1];
		if (!result.has(name)) {
			result.append(name);
		}
	}

	return result;
}

RegEx::RegEx()
{
	general_ctx = pcre2_general_context_create_32(&_regex_malloc, &_regex_free, nullptr);
}

RegEx::RegEx(const String& p_pattern)
{
	general_ctx = pcre2_general_context_create_32(&_regex_malloc, &_regex_free, nullptr);
	compile(p_pattern);
}

RegEx::~RegEx()
{
	if (code) {
		pcre2_code_free_32((pcre2_code_32*)code);
	}
	pcre2_general_context_free_32((pcre2_general_context_32*)general_ctx);
}

#ifndef DISABLE_DEPRECATED

Ref<RegEx> RegEx::_create_from_string_bind_compat_95212(const String& p_pattern)
{
	return create_from_string(p_pattern, true);
}

Error RegEx::_compile_bind_compat_95212(const String& p_pattern)
{
	return compile(p_pattern, true);
}

void RegEx::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

void initialize_regex_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void uninitialize_regex_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_REGEX_ENABLED)

#if defined(MODULE_ZIP_ENABLED)
#include "servers/display/display_server.h"

// ZIPPacker

Error ZIPPacker::open(const String& p_path, ZipAppend p_append)
{
	if (fa.is_valid()) {
		close();
	}

	zlib_filefunc_def io = zipio_create_io(&fa);
	zf = zipOpen2(p_path.utf8().get_data(), p_append, nullptr, &io);
	return zf != nullptr ? OK : FAILED;
}

Error ZIPPacker::close()
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), FAILED, "ZIPPacker cannot be closed because it is not open.");

	Error err = zipClose(zf, nullptr) == ZIP_OK ? OK : FAILED;
	if (err == OK) {
		DEV_ASSERT(fa.is_null());
		directories.clear();
		zf = nullptr;
	}

	return err;
}

void ZIPPacker::set_compression_level(int p_compression_level)
{
	ERR_FAIL_COND_MSG(
		p_compression_level < Z_DEFAULT_COMPRESSION || p_compression_level > Z_BEST_COMPRESSION,
		"Invalid compression level.");
	compression_level = p_compression_level;
}

int ZIPPacker::get_compression_level() const { return compression_level; }

Error ZIPPacker::write_file(const Vector<uint8_t>& p_data)
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), FAILED, "ZIPPacker must be opened before use.");

	return zipWriteInFileInZip(zf, p_data.ptr(), p_data.size()) == ZIP_OK ? OK : FAILED;
}

Error ZIPPacker::close_file()
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), FAILED, "ZIPPacker must be opened before use.");

	return zipCloseFileInZip(zf) == ZIP_OK ? OK : FAILED;
}

ZIPPacker::ZIPPacker() {}

ZIPPacker::~ZIPPacker()
{
	if (fa.is_valid()) {
		close();
	}
}

Error ZIPPacker::start_file(
	const String& p_path, uint32_t p_permissions, uint64_t p_modified_time)
{
	return OK;
}

// ZIPReader

Error ZIPReader::open(const String& p_path)
{
	if (fa.is_valid()) {
		close();
	}

	zlib_filefunc_def io = zipio_create_io(&fa);
	uzf = unzOpen2(p_path.utf8().get_data(), &io);
	return uzf != nullptr ? OK : FAILED;
}

Error ZIPReader::close()
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), FAILED, "ZIPReader cannot be closed because it is not open.");

	Error err = unzClose(uzf) == UNZ_OK ? OK : FAILED;
	if (err == OK) {
		DEV_ASSERT(fa.is_null());
		uzf = nullptr;
	}

	return err;
}

PackedStringArray ZIPReader::get_files()
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), PackedStringArray(), "ZIPReader must be opened before use.");

	unz_global_info gi;
	int err = unzGetGlobalInfo(uzf, &gi);
	ERR_FAIL_COND_V(err != UNZ_OK, PackedStringArray());
	if (gi.number_entry == 0) {
		return PackedStringArray();
	}

	err = unzGoToFirstFile(uzf);
	ERR_FAIL_COND_V(err != UNZ_OK, PackedStringArray());

	List<String> s;
	do {
		unz_file_info64 file_info;
		String filepath;

		err = godot_unzip_get_current_file_info(uzf, file_info, filepath);
		if (err == UNZ_OK) {
			s.push_back(filepath);
		}
	} while (unzGoToNextFile(uzf) == UNZ_OK);

	PackedStringArray arr;
	arr.resize(s.size());
	int idx = 0;
	for (const List<String>::Element* E = s.front(); E; E = E->next()) {
		arr.set(idx++, E->get());
	}
	return arr;
}

PackedByteArray ZIPReader::read_file(const String& p_path, bool p_case_sensitive)
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), PackedByteArray(), "ZIPReader must be opened before use.");

	int err = UNZ_OK;

	// Locate and open the file.
	err = godot_unzip_locate_file(uzf, p_path, p_case_sensitive);
	ERR_FAIL_COND_V_MSG(
		err != UNZ_OK, PackedByteArray(), "File does not exist in zip archive: " + p_path);
	err = unzOpenCurrentFile(uzf);
	ERR_FAIL_COND_V_MSG(
		err != UNZ_OK, PackedByteArray(), "Could not open file within zip archive.");

	// Read the file info.
	unz_file_info info;
	err = unzGetCurrentFileInfo(uzf, &info, nullptr, 0, nullptr, 0, nullptr, 0);
	ERR_FAIL_COND_V_MSG(
		err != UNZ_OK, PackedByteArray(), "Unable to read file information from zip archive.");
	ERR_FAIL_COND_V_MSG(info.uncompressed_size > INT_MAX, PackedByteArray(),
		"File contents too large to read from zip archive (>2 GB).");

	// Read the file data.
	PackedByteArray data;
	data.resize(info.uncompressed_size);
	uint8_t* buffer = data.ptrw();
	int to_read = data.size();
	while (to_read > 0) {
		int bytes_read = unzReadCurrentFile(uzf, buffer, to_read);
		ERR_FAIL_COND_V_MSG(
			bytes_read < 0, PackedByteArray(), "IO/zlib error reading file from zip archive.");
		ERR_FAIL_COND_V_MSG(bytes_read == UNZ_EOF && to_read != 0, PackedByteArray(),
			"Incomplete file read from zip archive.");
		DEV_ASSERT(bytes_read <= to_read);
		buffer += bytes_read;
		to_read -= bytes_read;
	}

	// Verify the data and return.
	err = unzCloseCurrentFile(uzf);
	ERR_FAIL_COND_V_MSG(
		err != UNZ_OK, PackedByteArray(), "CRC error reading file from zip archive.");
	return data;
}

bool ZIPReader::file_exists(const String& p_path, bool p_case_sensitive)
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), false, "ZIPReader must be opened before use.");

	int cs = p_case_sensitive ? 1 : 2;
	if (unzLocateFile(uzf, p_path.utf8().get_data(), cs) != UNZ_OK) {
		return false;
	}
	if (unzOpenCurrentFile(uzf) != UNZ_OK) {
		return false;
	}

	unzCloseCurrentFile(uzf);
	return true;
}

int ZIPReader::get_compression_level(const String& p_path, bool p_case_sensitive)
{
	ERR_FAIL_COND_V_MSG(fa.is_null(), -1, "ZIPReader must be opened before use.");

	int cs = p_case_sensitive ? 1 : 2;
	if (unzLocateFile(uzf, p_path.utf8().get_data(), cs) != UNZ_OK) {
		return -1;
	}

	int method;
	int level;
	if (unzOpenCurrentFile2(uzf, &method, &level, 1) != UNZ_OK) {
		return -1;
	}

	unzCloseCurrentFile(uzf);

	return level;
}

ZIPReader::ZIPReader() {}

ZIPReader::~ZIPReader()
{
	if (fa.is_valid()) {
		close();
	}
}

// Module registration

void initialize_zip_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

void uninitialize_zip_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_ZIP_ENABLED)
