#pragma once
#include <spdlog/spdlog.h>

namespace Concord {
	class Log {
	public:
		static void Init();

		inline static std::shared_ptr<spdlog::logger>& GetCoreLogger() { return s_CoreLogger; }
		inline static std::shared_ptr<spdlog::logger>& GetClientLogger() { return s_ClientLogger; }
		inline static std::shared_ptr<spdlog::logger>& GetHostLogger() { return s_HostLogger; }
	private:
		static std::shared_ptr<spdlog::logger> s_CoreLogger;
		static std::shared_ptr<spdlog::logger> s_ClientLogger;
		static std::shared_ptr<spdlog::logger> s_HostLogger;
	};
}

// Core log macros
#define CD_CORE_TRACE(...) ::Concord::Log::GetCoreLogger()->trace(__VA_ARGS__)
#define CD_CORE_INFO(...)  ::Concord::Log::GetCoreLogger()->info(__VA_ARGS__)
#define CD_CORE_WARN(...)  ::Concord::Log::GetCoreLogger()->warn(__VA_ARGS__)
#define CD_CORE_ERROR(...) ::Concord::Log::GetCoreLogger()->error(__VA_ARGS__)
#define CD_CORE_CRITICAL(...) ::Concord::Log::GetCoreLogger()->critical(__VA_ARGS__)

// Client log macros
#define CD_CLIENT_TRACE(...)      ::Concord::Log::GetClientLogger()->trace(__VA_ARGS__)
#define CD_CLIENT_INFO(...)       ::Concord::Log::GetClientLogger()->info(__VA_ARGS__)
#define CD_CLIENT_WARN(...)       ::Concord::Log::GetClientLogger()->warn(__VA_ARGS__)
#define CD_CLIENT_ERROR(...)      ::Concord::Log::GetClientLogger()->error(__VA_ARGS__)
#define CD_CLIENT_FATAL(...)      ::Concord::Log::GetClientLogger()->fatal(__VA_ARGS__)

// Host log macros
#define CD_HOST_TRACE(...)      ::Concord::Log::GetHostLogger()->trace(__VA_ARGS__)
#define CD_HOST_INFO(...)       ::Concord::Log::GetHostLogger()->info(__VA_ARGS__)
#define CD_HOST_WARN(...)       ::Concord::Log::GetHostLogger()->warn(__VA_ARGS__)
#define CD_HOST_ERROR(...)      ::Concord::Log::GetHostLogger()->error(__VA_ARGS__)
#define CD_HOST_FATAL(...)      ::Concord::Log::GetHostLogger()->fatal(__VA_ARGS__)

//ASSERTS
#define CD_ASSERT(x, ...) { if(!(x)) { LE_ERROR("Assertion Failed: {0}", __VA_ARGS__);__debugbreak(); } }
#define CD_CORE_ASSERT(x, ...) { if(!(x)) { LE_CORE_ERROR("Assertion Failed: {0}", __VA_ARGS__);__debugbreak(); } }