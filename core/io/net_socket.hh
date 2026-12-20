/**************************************************************************/
/*  net_socket.hh                                                         */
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


#pragma once
#ifndef CORE_IO_NET_SOCKET_HH
#define CORE_IO_NET_SOCKET_HH

#include <cstddef>
#include <cstdint>

#include "core/typedefs.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/math/vector2.hh"
#include "core/math/math_3d.hh"
#include "core/string/ustring.hh"
#include "core/templates/list.hh"
#include "core/templates/hash_map.hh"
#include "core/io/resource.hh"
#include "core/io/ip.hh"
#include "core/io/file_access.hh"

// ---------------------------------------------------------------------------
// NetSocket
// ---------------------------------------------------------------------------

class NetSocket final
{
	VOLTAIRE_REFCOUNT_BODY(NetSocket)

public:
	static Ref<NetSocket> (*_create)();
	static Ref<NetSocket> create();

	enum PollType : int32_t
	{
		POLL_TYPE_IN,
		POLL_TYPE_OUT,
		POLL_TYPE_IN_OUT
	};

	enum Type : int32_t
	{
		TYPE_NONE,
		TYPE_TCP,
		TYPE_UDP,
	};

	enum class Family
	{
		NONE,
		INET,
		UNIX,
	};

	class Address
	{
		Family _family = Family::NONE;
		CharString _path;
		IPAddress _ip;
		uint16_t _port = 0;

	public:
		_FORCE_INLINE_ Family get_family() const { return _family; }
		_FORCE_INLINE_ bool is_inet() const { return _family == Family::INET; }
		_FORCE_INLINE_ bool is_unix() const { return _family == Family::UNIX; }
		_FORCE_INLINE_ bool is_valid() const { return is_inet() || is_unix(); }
		_FORCE_INLINE_ const IPAddress& ip() const { return _ip; }
		_FORCE_INLINE_ const uint16_t& port() const { return _port; }
		_FORCE_INLINE_ const CharString& get_path() const { return _path; }

		Address() {}
		Address(const IPAddress& p_addr, uint16_t p_port) : _family(Family::INET), _ip(p_addr), _port(p_port) {}
		Address(const String& p_path) : _family(Family::UNIX), _path(p_path.utf8()) {}
		Address(const CharString& p_path) : _family(Family::UNIX), _path(p_path) {}
	};

#if defined(WINDOWS_ENABLED) || (defined(UNIX_ENABLED) && !defined(UNIX_SOCKET_UNAVAILABLE))
private:
	enum NetError
	{
		ERR_NET_WOULD_BLOCK,
		ERR_NET_IS_CONNECTED,
		ERR_NET_IN_PROGRESS,
		ERR_NET_ADDRESS_INVALID_OR_UNAVAILABLE,
		ERR_NET_UNAUTHORIZED,
		ERR_NET_BUFFER_TOO_SMALL,
		ERR_NET_OTHER,
	};

#if defined(WINDOWS_ENABLED)
	uintptr_t _sock = ~(uintptr_t)0;
	IP::Type _ip_type = IP::TYPE_NONE;
	bool _is_stream = false;

	NetError _get_socket_error() const;
	void _set_socket(uintptr_t p_sock, IP::Type p_ip_type, bool p_is_stream);
	_FORCE_INLINE_ Error _change_multicast_group(IPAddress p_ip, String p_if_name, bool p_add);
	bool _can_use_ip(const IPAddress& p_ip, const bool p_for_bind) const;
#else
	int _sock = -1;
	Family _family = Family::NONE;
	IP::Type _ip_type = IP::TYPE_NONE;
	bool _is_stream = false;
	CharString _unix_path;
	bool _unlink_on_close = false;
	bool wants_broadcast = false;
	int multicast_groups = 0;

	NetError _get_socket_error() const;
	void _set_socket(int p_sock, IP::Type p_ip_type, bool p_is_stream);
	_FORCE_INLINE_ Error _change_multicast_group(IPAddress p_ip, String p_if_name, bool p_add);
	_FORCE_INLINE_ void _set_close_exec_enabled(bool p_enabled);

	bool _can_use_ip(const IPAddress& p_ip, const bool p_for_bind) const;
	bool _can_use_path(const CharString& p_path) const;

	Error _inet_open(Type p_sock_type, IP::Type& r_ip_type);
	Error _inet_bind(IPAddress p_addr, uint16_t p_port);
	Error _inet_connect_to_host(IPAddress p_addr, uint16_t p_port);
	Error _inet_get_socket_address(IPAddress* r_ip, uint16_t* r_port) const;
	Ref<NetSocket> _inet_accept(IPAddress& r_ip, uint16_t& r_port);

	Error _unix_open();
	Error _unix_bind(const CharString& p_path);
	Error _unix_connect_to_host(const CharString& p_path);
	Ref<NetSocket> _unix_accept();
#endif

	static Ref<NetSocket> _create_func();

public:
	static inline void (*multicast_lock_acquire_fn)() = nullptr;
	static inline void (*multicast_lock_release_fn)() = nullptr;

	static void make_default();
	static void cleanup();

