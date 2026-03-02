#pragma once
#include "../pch.h"

#include "File.hpp"

namespace gstd {
	//*******************************************************************
	//CompressorStream — zstd-backed streaming compressor/decompressor
	//*******************************************************************
	class CompressorStream {
	public:
		using in_stream_t  = std::basic_istream<char, std::char_traits<char>>;
		using out_stream_t = std::basic_ostream<char, std::char_traits<char>>;
	public:
		static optional<size_t> Deflate(in_stream_t& bufIn, out_stream_t& bufOut, size_t count);
		static optional<size_t> Deflate(ByteBuffer& bufIn, out_stream_t& bufOut, size_t count);

		static optional<size_t> Inflate(in_stream_t& bufIn, out_stream_t& bufOut, size_t count);
		static optional<size_t> Inflate(ByteBuffer& bufIn, out_stream_t& bufOut, size_t count);
		static optional<size_t> Inflate(in_stream_t& bufIn, ByteBuffer& bufOut, size_t count);
		static optional<size_t> Inflate(ByteBuffer& bufIn, ByteBuffer& bufOut, size_t count);
	};
}