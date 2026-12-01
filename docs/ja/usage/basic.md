---
title: 基本的な再生
description: SpriteStudioView の prop、source に指定できるもの、そして描画位置の決め方。
---

# 基本的な再生

```tsx
<SpriteStudioView
  source="ss/Ringo/Ringo.ssab"
  animation="wait1"
  fit="contain"
  style={{ width: '100%' }}
/>
```

`<SpriteStudioView>` は、たまたま Skia のキャンバスとフレームループを内包しているだけの、ごく普通の React Native ビューです。他のビューと同じように配置し、サイズを決め、クリップし、アニメーションさせられます。`testID`・アクセシビリティ系の prop・`pointerEvents`・`onLayout` は `<View>` と同じようにビューへ届きます。**複数**のアニメーションを同時に扱うなら[シーン](./scene.md)を使ってください — ビュー 20 個はキャンバス 20 枚とクロック
20 個です。

## `source` に指定できるもの

| 形式 | 例 |
|---|---|
| config plugin が同梱するフォルダ内のパス（そのフォルダ名から始める） | `"ss/Ringo/Ringo.ssab"` |
| ファイルシステムのパス、`file://` URI | ダウンロード、展開済みバンドル |
| `http(s)` URL | 開発サーバー、CDN |

パックが指すファイル — テクスチャ、Instance パーツが参照する外部パック — の解決はいずれの形式でも同じです。`require()` したモジュールは source としては**使えません**。[アセットの準備](../setup/assets.md)を参照してください。

::: tip リモートの `.ssab` は信頼できない入力です
バッファはネイティブランタイムに渡る前に検証されるので、途中で切れたダウンロードはパースされずに拒否されます。検証*されない*のは参照グラフの方です —
[制約と適用範囲](../limitations.md#untrusted-packs)を参照してください。
:::

## 再生の制御

`playing`・`speed`・`loop` は宣言的な prop です。`loop={0}` は無限、`loop={1}` は 1 回だけ再生します。命令的に操作する場合は、ref からプレイヤーに到達します。

```tsx
import { useRef } from 'react'
import { SpriteStudioView, type SpriteStudioViewRef } from 'react-native-spritestudio'

const ref = useRef<SpriteStudioViewRef>(null)

<SpriteStudioView ref={ref} source={SsAssets['Ringo/Ringo']} />

// あとで、パックの読み込みが終わってから（ハンドラの中や onLoad から）:
ref.current?.player?.setAnimation('walk')
ref.current?.player?.play() // setAnimation は選ぶだけ。開始は play()
```

再生状態を所有しているのはプレイヤーで、その上の層はそれを複製しません — prop は素通しです。シークや再生方向、ピンポン再生、そして直感に反する挙動については[再生の制御](./transport.md)が扱います。

## サイズ {#size}

サイズを指定しなければ、ビューはボックスの大きさになります — 作者のキャンバスを 1 単位 1 ポイントで。バンドルした画像を表示する `<Image>` と同じです。`width` と `height` の片方だけを指定すると、もう片方はボックスの縦横比で決まります。両方、または `flex` を指定したときは style だけで決まります。

`SsAssets` は `npx react-native-spritestudio assets` が生成する型付きマニフェストで、各値がそうしたパスです（[クイックスタート](../setup/quickstart.md)）。

```tsx
<SpriteStudioView source={SsAssets['Ringo/Ringo']} />                          // 800×600
<SpriteStudioView source={SsAssets['Ringo/Ringo']} style={{ width: '100%' }} /> // 全幅、4:3
```

ボックスはパックのロードが終わるまで分かりません。それまでサイズ未指定のビューは高さ 0 で、中の `placeholder` も見えません。プレースホルダーを見せたいならビューにサイズを与えてください。

## 配置

素材は自身の単位系で**コンテンツボックス**を持ち、配置はそのボックスがビューのどこに収まるかを決めます。

| prop | 既定値 | 意味 |
|---|---|---|
| `fit` | `'contain'` | ボックスの拡縮方法：`contain`・`cover`・`none`。`<Image resizeMode>` と同じ語彙です。`none` はフィットなしで、スケール 1・原点はビューの中心になり、`align`・`frame`・`frameScope` は効きません。配置は `offset` と `scale` で行います。 |
| `align` | `'center'` | ボックスのどの点をビューの対応する点に合わせるか。 |
| `offset` | — | `fit`/`align` が決めた位置からのピクセル数。`fit="none"` ではビュー中心からの計測になります。 |
| `scale` | `1` | fit によるスケールに**上乗せ**する倍率。 |
| `flipX` / `flipY` | `false` | 反転。 |

`align` は `center`・`top`・`bottom`・`left`・`right`・`top-left`・`top-right`・`bottom-left`・`bottom-right` を取ります。

### ボックスをどこから取るか

何も渡さなければ、ボックスは**ビューがロード時に始めたアニメーションの作者のキャンバス**です。キャンバスの大きさを、ピボットで原点に対して置いたものです。コストは掛からず、アニメーションを切り替えても動きません — 1 つのパックの中でもキャンバスは違い（`Ringo` はほかが幅 800 で、`dead` は 1300）、それに追従するとキャラクターが倒れながら縮んでしまうためです。`source` を変えると取り直します。作者が構図を決めた枠であって、絵の描かれる範囲そのものではないので、絵がキャンバスからはみ出すパックはビューからもはみ出します。

| prop | 意味 |
|---|---|
| `frame` | ボックスを自分で与えます。`{ x, y, width, height }` で、プレイヤーローカル単位・Y 下向き、`x`/`y` は左上隅です。`frameScope` より優先されます。 |
| `frameScope` | 代わりにボックスを計測します。`'animation'` は再生中のものを走査し、`'pack'` はファイル内の全アニメーションの和を取ります。省略すると計測しません。 |
| `measureFrames` | 走査の上限。既定は `0` で、作成時の 1 サイクル分です。 |

計測はタダではありません。アニメーションを走査し、1 フレームずつベイクします。キャンバスに収まっていない絵のためのものです — example アプリの `overall/Shape`（幅 320）は `x[-248, 132]` に描かれます。`frameScope: 'pack'` はアニメーションごとの走査コストがかかり、描画も小さくなります。`Ringo` の `attack1` は 383×527（プレイヤーローカル単位）ですが、パック全体の和は約 1030×878 です。`dead` アニメーションがキャラクターを画面のほとんど右まで滑らせるためです。

## 最初のフレーム

パックがロードされ、**かつ少なくとも 1 つのテクスチャが登録される**まで、描画できるものはありません。すべてのバッチがスキップされるので、そこで空白の矩形を見せるのは誠実ではありません。

```tsx
<SpriteStudioView source={SsAssets['Ringo/Ringo']} placeholder={<ActivityIndicator />} />
```

`onLoad` はパックの準備ができたときに発火し、プレイヤーを渡します。`getAnimationNames()` は ref なしでそこで読めます。`onError` は準備できなかったときに発火し、渡していなければエラーは `console.error` に出ます。この待ち時間を気にならない程度まで短くする方法が
[`ssPreload`](./textures.md#preloading) です。