	Error open(Family p_family, Type p_type, IP::Type& r_ip_type);
	void close();
	Error bind(Address p_addr);
	Error listen(int p_max_pending);
	Error connect_to_host(Address p_addr);
	Error poll(PollType p_type, int p_timeout) const;
	Error recv(uint8_t* p_buffer, int p_len, int& r_read);
	Error recvfrom(uint8_t* p_buffer, int p_len, int& r_read, IPAddress& r_ip,
		uint16_t& r_port, bool p_peek = false);
	Error send(const uint8_t* p_buffer, int p_len, int& r_sent);
	Error sendto(
		const uint8_t* p_buffer, int p_len, int& r_sent, IPAddress p_ip, uint16_t p_port);
	Ref<NetSocket> accept(Address& r_addr);

	bool is_open() const;
	int get_available_bytes() const;
	Error get_socket_address(Address* r_addr) const;

	Error set_broadcasting_enabled(bool p_enabled);
	void set_blocking_enabled(bool p_enabled);
	void set_ipv6_only_enabled(bool p_enabled);
	void set_tcp_no_delay_enabled(bool p_enabled);
	void set_reuse_address_enabled(bool p_enabled);
	Error join_multicast_group(const IPAddress& p_multi_address, const String& p_if_name);
	Error leave_multicast_group(const IPAddress& p_multi_address, const String& p_if_name);

	NetSocket();
	~NetSocket();
#else
private:
	static Ref<NetSocket> _create_func() { return memnew(NetSocket); }

public:
	static void make_default() { _create = _create_func; }
	static void cleanup() { _create = nullptr; }

	Error open(Family p_family, Type p_type, IP::Type& r_ip_type) { return ERR_UNAVAILABLE; }
	void close() {}
	Error bind(Address p_addr) { return ERR_UNAVAILABLE; }
	Error listen(int p_max_pending) { return ERR_UNAVAILABLE; }
	Error connect_to_host(Address p_addr) { return ERR_UNAVAILABLE; }
	Error poll(PollType p_type, int p_timeout) const { return ERR_UNAVAILABLE; }
	Error recv(uint8_t* p_buffer, int p_len, int& r_read) { return ERR_UNAVAILABLE; }
	Error recvfrom(uint8_t* p_buffer, int p_len, int& r_read, IPAddress& r_ip,
		uint16_t& r_port, bool p_peek = false) { return ERR_UNAVAILABLE; }
	Error send(const uint8_t* p_buffer, int p_len, int& r_sent) { return ERR_UNAVAILABLE; }
	Error sendto(const uint8_t* p_buffer, int p_len, int& r_sent, IPAddress p_ip, uint16_t p_port) { return ERR_UNAVAILABLE; }
	Ref<NetSocket> accept(Address& r_addr) { return Ref<NetSocket>(); }

	bool is_open() const { return false; }
	int get_available_bytes() const { return -1; }
	Error get_socket_address(Address* r_addr) const { return ERR_UNAVAILABLE; }

	Error set_broadcasting_enabled(bool p_enabled) { return ERR_UNAVAILABLE; }
	void set_blocking_enabled(bool p_enabled) {}
	void set_ipv6_only_enabled(bool p_enabled) {}
	void set_tcp_no_delay_enabled(bool p_enabled) {}
	void set_reuse_address_enabled(bool p_enabled) {}
	Error join_multicast_group(const IPAddress& p_multi_address, const String& p_if_name) { return ERR_UNAVAILABLE; }
	Error leave_multicast_group(const IPAddress& p_multi_address, const String& p_if_name) { return ERR_UNAVAILABLE; }

	NetSocket() = default;
	~NetSocket() = default;
#endif
};

using NetSocketUnix = NetSocket;
using NetSocketWinSock = NetSocket;

// ---------------------------------------------------------------------------
// Cryptography & TLS
// ---------------------------------------------------------------------------

class HashingContext
{
	VOLTAIRE_REFCOUNT_BODY(HashingContext)

public:
	enum HashType : int32_t
	{
		HASH_MD5,
		HASH_SHA1,
		HASH_SHA256
	};

private:
	void* ctx = nullptr;
	HashType type = HASH_MD5;

protected:
	void _create_ctx(HashType p_type);
	void _delete_ctx();

public:
	Error start(HashType p_type);
	Error update(const Vector<uint8_t>& p_chunk);
	Vector<uint8_t> finish();

	~HashingContext();
};

struct MbedTLSState;

class CryptoKey : public Resource
{
private:
	MbedTLSState* data = nullptr;

public:
	static CryptoKey* create(bool p_notify_postinitialize = true);
	static bool is_available();

	MbedTLSState* get_data() const { return data; }

	Error load(const String& p_path, bool p_public_only = false);
	Error save(const String& p_path, bool p_public_only = false);
	String save_to_string(bool p_public_only = false);
	Error load_from_string(const String& p_string_key, bool p_public_only = false);
	bool is_public_only() const;

	CryptoKey();
	~CryptoKey();
};

class X509Certificate : public Resource
{
private:
	MbedTLSState* data = nullptr;

public:
	static X509Certificate* create(bool p_notify_postinitialize = true);
	static bool is_available();

	MbedTLSState* get_data() const { return data; }

	Error load(const String& p_path);
	Error load_from_memory(const uint8_t* p_buffer, int p_len);
	Error save(const String& p_path);
	String save_to_string();
	Error load_from_string(const String& p_string);

	X509Certificate();
	~X509Certificate();
};

class TLSOptions
{
	VOLTAIRE_REFCOUNT_BODY(TLSOptions)

private:
	enum Mode
	{
		MODE_CLIENT = 0,
		MODE_CLIENT_UNSAFE = 1,
		MODE_SERVER = 2,
	};

