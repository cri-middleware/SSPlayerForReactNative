---
title: API リファレンス — どこから見るか
description: 実際に使う 4 つ（SpriteStudioView、SpriteStudioScene と SpriteStudioSprite、SsPlayerProps、SsPlacement）と、プレイヤー自体、ボタン・ラベル・輪郭、事前の読み込み、診断、テクスチャで使う名前。
---

# どこから見るか

[生成リファレンス](https://cri-middleware.github.io/SSPlayerForReactNative/api/)には `react-native-spritestudio` のすべてが載っています。`react-native-spritestudio-ui` は [UI ボタン](./usage/ui.md) で説明しています。このページは、そのうちどれが必要かを、およそ必要になる順に示します。

## 実際に使う 4 つ

| | |
|---|---|
| [`SpriteStudioView`](https://cri-middleware.github.io/SSPlayerForReactNative/api/variables/SpriteStudioView) | アニメーション 1 つ、自前のキャンバスとフレームループ。既定の選択肢です。 |
| [`SpriteStudioScene`](https://cri-middleware.github.io/SSPlayerForReactNative/api/functions/SpriteStudioScene) + `SpriteStudioSprite` | 複数のアニメーション、キャンバス 1 枚とクロック 1 つ。 |
| [`SsPlayerProps`](https://cri-middleware.github.io/SSPlayerForReactNative/api/interfaces/SsPlayerProps) | *どのアニメーションをどう再生するか*と、合わせる箱（`fit`・`frame`・`frameScope`）のすべて。両コンポーネントで共有されるので、両者がずれることはありません。 |
| [`SpriteStudioViewProps`](https://cri-middleware.github.io/SSPlayerForReactNative/api/interfaces/SpriteStudioViewProps) | ビューの props。`SsPlayerProps` に、*どこに描画するか*（`align`・`offset`・`scale`・`flipX`・`flipY`・`style`）と `<View>` 自身のものを足したもの。 |

## プレイヤー自体が必要になったら

`SpriteStudioPlayer` は描画バックエンドを持たないトランスポートです。ref
（`ref.current.player`）から到達して、シーク、アニメーションの切り替え、コンテンツボックスの読み取りを命令的に行えます。

prop を持たない、命令的にしか呼べない操作もここにあります。ランタイムのテクスチャ差し替えはその 1 つです。`setCellmapTexture(name, image)` はセルマップが描画に使うアトラスを差し替え（`null` でパック本来のものへ復元）、`getCellmapTexture(name)` は差し替え値を読み出し、
`getReplaceableTextureNames()` は渡せる名前を列挙します。[テクスチャ](./usage/textures.md#from-code-at-runtime)を参照してください。

## ボタン・ラベル・輪郭 {#buttons-labels-and-outlines}

`react-native-spritestudio-ui` の `SpriteStudioButton` は、状態ごとにラベルの区間を再生するボタンにビューを変えます（[UI ボタン](./usage/ui.md)）。コンポーネントを使わない状態の規則は、同じパッケージの `SsUiStateDriver` です。これらは、どのアプリからも使えるプレイヤーの呼び出しの上に作られています。ラベルで区間を指定する `getLabelTable(animation?)` と `setAnimationSectionByLabel(startLabel, endLabel)`、パーツが描かれた位置を読む `getPartQuad(part)` と `hitTestPart(x, y, parts?)` です（[パーツの輪郭と当たり判定](./usage/parts.md#part-outline)）。

## 事前に読み込む

`await ssPreload(source)` は使い捨てのプレイヤーを読み込むことで（Promise を返します）リソースとアトラスのキャッシュを温めるので、温まったキャッシュに対してマウントされたビューは最初のフレームから描画されます。
`ssUnload(source)` はそれを返却し、`ssClearCaches()` はすべてを破棄します。

## 診断

- `await ssCheckForLeaks(source)` — N 回ロードと破棄を行い、ネイティブハンドルのカウントが戻ったかを報告します。自分のアプリの中で実行できるリーク検査です。
- `SsRuntimeModule.liveHandles` — カウントそのもの。
- `player.lastTextureReport` — 直近のロードで解決できなかったもの。テクスチャが欠けても例外にはならず、バッチがスキップされるため、症状は「あるパーツが単に存在しない」ことになります。開発ビルドは警告を出しますが、リリースビルドは出さないので、これを読んでください。

## テクスチャ

`SsTextureRegistry` は、セルマップ名のハッシュを、そのバッチが描画に使うペイントへ対応づけます。パックは自身のものを読み込み、コンポーネントはこれを渡さずにプレイヤーを作るので、普段触ることはありません。自分で作る `SpriteStudioPlayer` には、オプションで渡して他のプレイヤーとアトラスを共有させられます。実行時にテクスチャを差し替えるには、上の `setCellmapTexture` を使ってください。
