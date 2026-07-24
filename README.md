# OpenFunscripter (Personal Custom Build)

このリポジトリは [OpenFunscripter](https://github.com/OpenFunscripter/OpenFunscripter) を元にした個人用のカスタムビルドです。
`.funscript` ファイルの作成・編集ツールです。

## このビルドの目的

このカスタムビルドは、拡張機能 [OFS-KachikochiMultiTool](https://github.com/kachikochi-kame/OFS-KachikochiMultiTool) を動かすために作成しました。
同拡張機能が利用する `ofs.CommitMultiple` / `ofs.SetPatternPreview` などのLua拡張APIは、本家には無くこのリポジトリ側で独自に追加したものです。そのため、本家OpenFunscripterや他のビルドでは `OFS-KachikochiMultiTool` は正しく動作しません。

## 謝辞

OpenFunscripter は [OpenFunscripter プロジェクト](https://github.com/OpenFunscripter/OpenFunscripter) の開発者・コントリビューターの皆さまによって作られた、非常に完成度の高いソフトウェアです。
本リポジトリはそのソースコードを基に、個人の使用感に合わせて機能を追加・調整したものであり、オリジナルの設計・実装への敬意と感謝を込めて公開しています。
本家の開発を代替する意図はなく、あくまで個人用途のカスタマイズです。不具合等は本家ではなくこちらのリポジトリの問題である可能性が高い点、ご留意ください。

## このフォークでの主な変更点

- デフォルト言語を日本語に変更、UI文字列の翻訳・文字化け修正（Lua拡張のUI関数でフォントアトラスへの文字登録が漏れていた問題への対応を含む。`ofs.Combo`で未展開時のプレビュー文字列が登録されず文字化けする問題、および`print()`（拡張ログ出力）がフォントアトラスに文字登録されず文字化けする問題の修正を含む）
- 3Dプレビュー機能の追加
  - 実際の再生位置に同期する「3Dプレビュー」
  - 拡張機能から任意のパターンを流し込んでプレビューできる「Extension用3DPreview」
- 「MultiAxis一括追加」メニューの追加（surge/sway/twist/roll/pitchの5軸スクリプトを一括追加）
- Lua拡張API の追加
  - `ofs.CommitMultiple(scripts)`: 複数スクリプトへの変更を1回のUndoでまとめて元に戻せるようにする
  - `ofs.SetPatternPreview(data)`: Extension用3DPreviewにパターンデータを渡す
  - `ofs.SetNextItemWidth` / `ofs.SetCursorPosX` / `ofs.GetCursorPosX`、`ofs.Input`へのフォーマット引数追加
  - `ofs.ExtensionDir()`: エクステンションフォルダのパスを取得
  - `ofs.CurrentExtensionDir()`: 呼び出したエクステンション自身のフォルダのパスを取得
  - `ofs.ComboColored(txt, selectionNumber, comboItems)`: 各項目を色付きテキストセグメントで構成できるコンボボックス
- 拡張機能のエラーメッセージを選択・コピー可能に変更
- ログウィンドウを選択・コピー可能なテキストボックスに変更
- マウスホイール等をショートカットに割り当てられないように修正
- 設定ファイル（`OFS3_data`）の保存先を、実行ファイルと同じ場所を優先するように変更（ポータブル運用のため）
  - 実行ファイルの場所に書き込めない場合（例: Program Filesにインストールし管理者権限が無い場合）は、従来通りOS依存のユーザーデータフォルダに自動的にフォールバックします
  - **既存ユーザーへの注意:** 書き込み可能な場所で実行している場合、以前の設定・バックアップとは別の場所を参照するようになります
- MSVCビルド時のUTF-8関連の警告に対応
- インストーラーでの配布は行わず、ポータブル版（zip展開のみ）での配布に変更

### ビルド方法（コントリビュート・フォークする方向け）
1. リポジトリをクローン
2. `cd "OpenFunscripter"`
3. `git submodule update --init`
4. CMakeを実行してコンパイル

Linuxでのビルドに必要な依存パッケージは `build-essential libmpv-dev libglvnd-dev` です。

### 対応プラットフォーム
現在はWindows向けのポータブル版のみ動作確認・配布しています。
Linux/macOS向けのビルドは本家のCMake構成上は可能なはずですが、このフォークでは検証・配布していません。

### 配布形式について
このフォークではインストーラーは提供せず、**ポータブル版（zip展開のみで実行可能な形式）のみ**を配布します。
`ofs-installer.iss`（Inno Setupスクリプト）はリポジトリ内に残していますが、現在は使用していません。

## ライセンス

本家と同じくGPLv3です。詳細は `LICENSE` を参照してください。
