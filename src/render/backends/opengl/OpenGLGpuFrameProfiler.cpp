#include "render/backends/opengl/OpenGLGpuFrameProfiler.h"

namespace Priston
{
namespace Render
{
	bool OpenGLGpuFrameProfiler::Initialize()
	{
		Shutdown();
		if(!glGenQueries || !glDeleteQueries || !glQueryCounter ||
			!glGetQueryObjectuiv || !glGetQueryObjectui64v)
			return false;
		while(glGetError() != GL_NO_ERROR) {}
		for(FrameQueries& frame : frames_)
		{
			glGenQueries(static_cast<GLsizei>(kGpuProfilePassCount), frame.begin.data());
			glGenQueries(static_cast<GLsizei>(kGpuProfilePassCount), frame.end.data());
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
				if(!frame.begin[pass] || !frame.end[pass])
				{
					Shutdown();
					return false;
				}
		}
		if(glGetError() != GL_NO_ERROR)
		{
			Shutdown();
			while(glGetError() != GL_NO_ERROR) {}
			return false;
		}
		ready_ = true;
		return true;
	}

	void OpenGLGpuFrameProfiler::Shutdown()
	{
		if(glDeleteQueries)
			for(FrameQueries& frame : frames_)
			{
				if(frame.begin[0])
					glDeleteQueries(static_cast<GLsizei>(kGpuProfilePassCount), frame.begin.data());
				if(frame.end[0])
					glDeleteQueries(static_cast<GLsizei>(kGpuProfilePassCount), frame.end.data());
			}
		frames_ = {};
		current_ = nullptr;
		ready_ = false;
	}

	void OpenGLGpuFrameProfiler::BeginFrame(std::uint64_t frameId)
	{
		if(!ready_)
			return;
		FrameQueries& frame = frames_[frameId % kGpuQueryFrameRingSize];
		if(!frame.Acquire(frameId))
		{
			current_ = nullptr;
			return;
		}
		current_ = &frame;
	}

	void OpenGLGpuFrameProfiler::Begin(GpuProfilePass pass)
	{
		if(!current_)
			return;
		const std::size_t index = static_cast<std::size_t>(pass);
		if(!current_->Begin(pass))
			return;
		glQueryCounter(current_->begin[index], GL_TIMESTAMP);
	}

	void OpenGLGpuFrameProfiler::End(GpuProfilePass pass)
	{
		if(!current_)
			return;
		const std::size_t index = static_cast<std::size_t>(pass);
		if(!current_->End(pass))
			return;
		glQueryCounter(current_->end[index], GL_TIMESTAMP);
	}

	void OpenGLGpuFrameProfiler::EndFrame()
	{
		if(current_)
			current_->Submit();
		current_ = nullptr;
	}

	bool OpenGLGpuFrameProfiler::Poll(GpuFrameProfileSample* sample)
	{
		if(!ready_ || !sample)
			return false;
		for(FrameQueries& frame : frames_)
		{
			if(!frame.pending)
				continue;
			bool complete = true;
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
				if(frame.endedPassMask & (1u << pass))
				{
					GLuint available = GL_FALSE;
					glGetQueryObjectuiv(frame.end[pass], GL_QUERY_RESULT_AVAILABLE, &available);
					complete = complete && available == GL_TRUE;
				}
			if(!complete)
				continue;

			*sample = {};
			sample->frameId = frame.frameId;
			for(std::size_t pass = 0; pass < kGpuProfilePassCount; ++pass)
				if(frame.endedPassMask & (1u << pass))
				{
					GLuint64 begin = 0;
					GLuint64 end = 0;
					glGetQueryObjectui64v(frame.begin[pass], GL_QUERY_RESULT, &begin);
					glGetQueryObjectui64v(frame.end[pass], GL_QUERY_RESULT, &end);
					StoreGpuTimestamp(*sample, pass, begin, end, 1000000000);
				}
			frame.pending = false;
			return true;
		}
		return false;
	}
}
}
