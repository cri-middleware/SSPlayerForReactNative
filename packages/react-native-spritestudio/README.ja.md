[**English**](./README.md) | [**日本語**](./README.ja.md)

# react-native-spritestudio

**アーティストが作った 2D アニメーションを React Native アプリへ — コンポーネント 1 つ、アニメーションのコードなし、動画ファイルなし。**

**[SpriteStudio](https://www.webtech.co.jp/spritestudio/)** のアニメーション（`.ssab`）を React Native の New Architecture 上で再生します。描画は [React Native Skia](https://shopify.github.io/react-native-skia/) によるネイティブ描画で、タイムラインとジオメトリは [Nitro Modules](https://nitro.margelo.com/)（JSI）越しの Rust コアが担います。SpriteStudio は、手持ちのイラストにボーン・メッシュ・エフェクトを付けて動かす 2D アニメーションツールです。

- 📖 **[ドキュメント](https://cri-middleware.github.io/SSPlayerForReactNative/ja/)** — セットアップ、使い方、生成された API リファレンス。このバージョンのセットアップと使い方のページ（英語の Markdown）がパッケージの `docs/` にあり、オフラインで読めます（入口は `docs/README.md`。型とそのコメントは `lib/typescript/` にあります）。同じページは Agent Skill として `skills/react-native-spritestudio/` にもあり、パッケージマネージャーでコーディングエージェントの skills ディレクトリにリンクする方法は [アシスタントに渡すドキュメント](https://cri-middleware.github.io/SpriteStudio-Docs/ja/ai/docs/#-agent-skill-として) にあります
- 📦 **[リポジトリ](https://github.com/cri-middleware/SSPlayerForReactNative)** — 詳細版 README、ロードマップ、サンプルアプリ
- 🌐 **[SpriteStudio Docs（ポータル）](https://cri-middleware.github.io/SpriteStudio-Docs/ja/)** — SDK と各公式プレイヤーの総合案内

<p align="center">
  <img src="https://raw.githubusercontent.com/cri-middleware/SSPlayerForReactNative/HEAD/docs/public/ios-and-android.webp" width="562" alt="iOS と Android で SpriteStudio のアニメーションを再生する SpriteStudio Player for React Native">
</p>

## インストール

```bash
npx expo install react-native-spritestudio react-native-skia react-native-nitro-modules react-native-reanimated react-native-worklets expo-build-properties
```

**Expo Go では動きません** — ネイティブコードを含むため、下でパックを置いたあとに prebuild（CNG）が必要です。`expo-build-properties` は Android 用で、Android の `minSdkVersion` は 26 にする必要があります。

## パックを配置する

`.ssab` はテクスチャや外部パックを**自身からの相対パス**で参照します。つまり**パックはファイルではなくディレクトリ**であり、Metro が運ぶのは依存グラフであってディレクトリではありません。そのためパックのディレクトリは、Expo config plugin を通じてネイティブのアプリアセットとして同梱します。コンバータが書き出したフォルダを `assets/ss/` に置き、プラグインにそこを指定して、Android の `minSdkVersion` を設定します。

```
my-app/
├── app.json
├── App.tsx               ← source="ss/Ringo/Ringo.ssab"
└── assets/
    └── ss/               ← アプリに ss/ として入る
        └── Ringo/        ← コンバータが書き出したフォルダ
            ├── Ringo.ssab
            ├── Ringo.png
            └── …
```

```json
{
  "expo": {
    "plugins": [
      ["expo-build-properties", { "android": { "minSdkVersion": 26 } }],
      ["react-native-spritestudio", { "assets": ["./assets/ss"] }]
    ]
  }
}
```

そのうえでビルドします。`npx expo prebuild` の後に `npx expo run:ios` / `run:android` を実行してください。

`.sspj` → `.ssab` の変換は手元のマシンで、ブラウザ上の [ssconverter-web](https://cri-middleware.github.io/SSPlayerForWeb/ssconverter/)、デスクトップ版 [SSConverterGUI](https://github.com/cri-middleware/SSConverterGUI)、または [SpriteStudio-SDK の Releases](https://github.com/cri-middleware/SpriteStudio-SDK/releases) の `ssconverter-cli` で行います。コンバータは同梱していません。SpriteStudio のデータが手元に無くても、[公式のサンプルデータ](https://www.webtech.co.jp/help/ja/spritestudio7/download/sample/)がそのまま使えます。キャラクターなら [Ringo](https://www.webtech.co.jp/help/ja/spritestudio7/download/sample/#ringo) が手頃です。自分のアニメーションを作るには SpriteStudio 本体を使います（[製品サイト](https://www.webtech.co.jp/spritestudio/)）。

## 再生する

```tsx
import { SpriteStudioView } from 'react-native-spritestudio'

export function Character() {
  return (
    <SpriteStudioView
      source="ss/Ringo/Ringo.ssab"
      animation="wait1"
      fit="contain"
      style={{ width: '100%' }}
    />
  )
}
```

統合はこれで全部です。テクスチャは付いてきますし、再生はロード時に始まり、既定では無限にループします。

複数のアニメーションを同時に扱うなら、`<SpriteStudioScene>` + `<SpriteStudioSprite>` が**キャンバス 1 枚とクロック 1 つ**でキャスト全体を描画します。タイムラインに置かれたキーは `onUserData` / `onAudio` / `onSignal` コールバックとして届き、`parts` prop はパーツの色変え・非表示・差し替えを宣言的に行います。`transitionMs` を指定すると `animation` の変更がクロスフェードになり、プレイヤーはトラックでアニメーションを重ねられます — ドキュメントの[モーションブレンディング](https://cri-middleware.github.io/SSPlayerForReactNative/ja/usage/motion-blending)を参照してください。

## 要件

| | |
|---|---|
| React Native | **New Architecture 専用** |
| Peer deps | `react-native`, `react`, `react-native-skia`, `react-native-nitro-modules`, `react-native-reanimated` — および `react-native-worklets`（Reanimated が自身の peer として要求する版）。範囲はこのパッケージの `peerDependencies` にあります |
| iOS | 15.1+ |
| Android | API 26+、Vulkan |
| Expo | SDK 58、`expo prebuild` でビルド — パックは Expo config plugin で同梱します |
| SpriteStudio | 7.6 以上で作成したプロジェクト |

React Native Skia は `react-native-skia` の 3 です。Skia Graphite で描画し、Android の下限もこれで決まります。`@shopify/react-native-skia`（v2）は代わりにならず、同時にも入れられません。**peer 依存は 1 つずつに保ちます**（`npm ls react-native-skia` で確認し、モノレポでは peer をルートで固定します）。

Windows・tvOS・visionOS は対象外です。**このパッケージは web ではアニメーションを再生しません**。web 上の SpriteStudio には [SpriteStudio Player for Web](https://github.com/cri-middleware/SSPlayerForWeb) を使ってください。ここに含まれるのは web 用の*スタブ*で、native に**加えて** web も対象とするアプリが web バンドルをビルドできるようにするためのものです。

## ライセンス

BSD-3-Clause — [LICENSE.md](./LICENSE.md)（参考訳: [LICENSE.ja.md](./LICENSE.ja.md)）を参照してください。

また、FlatBuffers と `libssruntime` を公開するアプリにコンパイルして組み込むため、*あなたの*バイナリに義務が生じます。謝辞に何を含めるべきかは [THIRD_PARTY_NOTICES.md](https://github.com/cri-middleware/SSPlayerForReactNative/blob/HEAD/THIRD_PARTY_NOTICES.md) を参照してください。