	Mode mode = MODE_CLIENT;
	String common_name;
	Ref<X509Certificate> trusted_ca_chain;
	Ref<X509Certificate> own_certificate;
	Ref<CryptoKey> private_key;

public:
	static Ref<TLSOptions> client(Ref<X509Certificate> p_trusted_chain = Ref<X509Certificate>(),
		const String& p_common_name_override = String());
	static Ref<TLSOptions> client_unsafe(Ref<X509Certificate> p_trusted_chain);
	static Ref<TLSOptions> server(Ref<CryptoKey> p_own_key, Ref<X509Certificate> p_own_certificate);

	String get_common_name_override() const { return common_name; }

	Ref<X509Certificate> get_trusted_ca_chain() const { return trusted_ca_chain; }

	Ref<X509Certificate> get_own_certificate() const { return own_certificate; }

	Ref<CryptoKey> get_private_key() const { return private_key; }

	bool is_server() const { return mode == MODE_SERVER; }

	bool is_unsafe_client() const { return mode == MODE_CLIENT_UNSAFE; }
};

class HMACContext
{
	VOLTAIRE_REFCOUNT_BODY(HMACContext)

private:
	MbedTLSState* data = nullptr;

public:
	static HMACContext* create(bool p_notify_postinitialize = true);
	static bool is_available();

	Error start(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_key);
	Error update(const Vector<uint8_t>& p_data);
	Vector<uint8_t> finish();

	HMACContext();
	~HMACContext();
};

class Crypto
{
	VOLTAIRE_REFCOUNT_BODY(Crypto)

public:
	static Crypto* create(bool p_notify_postinitialize = true);
	static bool is_available();
	static void load_default_certificates(const String& p_path);

	Vector<uint8_t> generate_random_bytes(int p_bytes);
	Ref<CryptoKey> generate_rsa(int p_bytes);
	Ref<X509Certificate> generate_self_signed_certificate(Ref<CryptoKey> p_key,
		const String& p_issuer_name, const String& p_not_before, const String& p_not_after);

	Vector<uint8_t> sign(HashingContext::HashType p_hash_type,
		const Vector<uint8_t>& p_hash, Ref<CryptoKey> p_key);
	bool verify(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_hash,
		const Vector<uint8_t>& p_signature, Ref<CryptoKey> p_key);
	Vector<uint8_t> encrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_plaintext);
	Vector<uint8_t> decrypt(Ref<CryptoKey> p_key, const Vector<uint8_t>& p_ciphertext);

	Vector<uint8_t> hmac_digest(HashingContext::HashType p_hash_type, const Vector<uint8_t>& p_key,
		const Vector<uint8_t>& p_msg);

	// Compares two PackedByteArrays for equality without leaking timing information in order to
	// prevent timing attacks.
	// @see:
	// https://paragonie.com/blog/2015/11/preventing-timing-attacks-on-string-comparison-with-double-hmac-strategy
	bool constant_time_compare(const Vector<uint8_t>& p_trusted, const Vector<uint8_t>& p_received);

	Crypto();
	~Crypto();
};

namespace CryptoCore
{
	extern bool initialized;
	void initialize();
	void finalize();

	enum HashAlgorithm {
		HASH_ALG_MD5,
		HASH_ALG_SHA1,
		HASH_ALG_SHA256,
	};

	using HashContext = Pair<void *, HashAlgorithm>;
	HashContext hash_ctx_create(HashAlgorithm p_alg);
	void hash_ctx_free(HashContext &r_ctx);
	Error hash_ctx_start(HashContext &r_ctx);
	Error hash_ctx_update(HashContext &r_ctx, const uint8_t *p_src, size_t p_len);
	Error hash_ctx_finish(HashContext &r_ctx, unsigned char *r_hash);

	class AESContext {
	public:
		enum class Mode {
			NONE,
			ENCRYPT,
			DECRYPT,
		};
		enum class Cipher {
			NONE,
			CBC,
			CFB,
			ECB,
		};

	private:
		uint32_t key_id = 0;
		uint32_t alg = 0;
		void *ctx = nullptr;

		void reset();

	public:
		AESContext();
		~AESContext();

		Error setup(Mode p_mode, Cipher p_cipher, const uint8_t *p_key, size_t p_key_length, const uint8_t *p_iv, size_t p_iv_size);
		Error update(const uint8_t *p_src, size_t p_src_size, uint8_t *r_dst, size_t p_dst_size);
		Error finish(uint8_t *r_dst, size_t p_dst_size);
	};

	Error generate_random(uint8_t *r_buffer, size_t p_buffer_len);

	String b64_encode_str(const uint8_t *p_src, size_t p_src_len);
	Error b64_encode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len);
	Error b64_decode(uint8_t *r_dst, size_t p_dst_len, size_t *r_len, const uint8_t *p_src, size_t p_src_len);

	Error md5(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[16]);
	Error sha1(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[20]);
	Error sha256(const uint8_t *p_src, size_t p_src_len, unsigned char r_hash[32]);

	Error encrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]);
	Error decrypt_cfb(const uint8_t *p_src, uint8_t *r_dst, size_t p_length, const uint8_t *p_key, size_t p_key_length, const uint8_t p_iv[16]);
} // namespace CryptoCore

