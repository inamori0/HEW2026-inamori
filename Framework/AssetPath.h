#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

// 絵のパスを、今使っている絵のフォルダ（assets/look2/）のものに置き換える。
//
// 以前は「見た目１／見た目２」を切り替えて見比べていて、見た目２の絵だけを
// assets/look2/ に、見た目１と同じ名前・大きさ・コマの並びで置いていた。
// 見た目２に決めて見た目１は消したが、assets/ 直下の絵の多くは
// 見た目２の絵を作るときの型（tools/build_look2.py などが読む）なので残してある。
// そのため、コードは今まで通り "assets/xxx.png" を指し、ここで assets/look2/xxx.png に読み替える。
// look2 に無い絵（ダッシュのオーブなど、見た目２でも同じ絵を使っていたもの）は元のパスのまま
namespace AssetPath
{
	inline std::wstring Resolve(const std::wstring& path)
	{
		static const std::wstring marker = L"assets/";
		static const std::wstring lookDir = L"look2/";
		const size_t pos = path.find(marker);

		if (pos == std::wstring::npos)
		{
			return path;
		}

		// 最初から look2 のフォルダを指しているもの（プレイヤーなど）はそのまま
		if (path.compare(pos + marker.size(), lookDir.size(), lookDir) == 0)
		{
			return path;
		}

		std::wstring candidate = path;
		candidate.insert(pos + marker.size(), lookDir);

		// 同じ絵を何度も読むので、ファイルがあるかどうかは一度だけ調べて覚えておく
		static std::unordered_map<std::wstring, bool> found;
		auto it = found.find(candidate);

		if (it == found.end())
		{
			std::error_code error;
			it = found.emplace(candidate, std::filesystem::exists(candidate, error)).first;
		}

		return it->second ? candidate : path;
	}
}
