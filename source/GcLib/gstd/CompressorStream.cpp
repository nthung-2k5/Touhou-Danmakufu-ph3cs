#include "source/GcLib/pch.h"
#include "CompressorStream.hpp"

using namespace gstd;

//*******************************************************************
//CompressorStream — zstd streaming implementation
//*******************************************************************

namespace {
	constexpr size_t CHUNK = 1U << 12;

	// Compress: fnRead(buf, maxBytes) -> bytes_read; fnWrite(buf, bytes)
	template<typename FnRead, typename FnWrite>
	optional<size_t> DeflateImpl(FnRead fnRead, FnWrite fnWrite, size_t count) {
		using CStreamPtr = unique_ptr<ZSTD_CStream, decltype(&ZSTD_freeCStream)>;
		CStreamPtr cstream(ZSTD_createCStream(), ZSTD_freeCStream);
		if (!cstream) return {};
		if (ZSTD_isError(ZSTD_initCStream(cstream.get(), ZSTD_CLEVEL_DEFAULT))) return {};

		auto inBuf  = make_unique<char[]>(CHUNK);
		auto outBuf = make_unique<char[]>(CHUNK);
		size_t totalOut = 0;

		while (count > 0) {
			size_t nRead = fnRead(inBuf.get(), std::min(count, CHUNK));
			if (nRead == 0) break;
			count -= nRead;

			ZSTD_inBuffer input = { inBuf.get(), nRead, 0 };
			while (input.pos < input.size) {
				ZSTD_outBuffer output = { outBuf.get(), CHUNK, 0 };
				if (ZSTD_isError(ZSTD_compressStream(cstream.get(), &output, &input)))
					return {};
				if (output.pos > 0) { fnWrite(outBuf.get(), output.pos); totalOut += output.pos; }
			}
		}

		// Flush end-of-frame
		size_t ret;
		do {
			ZSTD_outBuffer output = { outBuf.get(), CHUNK, 0 };
			ret = ZSTD_endStream(cstream.get(), &output);
			if (ZSTD_isError(ret)) return {};
			if (output.pos > 0) { fnWrite(outBuf.get(), output.pos); totalOut += output.pos; }
		} while (ret > 0);

		return totalOut;
	}

	// Decompress: fnRead(buf, maxBytes) -> bytes_read; fnWrite(buf, bytes)
	template<typename FnRead, typename FnWrite>
	optional<size_t> InflateImpl(FnRead fnRead, FnWrite fnWrite, size_t count) {
		using DStreamPtr = unique_ptr<ZSTD_DStream, decltype(&ZSTD_freeDStream)>;
		DStreamPtr dstream(ZSTD_createDStream(), ZSTD_freeDStream);
		if (!dstream) return {};
		ZSTD_initDStream(dstream.get());

		auto inBuf  = make_unique<char[]>(CHUNK);
		auto outBuf = make_unique<char[]>(CHUNK);
		size_t totalOut = 0;

		while (count > 0) {
			size_t nRead = fnRead(inBuf.get(), std::min(count, CHUNK));
			if (nRead == 0) break;
			count -= nRead;

			ZSTD_inBuffer input = { inBuf.get(), nRead, 0 };
			while (input.pos < input.size) {
				ZSTD_outBuffer output = { outBuf.get(), CHUNK, 0 };
				if (ZSTD_isError(ZSTD_decompressStream(dstream.get(), &output, &input)))
					return {};
				if (output.pos > 0) { fnWrite(outBuf.get(), output.pos); totalOut += output.pos; }
			}
		}

		return totalOut;
	}
} // anonymous namespace

optional<size_t> CompressorStream::Deflate(in_stream_t& bufIn, out_stream_t& bufOut, size_t count) {
	return DeflateImpl(
		[&](char* buf, size_t n) -> size_t { bufIn.read(buf, n); return (size_t)bufIn.gcount(); },
		[&](char* buf, size_t n) { bufOut.write(buf, n); },
		count);
}
optional<size_t> CompressorStream::Deflate(ByteBuffer& bufIn, out_stream_t& bufOut, size_t count) {
	size_t readPos = 0;
	return DeflateImpl(
		[&](char* buf, size_t n) -> size_t {
			n = std::min(n, bufIn.GetSize() - readPos);
			if (n == 0) return 0;
			memcpy(buf, bufIn.GetPointer(readPos), n);
			readPos += n;
			return n;
		},
		[&](char* buf, size_t n) { bufOut.write(buf, n); },
		count);
}

optional<size_t> CompressorStream::Inflate(in_stream_t& bufIn, out_stream_t& bufOut, size_t count) {
	return InflateImpl(
		[&](char* buf, size_t n) -> size_t { bufIn.read(buf, n); return (size_t)bufIn.gcount(); },
		[&](char* buf, size_t n) { bufOut.write(buf, n); },
		count);
}
optional<size_t> CompressorStream::Inflate(ByteBuffer& bufIn, out_stream_t& bufOut, size_t count) {
	size_t readPos = 0;
	return InflateImpl(
		[&](char* buf, size_t n) -> size_t {
			n = std::min(n, bufIn.GetSize() - readPos);
			if (n == 0) return 0;
			memcpy(buf, bufIn.GetPointer(readPos), n);
			readPos += n;
			return n;
		},
		[&](char* buf, size_t n) { bufOut.write(buf, n); },
		count);
}
optional<size_t> CompressorStream::Inflate(in_stream_t& bufIn, ByteBuffer& bufOut, size_t count) {
	return InflateImpl(
		[&](char* buf, size_t n) -> size_t { bufIn.read(buf, n); return (size_t)bufIn.gcount(); },
		[&](char* buf, size_t n) { bufOut.Write(buf, (DWORD)n); },
		count);
}
optional<size_t> CompressorStream::Inflate(ByteBuffer& bufIn, ByteBuffer& bufOut, size_t count) {
	size_t readPos = 0;
	return InflateImpl(
		[&](char* buf, size_t n) -> size_t {
			n = std::min(n, bufIn.GetSize() - readPos);
			if (n == 0) return 0;
			memcpy(buf, bufIn.GetPointer(readPos), n);
			readPos += n;
			return n;
		},
		[&](char* buf, size_t n) { bufOut.Write(buf, (DWORD)n); },
		count);
}