class AESContext
{
	VOLTAIRE_REFCOUNT_BODY(AESContext)

public:
	enum Mode : int32_t
	{
		MODE_ECB_ENCRYPT,
		MODE_ECB_DECRYPT,
		MODE_CBC_ENCRYPT,
		MODE_CBC_DECRYPT,
		MODE_MAX
	};

private:
	Mode mode = MODE_MAX;
	CryptoCore::AESContext ctx;

protected:

public:
	Error start(
		Mode p_mode, const Vector<uint8_t>& p_key, const Vector<uint8_t>& p_iv = Vector<uint8_t>());
	Vector<uint8_t> update(const Vector<uint8_t>& p_src);
	Vector<uint8_t> get_iv_state();
	void finish();
};


// ---------------------------------------------------------------------------
// StreamPeer, HTTPClient, PacketPeer & SocketServer
// ---------------------------------------------------------------------------

/**
 * Tagged byte-stream transport supporting memory buffers, GZIP compression, TLS, and TCP/Unix sockets.
 */
class StreamPeer final
{
	VOLTAIRE_REFCOUNT_BODY(StreamPeer)

public:
	enum Kind
	{
		KIND_BUFFER = 0,
		KIND_GZIP = 1,
		KIND_TLS = 2,
		KIND_SOCKET = 3,
	};

	enum Domain
	{
		DOMAIN_TCP = 0,
		DOMAIN_UDS = 1,
	};

	enum SocketStatus
	{
		SOCKET_STATUS_NONE = 0,
		SOCKET_STATUS_CONNECTING = 1,
		SOCKET_STATUS_CONNECTED = 2,
		SOCKET_STATUS_ERROR = 3,
	};

	enum TlsStatus
	{
		TLS_STATUS_DISCONNECTED = 0,
		TLS_STATUS_HANDSHAKING = 1,
		TLS_STATUS_CONNECTED = 2,
		TLS_STATUS_ERROR = 3,
		TLS_STATUS_ERROR_HOSTNAME_MISMATCH = 4,
	};

	// State for in-memory byte buffer streams (KIND_BUFFER).
	struct BufferData
	{
		Vector<uint8_t> data;
		int pointer = 0;
	};

	// State for zlib/gzip compression streams (KIND_GZIP).
	struct GzipData
	{
		void* ctx = nullptr; // Holds z_stream instance.
		bool compressing = true;
		RingBuffer<uint8_t> rb;
		Vector<uint8_t> buffer;
	};

	// State for TCP / Unix domain socket streams (KIND_SOCKET).
	struct SocketData
	{
		Domain domain = DOMAIN_TCP;
		Ref<NetSocket> sock;
		uint64_t timeout = 0;
		SocketStatus status = SOCKET_STATUS_NONE;
		NetSocket::Address peer_address;
		String peer_path;
	};

private:
	Error _put_data(const Vector<uint8_t>& p_data);
	Error _gzip_process(uint8_t* p_dst, int p_dst_size, const uint8_t* p_src, int p_src_size,
		int& r_consumed, int& r_out, bool p_close = false);
	void _gzip_close();
	Error _gzip_start(bool p_compress, bool p_is_deflate, int p_buffer_size = 65535);
	Error _socket_write(const uint8_t* p_data, int p_bytes, int& r_sent, bool p_block);
	Error _socket_read(uint8_t* p_buffer, int p_bytes, int& r_received, bool p_block);
	Error _tls_put_data(const uint8_t* p_data, int p_bytes);
	Error _tls_put_partial_data(const uint8_t* p_data, int p_bytes, int& r_sent);
	Error _tls_get_data(uint8_t* p_buffer, int p_bytes);
	Error _tls_get_partial_data(uint8_t* p_buffer, int p_bytes, int& r_received);
	int _tls_get_available_bytes() const;
	void _tls_init();
	void _tls_free();

	Kind kind = KIND_BUFFER;
	bool big_endian = false;
	BufferData buf_data;
	GzipData* gzip_data = nullptr;
	MbedTLSState* tls_data = nullptr;
	SocketData* sock_data = nullptr;

public:
	Kind get_kind() const { return kind; }

	Error put_data(const uint8_t* p_data, int p_bytes);
	Error put_partial_data(const uint8_t* p_data, int p_bytes, int& r_sent);
	Error get_data(uint8_t* p_buffer, int p_bytes);
	Error get_partial_data(uint8_t* p_buffer, int p_bytes, int& r_received);
	int get_available_bytes() const;

	/* Common binary serialization helpers */
	void set_big_endian(bool p_big_endian);
	bool is_big_endian_enabled() const;

	void put_8(int8_t p_val);
	void put_u8(uint8_t p_val);
	void put_16(int16_t p_val);
	void put_u16(uint16_t p_val);
	void put_32(int32_t p_val);
	void put_u32(uint32_t p_val);
	void put_64(int64_t p_val);
	void put_u64(uint64_t p_val);
	void put_half(float p_val);
	void put_float(float p_val);
	void put_double(double p_val);
	void put_string(const String& p_string);
	void put_utf8_string(const String& p_string);

	uint8_t get_u8();
	int8_t get_8();
	uint16_t get_u16();
	int16_t get_16();
	uint32_t get_u32();
	int32_t get_32();
	uint64_t get_u64();
	int64_t get_64();
	float get_half();
	float get_float();
	double get_double();
	String get_string(int p_bytes = -1);
	String get_utf8_string(int p_bytes = -1);

