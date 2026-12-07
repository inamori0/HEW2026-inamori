#pragma once

#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>

// 調査用のログ。プロジェクト直下の logs/player_debug.log に書き出す。
// ゲームを動かして再現したあと、このファイルを読めば原因を追える
namespace DebugLog
{
	inline const char* FilePath()
	{
		return "../../logs/player_debug.log";
	}

	inline std::ofstream& Stream()
	{
		static std::ofstream file = []()
			{
				std::error_code errorCode;
				std::filesystem::create_directories("../../logs", errorCode);

				return std::ofstream(FilePath(), std::ios::app);
			}();

		return file;
	}

	inline void Line(const char* format, ...)
	{
		char buffer[512];

		va_list args;
		va_start(args, format);
		vsnprintf(buffer, sizeof(buffer), format, args);
		va_end(args);

		std::ofstream& file = Stream();

		if (!file)
		{
			return;
		}

		file << buffer << '\n';
		file.flush();
	}

	// 起動のたびに空にする
	inline void Clear()
	{
		std::error_code errorCode;
		std::filesystem::create_directories("../../logs", errorCode);

		std::ofstream file(FilePath(), std::ios::trunc);
	}
}
