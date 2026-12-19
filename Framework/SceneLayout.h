#pragma once
#include <string>
#include <vector>


class Scene;
class GameObject;

namespace SceneLayout
{
	//編集モードではステージ全体を生成
	inline bool isEditMode = false;

	struct Result
	{
		bool valid = true; // 書き込み失敗：false
		bool fileFound = false; //　読み込み失敗：false
		int objectCount = 0; //　保存したobject数
		int skippedCount = 0; // 未登録プレハブ数
		std::string message; // debug output
	};

	std::string GetPath(const std::string& sceneName);

	// ---- ステージのファイルを人ごとに分ける ----
	//
	// ステージを全員で 1 つの Game.json に作ると、別々のステージを作ってマージしたときにぶつかる
	//（1 行 1 物の形なので、ぶつからずに 2 人のステージが黙って混ざることもある）。
	// そこで「Game」シーンが読み書きするファイルを選べるようにし、人ごとに別のファイルを使う。
	// どれを選んでいるかは git に入れないファイル（assets/scenes/stage_select.local）に書くので、
	// 選び直してもぶつからない。何も選んでいなければ今まで通り Game.json

	// 「Game」シーンが使っているステージの名前（ファイル名から .json を除いたもの）
	std::string GetStageName();

	// 使うステージを変えて、その選択を覚えておく。読み直しは呼ぶ側でする
	void SetStageName(const std::string& stageName);

	// 選べるステージの一覧（assets/scenes/ の .json。タイトルは除く）
	std::vector<std::string> ListStages();

	// ステージの名前に使えるか（半角の英数字・_・- だけ。日本語のファイル名は文字化けするため）
	bool IsValidStageName(const std::string& stageName);

	Result Save(const Scene& scene, const std::string& sceneName);
	Result Load(Scene& scene, const std::string& sceneName);

	// 編集モードの「戻る」用。保存と同じ中身を、ファイルではなく文字列でやり取りする。
	// 操作の前後でこの文字列を比べて、何が変わったかを見つける（EditorUI の履歴）
	std::string SaveObjectText(const GameObject& obj);
	void ApplyObjectText(GameObject& obj, const std::string& text);

	// 名前・位置・回転・大きさ「以外」に保存する設定を持っているか。
	// 持っていない（地形のブロックなど、ほとんどのもの）なら、SaveObjectText を作らなくても
	// 名前と Transform だけで元に戻せる。編集モードに入るたびに 2500 個ぶん文字列を作ると
	// 1 秒以上止まっていたので、要るものだけ作るために使う
	bool HasObjectSettings(const GameObject& obj);

	// ステージ全体の設定（画面の UI の位置・エリア・背景）
	std::string SaveStageText(const Scene& scene);
	void ApplyStageText(Scene& scene, const std::string& text);
}