	/* Buffer operations (KIND_BUFFER) */
	void seek(int p_pos);
	int get_size() const;
	int get_position() const;
	void resize(int p_size);
	void set_data_array(const Vector<uint8_t>& p_data);
	const Vector<uint8_t>& get_data_array() const _LIFETIME_BOUND_;
	void clear();
	Ref<StreamPeer> duplicate() const;

	/* GZIP operations (KIND_GZIP) */
	Error start_compression(bool p_is_deflate, int p_buffer_size = 65535);
	Error start_decompression(bool p_is_deflate, int p_buffer_size = 65535);
	Error finish();

	/* TLS operations (KIND_TLS) */
	void poll_tls();
	Error accept_stream(Ref<StreamPeer> p_base, Ref<TLSOptions> p_options);
	Error connect_to_stream(Ref<StreamPeer> p_base, const String& p_common_name,
		Ref<TLSOptions> p_options = Ref<TLSOptions>());
	TlsStatus get_tls_status() const;
	Ref<StreamPeer> get_stream() const;
	void disconnect_from_stream();
	static StreamPeer* create_tls(bool p_notify_postinitialize = true);
	static bool is_tls_available();

	/* Socket operations (KIND_SOCKET) */
	Domain get_domain() const { return sock_data ? sock_data->domain : DOMAIN_TCP; }
	void accept_socket(Ref<NetSocket> p_sock, const NetSocket::Address& p_addr);
	Error bind(int p_port, const IPAddress& p_host = IPAddress("*"));
	Error connect_to_host(const IPAddress& p_host, int p_port);
	void set_no_delay(bool p_enabled);
	IPAddress get_connected_host() const;
	int get_connected_port() const;
	int get_local_port() const;
	Error bind(const String& p_path);
	Error bind_path(const String& p_path) { return bind(p_path); }
	Error connect_to_path(const String& p_path);
	String get_connected_path() const;
	void disconnect_from_host();
	SocketStatus get_socket_status() const;
	Error poll_socket();
	Error poll();
	Error wait(NetSocket::PollType p_type, int p_timeout = 0);

	explicit StreamPeer(Kind p_kind = KIND_BUFFER, Domain p_domain = DOMAIN_TCP);
	~StreamPeer();
};

class HTTPClient
#ifndef WEB_ENABLED
	final
