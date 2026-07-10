#pragma once

#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "CoreTypes.h"

namespace GameProtocol::LegacyWire
{
	inline constexpr uint8 InitialRCode = 130;
	inline constexpr int32 HeaderSize = 8;
	inline constexpr uint32 DefaultMaxFrameSize = 1024u * 1024u;

	enum class EDecodeResult : uint8
	{
		NeedMore,
		FrameReady,
		InvalidMagic,
		InvalidLength
	};

	struct FDecodedFrame
	{
		uint16 Command = 0;
		TArray<uint8> Payload;
	};

	GAMEPROTOCOL_API TArray<uint8> EncodeFrame(
		uint16 Command,
		TConstArrayView<uint8> Payload,
		uint8 RCode = InitialRCode);

	GAMEPROTOCOL_API EDecodeResult TryDecode(
		TArray<uint8>& Buffer,
		FDecodedFrame& OutFrame,
		uint8 RCode = InitialRCode,
		uint32 MaxFrameSize = DefaultMaxFrameSize);
}
