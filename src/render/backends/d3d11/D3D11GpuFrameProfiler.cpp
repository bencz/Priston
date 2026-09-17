#include "render/backends/d3d11/D3D11GpuFrameProfiler.h"

namespace
{
	template<class T> void Release(T** value)
	{
		if(value && *value)
		{
			(*value)->Release();
			*value = nullptr;
		}
	}
}

namespace Priston
{
namespace Render
{
	bool D3D11GpuFrameProfiler::Initialize(ID3D11Device* device)
	{
		Shutdown();
		if(!device)
			return false;

		D3D11_QUERY_DESC timestamp = {};
		timestamp.Query = D3D11_QUERY_TIMESTAMP;
		D3D11_QUERY_DESC disjoint = {};
		disjoint.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
		for(FrameQueries& frame : frames_)
		{
			if(FAILED(device->CreateQuery(&disjoint, &frame.disjoint)))
			{
				Shutdown();
				return false;
			}
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
				if(FAILED(device->CreateQuery(&timestamp, &frame.begin[pass])) ||
					FAILED(device->CreateQuery(&timestamp, &frame.end[pass])))
				{
					Shutdown();
					return false;
				}
		}

		ready_ = true;
		return true;
	}

	void D3D11GpuFrameProfiler::Shutdown()
	{
		for(FrameQueries& frame : frames_)
		{
			Release(&frame.disjoint);
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
			{
				Release(&frame.begin[pass]);
				Release(&frame.end[pass]);
			}
		}
		frames_ = {};
		current_ = nullptr;
		ready_ = false;
	}

	void D3D11GpuFrameProfiler::BeginFrame(ID3D11DeviceContext* context,
		std::uint64_t frameId)
	{
		if(!ready_ || !context)
			return;
		FrameQueries& frame = frames_[frameId % kFrameRingSize];
		if(frame.pending)
		{
			current_ = nullptr;
			return;
		}
		frame.frameId = frameId;
		frame.activePassMask = 0;
		frame.endedPassMask = 0;
		context->Begin(frame.disjoint);
		current_ = &frame;
	}

	void D3D11GpuFrameProfiler::Begin(ID3D11DeviceContext* context,
		GpuProfilePass pass)
	{
		if(!current_ || !context)
			return;
		const std::size_t index = static_cast<std::size_t>(pass);
		if(index >= kGpuProfilePassCount)
			return;
		const std::uint32_t passBit = GpuProfilePassBit(pass);
		if(current_->activePassMask & passBit)
			return;
		context->End(current_->begin[index]);
		current_->activePassMask |= passBit;
	}

	void D3D11GpuFrameProfiler::End(ID3D11DeviceContext* context,
		GpuProfilePass pass)
	{
		if(!current_ || !context)
			return;
		const std::size_t index = static_cast<std::size_t>(pass);
		if(index >= kGpuProfilePassCount)
			return;
		const std::uint32_t passBit = GpuProfilePassBit(pass);
		if(!(current_->activePassMask & passBit) ||
			(current_->endedPassMask & passBit))
			return;
		context->End(current_->end[index]);
		current_->endedPassMask |= passBit;
	}

	void D3D11GpuFrameProfiler::EndFrame(ID3D11DeviceContext* context)
	{
		if(current_ && context)
		{
			context->End(current_->disjoint);
			current_->pending = current_->endedPassMask != 0;
		}
		current_ = nullptr;
	}

	bool D3D11GpuFrameProfiler::Poll(ID3D11DeviceContext* context,
		GpuFrameProfileSample* sample)
	{
		if(!ready_ || !context || !sample)
			return false;
		for(FrameQueries& frame : frames_)
		{
			if(!frame.pending)
				continue;
			D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint = {};
			const HRESULT disjointResult = context->GetData(frame.disjoint, &disjoint,
				sizeof(disjoint), D3D11_ASYNC_GETDATA_DONOTFLUSH);
			if(disjointResult == S_FALSE)
				continue;
			if(FAILED(disjointResult))
			{
				*sample = {};
				sample->frameId = frame.frameId;
				frame.pending = false;
				return true;
			}

			std::array<UINT64, kGpuProfilePassCount> begin = {};
			std::array<UINT64, kGpuProfilePassCount> end = {};
			bool complete = true;
			bool failed = false;
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
				if(frame.endedPassMask & (1u << pass))
				{
					const HRESULT beginResult = context->GetData(frame.begin[pass],
						&begin[pass], sizeof(begin[pass]), D3D11_ASYNC_GETDATA_DONOTFLUSH);
					const HRESULT endResult = context->GetData(frame.end[pass],
						&end[pass], sizeof(end[pass]), D3D11_ASYNC_GETDATA_DONOTFLUSH);
					complete = complete && beginResult == S_OK && endResult == S_OK;
					failed = failed || FAILED(beginResult) || FAILED(endResult);
				}
			if(failed)
			{
				*sample = {};
				sample->frameId = frame.frameId;
				frame.pending = false;
				return true;
			}
			if(!complete)
				continue;

			*sample = {};
			sample->frameId = frame.frameId;
			if(!disjoint.Disjoint && disjoint.Frequency)
				for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
					if(frame.endedPassMask & (1u << pass))
					{
						if(end[pass] >= begin[pass])
						{
							sample->milliseconds[pass] = static_cast<double>(end[pass] - begin[pass]) *
								1000.0 / static_cast<double>(disjoint.Frequency);
							sample->validPassMask |= 1u << pass;
						}
					}
			frame.pending = false;
			return true;
		}
		return false;
	}
}
}