#endif
{
	VOLTAIRE_REFCOUNT_BODY(HTTPClient)

public:
	enum ResponseCode
	{
		// 1xx informational
		RESPONSE_CONTINUE = 100,
		RESPONSE_SWITCHING_PROTOCOLS = 101,
		RESPONSE_PROCESSING = 102,

		// 2xx successful
		RESPONSE_OK = 200,
		RESPONSE_CREATED = 201,
		RESPONSE_ACCEPTED = 202,
		RESPONSE_NON_AUTHORITATIVE_INFORMATION = 203,
		RESPONSE_NO_CONTENT = 204,
		RESPONSE_RESET_CONTENT = 205,
		RESPONSE_PARTIAL_CONTENT = 206,
		RESPONSE_MULTI_STATUS = 207,
		RESPONSE_ALREADY_REPORTED = 208,
		RESPONSE_IM_USED = 226,

		// 3xx redirection
		RESPONSE_MULTIPLE_CHOICES = 300,
		RESPONSE_MOVED_PERMANENTLY = 301,
		RESPONSE_FOUND = 302,
		RESPONSE_SEE_OTHER = 303,
		RESPONSE_NOT_MODIFIED = 304,
		RESPONSE_USE_PROXY = 305,
		RESPONSE_SWITCH_PROXY = 306,
		RESPONSE_TEMPORARY_REDIRECT = 307,
		RESPONSE_PERMANENT_REDIRECT = 308,

		// 4xx client error
		RESPONSE_BAD_REQUEST = 400,
		RESPONSE_UNAUTHORIZED = 401,
		RESPONSE_PAYMENT_REQUIRED = 402,
		RESPONSE_FORBIDDEN = 403,
		RESPONSE_NOT_FOUND = 404,
		RESPONSE_METHOD_NOT_ALLOWED = 405,
		RESPONSE_NOT_ACCEPTABLE = 406,
		RESPONSE_PROXY_AUTHENTICATION_REQUIRED = 407,
		RESPONSE_REQUEST_TIMEOUT = 408,
		RESPONSE_CONFLICT = 409,
		RESPONSE_GONE = 410,
		RESPONSE_LENGTH_REQUIRED = 411,
		RESPONSE_PRECONDITION_FAILED = 412,
		RESPONSE_REQUEST_ENTITY_TOO_LARGE = 413,
		RESPONSE_REQUEST_URI_TOO_LONG = 414,
		RESPONSE_UNSUPPORTED_MEDIA_TYPE = 415,
		RESPONSE_REQUESTED_RANGE_NOT_SATISFIABLE = 416,
		RESPONSE_EXPECTATION_FAILED = 417,
		RESPONSE_IM_A_TEAPOT = 418,
		RESPONSE_MISDIRECTED_REQUEST = 421,
		RESPONSE_UNPROCESSABLE_ENTITY = 422,
		RESPONSE_LOCKED = 423,
		RESPONSE_FAILED_DEPENDENCY = 424,
		RESPONSE_UPGRADE_REQUIRED = 426,
		RESPONSE_PRECONDITION_REQUIRED = 428,
		RESPONSE_TOO_MANY_REQUESTS = 429,
		RESPONSE_REQUEST_HEADER_FIELDS_TOO_LARGE = 431,
		RESPONSE_UNAVAILABLE_FOR_LEGAL_REASONS = 451,

		// 5xx server error
		RESPONSE_INTERNAL_SERVER_ERROR = 500,
		RESPONSE_NOT_IMPLEMENTED = 501,
		RESPONSE_BAD_GATEWAY = 502,
		RESPONSE_SERVICE_UNAVAILABLE = 503,
		RESPONSE_GATEWAY_TIMEOUT = 504,
		RESPONSE_HTTP_VERSION_NOT_SUPPORTED = 505,
		RESPONSE_VARIANT_ALSO_NEGOTIATES = 506,
		RESPONSE_INSUFFICIENT_STORAGE = 507,
		RESPONSE_LOOP_DETECTED = 508,
		RESPONSE_NOT_EXTENDED = 510,
		RESPONSE_NETWORK_AUTH_REQUIRED = 511,
	};

	enum Method
	{
		METHOD_GET,
		METHOD_HEAD,
		METHOD_POST,
		METHOD_PUT,
		METHOD_DELETE,
		METHOD_OPTIONS,
		METHOD_TRACE,
		METHOD_CONNECT,
		METHOD_PATCH,
		METHOD_MAX
	};

	enum Status
	{
		STATUS_DISCONNECTED,
		STATUS_RESOLVING, // Resolving hostname (if passed a hostname)
		STATUS_CANT_RESOLVE,
		STATUS_CONNECTING, // Connecting to IP
		STATUS_CANT_CONNECT,
		STATUS_CONNECTED,  // Connected, requests can be made
		STATUS_REQUESTING, // Request in progress
		STATUS_BODY,	   // Request resulted in body, which must be read
		STATUS_CONNECTION_ERROR,
		STATUS_TLS_HANDSHAKE_ERROR,
	};

protected:
	static const char* _methods[METHOD_MAX];
	static const int HOST_MIN_LEN = 4;

	enum Port
	{
		PORT_HTTP = 80,
		PORT_HTTPS = 443,
	};

	Vector<String> _get_response_headers();
	Error _request_raw(Method p_method, const String& p_url, const Vector<String>& p_headers,
		const Vector<uint8_t>& p_body);
	Error _request(Method p_method, const String& p_url, const Vector<String>& p_headers,
		const String& p_body = String());

#ifdef WEB_ENABLED
	static HTTPClient* (*_create)(bool p_notify_postinitialize);
#else
private:
	Status status = STATUS_DISCONNECTED;
	IP::ResolverID resolving = IP::RESOLVER_INVALID_ID;
	int conn_port = -1; // Server to make requests to.
	String conn_host;
	int server_port = -1; // Server to connect to (might be a proxy server).
	String server_host;
	int http_proxy_port = -1; // Proxy server for http requests.
	String http_proxy_host;
	int https_proxy_port = -1; // Proxy server for https requests.
	String https_proxy_host;
	bool blocking = false;
	bool handshaking = false;
	bool head_request = false;
	Ref<TLSOptions> tls_options;

	Vector<uint8_t> response_str;

	bool chunked = false;
	Vector<uint8_t> chunk;
	int chunk_left = 0;
	bool chunk_trailer_part = false;
	int64_t body_size = -1;
	int64_t body_left = 0;
	bool read_until_eof = false;

	Ref<StreamPeer> request_buffer;
	Ref<StreamPeer> tcp_connection;
	Ref<StreamPeer> connection;
	Ref<HTTPClient> proxy_client; // Negotiate with proxy server.

	int response_num = 0;
	Vector<String> response_headers;
	// 64 KiB by default (favors fast download speeds at the cost of memory usage).
	int read_chunk_size = 65536;

	Error _get_http_data(uint8_t* p_buffer, int p_bytes, int& r_received);
#endif

public:
	static Ref<HTTPClient> create(bool p_notify_postinitialize = true);

	Error verify_headers(const Vector<String>& p_headers);

#ifdef WEB_ENABLED
	virtual Error request(Method p_method, const String& p_url, const Vector<String>& p_headers,
		const uint8_t* p_body, int p_body_size) = 0;
	virtual Error connect_to_host(const String& p_host, int p_port = -1,
		Ref<TLSOptions> p_tls_options = Ref<TLSOptions>()) = 0;

	virtual void set_connection(const Ref<StreamPeer>& p_connection) = 0;
	virtual Ref<StreamPeer> get_connection() const = 0;

	virtual void close() = 0;

	virtual Status get_status() const = 0;

	virtual bool has_response() const = 0;
	virtual bool is_response_chunked() const = 0;
	virtual int get_response_code() const = 0;
	virtual Error get_response_headers(List<String>* r_response) = 0;
	virtual int64_t get_response_body_length() const = 0;

	virtual Vector<uint8_t> read_response_body_chunk() = 0;

	virtual void set_blocking_mode(bool p_enable) = 0;
	virtual bool is_blocking_mode_enabled() const = 0;

	virtual void set_read_chunk_size(int p_size) = 0;
	virtual int get_read_chunk_size() const = 0;

	virtual Error poll() = 0;

	// Use empty string or -1 to unset
	virtual void set_http_proxy(const String& p_host, int p_port);
	virtual void set_https_proxy(const String& p_host, int p_port);

	virtual ~HTTPClient() {}
#else
	Error request(Method p_method, const String& p_url, const Vector<String>& p_headers,
		const uint8_t* p_body, int p_body_size);
	Error connect_to_host(const String& p_host, int p_port = -1,
		Ref<TLSOptions> p_tls_options = Ref<TLSOptions>());

	void set_connection(const Ref<StreamPeer>& p_connection);
	Ref<StreamPeer> get_connection() const;

	void close();

	Status get_status() const;

	bool has_response() const;
	bool is_response_chunked() const;
	int get_response_code() const;
	Error get_response_headers(List<String>* r_response);
	int64_t get_response_body_length() const;

	Vector<uint8_t> read_response_body_chunk();

	void set_blocking_mode(bool p_enable);
	bool is_blocking_mode_enabled() const;

	void set_read_chunk_size(int p_size);
	int get_read_chunk_size() const;

	Error poll();

	// Use empty string or -1 to unset
	void set_http_proxy(const String& p_host, int p_port);
	void set_https_proxy(const String& p_host, int p_port);

	HTTPClient();
	virtual ~HTTPClient();
#endif
};

