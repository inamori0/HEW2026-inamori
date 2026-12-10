#pragma once
#include <string>


class Scene;
class GameObject;

namespace SceneLayout
{
	struct Result
	{
		bool valid = true; // 書き込み失敗：false
		bool fileFound = false; //　読み込み失敗：false
		int objectCount = 0; //　保存したobject数
		int skippedCount = 0; // 未登録プレハブ数
		std::string message; // debug output
	};

	std::string GetPath(const std::string& sceneName);

	Result Save(const Scene& scene, const std::string& sceneName);
	Result Load(Scene& scene, const std::string& sceneName);

	// 編集モードの「戻る」用。保存と同じ中身を、ファイルではなく文字列でやり取りする。
	// 操作の前後でこの文字列を比べて、何が変わったかを見つける（EditorUI の履歴）
	std::string SaveObjectText(const GameObject& obj);
	void ApplyObjectText(GameObject& obj, const std::string& text);

	// ステージ全体の設定（画面の UI の位置・エリア・背景）
	std::string SaveStageText(const Scene& scene);
	void ApplyStageText(Scene& scene, const std::string& text);
}