class UDPServer;

class PacketPeer final
{
	VOLTAIRE_REFCOUNT_BODY(PacketPeer)

public:
	enum Kind
	{
		KIND_STREAM,
		KIND_UDP,
		KIND_DTLS,
		KIND_MULTIPLAYER_OFFLINE,
	};

	enum Status
	{
		STATUS_DISCONNECTED,
		STATUS_HANDSHAKING,
		STATUS_CONNECTED,
		STATUS_ERROR,
		STATUS_ERROR_HOSTNAME_MISMATCH,
	};

	enum TransferMode
	{
		TRANSFER_MODE_UNRELIABLE,
		TRANSFER_MODE_UNRELIABLE_ORDERED,
		TRANSFER_MODE_RELIABLE,
	};

	enum
	{
		TARGET_PEER_BROADCAST = 0,
		TARGET_PEER_SERVER = 1,
		PACKET_BUFFER_SIZE = 65536,
	};

	enum ConnectionStatus
	{
		CONNECTION_DISCONNECTED,
		CONNECTION_CONNECTING,
		CONNECTION_CONNECTED,
	};

	/* Stream-framed packet transport state (KIND_STREAM). */
	struct StreamData
	{
		mutable Ref<StreamPeer> peer;
		mutable RingBuffer<uint8_t> ring_buffer;
		mutable Vector<uint8_t> input_buffer;
		mutable Vector<uint8_t> output_buffer;
	};

	/* UDP datagram socket and ring-buffered packet queue state (KIND_UDP). */
	struct UdpData
	{
		RingBuffer<uint8_t> rb;
		uint8_t recv_buffer[PACKET_BUFFER_SIZE] = {};
		uint8_t packet_buffer[PACKET_BUFFER_SIZE] = {};
		IPAddress packet_ip;
		int packet_port = 0;
		int queue_count = 0;
		IPAddress peer_addr;
		int peer_port = 0;
		bool connected = false;
		bool blocking = true;
		bool broadcast = false;
		UDPServer* udp_server = nullptr;
		Ref<NetSocket> sock;
	};

	/* Multiplayer transport channel and connection flags (KIND_MULTIPLAYER_OFFLINE). */
	struct MultiplayerData
	{
		int transfer_channel = 0;
		TransferMode transfer_mode = TRANSFER_MODE_RELIABLE;
		bool refuse_connections = false;
	};

private:
	Kind kind = KIND_STREAM;
	mutable Error last_get_error = OK;
	int encode_buffer_max_size = 8 * 1024 * 1024;
	Vector<uint8_t> encode_buffer;

	StreamData stream_data;
	UdpData* udp_data = nullptr;
	MbedTLSState* dtls_data = nullptr;
	MultiplayerData multiplayer_data;

	Error _put_packet(const Vector<uint8_t>& p_buffer);
	Vector<uint8_t> _get_packet();
	Error _get_packet_error() const;

	Error _stream_poll_buffer() const;
	String _udp_get_packet_ip() const;
	Error _udp_set_dest_address(const String& p_address, int p_port);
	Error _udp_poll();
	void _dtls_init();
	void _dtls_destroy();
	void _dtls_poll();
	Error _dtls_put_packet(const uint8_t* p_buffer, int p_bytes);
	Error _dtls_get_packet(const uint8_t** r_buffer, int& r_bytes);
	int _dtls_get_available_packet_count() const;
	int _dtls_get_max_packet_size() const;

public:
	Kind get_kind() const { return kind; }

	int get_available_packet_count() const;
	Error get_packet(const uint8_t** r_buffer, int& r_buffer_size); ///< buffer is GONE after next get_packet
	Error put_packet(const uint8_t* p_buffer, int p_buffer_size);
	int get_max_packet_size() const;

	Error get_packet_buffer(Vector<uint8_t>& r_buffer);
	Error put_packet_buffer(const Vector<uint8_t>& p_buffer);

	void set_encode_buffer_max_size(int p_max_size);
	int get_encode_buffer_max_size() const;

	// KIND_STREAM API
	void set_stream_peer(const Ref<StreamPeer>& p_peer);
	Ref<StreamPeer> get_stream_peer() const;
	void set_input_buffer_max_size(int p_max_size);
	int get_input_buffer_max_size() const;
	void set_output_buffer_max_size(int p_max_size);
	int get_output_buffer_max_size() const;

	// KIND_UDP API
	void set_blocking_mode(bool p_enable);
	Error bind(int p_port, const IPAddress& p_bind_address = IPAddress("*"),
		int p_recv_buffer_size = 65536);
	void close();
	Error wait();
	bool is_bound() const;
	Error connect_shared_socket(Ref<NetSocket> p_sock, IPAddress p_ip, uint16_t p_port,
		UDPServer* p_server);
	void disconnect_shared_socket();
	Error store_packet(IPAddress p_ip, uint32_t p_port, uint8_t* p_buf, int p_buf_size);
	Error connect_to_host(const IPAddress& p_host, int p_port);
	bool is_socket_connected() const;
	IPAddress get_packet_address() const;
	int get_packet_port() const;
	int get_local_port() const;
	void set_dest_address(const IPAddress& p_address, int p_port);
	void set_broadcast_enabled(bool p_enabled);
	Error join_multicast_group(IPAddress p_multi_address, const String& p_if_name);
	Error leave_multicast_group(IPAddress p_multi_address, const String& p_if_name);

	// KIND_DTLS API
	MbedTLSState* get_dtls_data() const { return dtls_data; }
	void poll();
	Error connect_to_peer(Ref<PacketPeer> p_base, const String& p_hostname,
		Ref<TLSOptions> p_options = Ref<TLSOptions>());
	void disconnect_from_peer();
	Status get_status() const;
	static PacketPeer* create_dtls(bool p_notify_postinitialize = true);
	static bool is_dtls_available();
	static PacketPeer* create(bool p_notify_postinitialize = true)
	{
		return create_dtls(p_notify_postinitialize);
	}
	static bool is_available() { return is_dtls_available(); }

	// KIND_MULTIPLAYER_OFFLINE API
	void set_transfer_channel(int p_channel);
	int get_transfer_channel() const;
	void set_transfer_mode(TransferMode p_mode);
	TransferMode get_transfer_mode() const;
	void set_refuse_new_connections(bool p_enable);
	bool is_refusing_new_connections() const;
	bool is_server_relay_supported() const;
	void set_target_peer(int p_peer_id);
	int get_packet_peer() const;
	TransferMode get_packet_mode() const;
	int get_packet_channel() const;
	void disconnect_peer(int p_peer, bool p_force = false);
	bool is_server() const;
	int get_unique_id() const;
	ConnectionStatus get_connection_status() const;
	uint32_t generate_unique_id() const;

	explicit PacketPeer(Kind p_kind = KIND_UDP);
	~PacketPeer();
};

class SocketServer final
{
	VOLTAIRE_REFCOUNT_BODY(SocketServer)

private:
	enum
	{
		MAX_PENDING_CONNECTIONS = 8,
	};

	StreamPeer::Domain domain = StreamPeer::DOMAIN_TCP;
	Ref<NetSocket> _sock;

	Error _listen(const NetSocket::Address& p_addr);

public:
	Error listen(uint16_t p_port, const IPAddress& p_bind_address = IPAddress("*"));
	Error listen_path(const String& p_path);
	Error listen(const String& p_path) { return listen_path(p_path); }

	int get_local_port() const;

	bool is_listening() const;
	bool is_connection_available() const;
	Ref<StreamPeer> take_connection();
	Ref<StreamPeer> take_socket_connection() { return take_connection(); }

	void stop(); // Stop listening

	SocketServer();
	~SocketServer();
};


// ---------------------------------------------------------------------------
// UDPServer & DTLSServer
// ---------------------------------------------------------------------------

using PacketPeerUDP = PacketPeer;

class UDPServer final
{
	VOLTAIRE_REFCOUNT_BODY(UDPServer)

protected:
	enum
	{
		PACKET_BUFFER_SIZE = 65536
	};

	/* Connected or pending remote UDP client endpoint owned/tracked by UDPServer. */
	struct Peer
	{
		PacketPeer* peer = nullptr;
		IPAddress ip;
		uint16_t port = 0;
	};

	uint8_t recv_buffer[PACKET_BUFFER_SIZE];

	List<Peer> peers;
	List<Peer> pending;
	int max_pending_connections = 16;

	Ref<NetSocket> _sock;

public:
	void remove_peer(IPAddress p_ip, int p_port);
	Error listen(uint16_t p_port, const IPAddress& p_bind_address = IPAddress("*"));
	Error poll();
	int get_local_port() const;
	bool is_listening() const;
	bool is_connection_available() const;
	void set_max_pending_connections(int p_max);
	int get_max_pending_connections() const;
	Ref<PacketPeer> take_connection();

	void stop();

	UDPServer();
	~UDPServer();
};


using PacketPeerDTLS = PacketPeer;

class DTLSServer final
{
	VOLTAIRE_REFCOUNT_BODY(DTLSServer)

private:
	MbedTLSState* data = nullptr;

public:
	static bool is_available();
	static DTLSServer* create(bool p_notify_postinitialize = true);

	Error setup(Ref<TLSOptions> p_options);
	void stop();
	Ref<PacketPeer> take_connection(Ref<PacketPeer> p_peer);

	DTLSServer();
	~DTLSServer();
};

#endif // CORE_IO_NET_SOCKET_HH
