---
title: イベントとユーザーデータ
description: アーティストがタイムラインに置いたキーを受け取る onUserData・onSignal・onAudio。ユーザーデータの中身、シグナルの引数、アプリが再生するオーディオ、開始・ループ・終了・切り替えのコールバック。
---

# イベントとユーザーデータ

タイムライン上に作成されたキーはコールバックとして届きます。足音や当たりフレームは、横で維持しているタイマーではなくアニメーション自身から発生します。

```tsx
const SOURCE = SsAssets['overall/UserData']

<SpriteStudioView
  source={SOURCE}
  onUserData={(e) => console.log(e.partName, e.frameNo, e.integer)}
  onAudio={(e) => playAudioEvent(SOURCE, e)}
  onSignal={(e) => console.log(e.commandId, e.params)}
/>
```

このサンプルが再生する `overall/UserData` は、このリポジトリの example アプリのパックで、3 種類のキーをすべて持っています。Ringo にはキーが無いので、そのハンドラは呼ばれません。`playAudioEvent` は example の関数で、[下](#audio-is-reported-not-played)で説明します。パッケージからは export されていません。

3 つとも `partIndex`・`partName`・`frameNo` を持ちます。`frameNo` は**キーが置かれているフレームであって、それに気づいたフレームではありません**。ユーザーデータのキーは
4 つの省略可能なスロットを持ち、それぞれに `has…` フラグが付きます — `integer`、
`pointX`/`pointY`、`rect`、`text` です。まずフラグを読んでください。フラグが false のときの値は「作成された 0」ではなく、単にゼロ相当の何かです。

シグナルの `params` は `{ id, type, boolValue, intValue, floatValue, textValue }` のリストです。値が入っているフィールドは `type`（`SsSignalParamType`：`bool`・`index`・`integer`・`floating`・`text`・`none`）で決まり、`index` と `integer` はどちらも `intValue` に入ります。

どのイベントも `source` も持ちます。発火したアニメーションを指す数値で、`source` プロップの `.ssab` ではありません。[モーションブレンディング](./motion-blending.md#events)では複数のアニメーションを同時に再生でき、その 1 本 1 本がプレイヤーのトラックの上の*ソース*です。使わなければ常に再生中の 1 本で、`frameNo` は発火したアニメーションのフレームです。トラック 0 をクロスフェードすると、フェードを始めた時点から入ってくる側のキーが発火し、出ていく側は止まります。

ハンドラが受け取るのは、設置されている間に再生ヘッドが通ったキーです。あとからハンドラを渡しても、それ以前のキーは再送されません。インラインのアロー関数を渡しても問題ありません — ロードをやり直したりはしません。

## オーディオは通知されるだけで、再生はされません {#audio-is-reported-not-played}

`onAudio` は*何を*・何回・どのファイルを再生すべきかを伝えます。再生はしません。
React Native には標準のオーディオ API がなく、パッケージ側でライブラリを 1 つ選んでしまうと、音を一切使わないプロジェクトにまでそれを背負わせることになります。

**Embedded** パックでは、イベントの `embedded` が `true` になり、`filePath` はディスク上に無いファイルを指します。このパッケージは埋め込まれた音声データを公開しないので、音声を含むパックは **Reference** パックとして配ってください（[Reference パックと Embedded パック](../setup/assets.md#reference-and-embedded-packs)）。

参照実装はリポジトリの [`example/src/player/audio.ts`](https://github.com/cri-middleware/SSPlayerForReactNative/blob/HEAD/example/src/player/audio.ts) です（`playAudioEvent(baseUri, event)` は `.ssab` 自身の URI を取ります。音声の `filePath` がそれからの相対パスだからです）。自分で書く人が必ずぶつかる 3 点を解決しています — `asset` スキームのファイルにはオーディオライブラリが開けるパスが無いこと、`loopNum` は多くの API がブール値を取るところで*回数*であること、そして iOS は `expo-audio` の `setAudioModeAsync({ playsInSilentMode: true })` が無いとサイレントスイッチで無音になることです。

**seek の移動先は鳴らさない。** `seek` すると、プレイヤーが次に回す更新が、移動先のフレームのキーを報告します。オーディオだけでなく、ユーザーデータとシグナルもです。再生中ならすぐ、一時停止中の seek なら `resume()` の後の最初の tick です。再生ヘッドはそのキーを通過していないので、seek で鳴らしたくなければ、seek の後の最初の更新が報告するキーのうち、`frameNo` が移動先のフレームのものを飛ばしてください。`play()` の直後の開始フレームの音は鳴らすものです。

## 開始フレームのイベントは、動き出してから届きます {#start-frame-events}

`play()` の直後に `pause()` すると、開始フレームを表示したまま待機します。この間、そのフレームのイベントは届きません。`resume()` の後の最初の tick で 1 回だけ届きます。`play()` の直後に `stop()` した場合は届かず、次の `play()` がその開始フレームのイベントを届けます。指定したフレームで待機させたいときは、そのフレームを `play(startFrame)` に渡してから `pause()` してください。`seek` は、`resume()` の後の最初の tick で着地したフレームのイベントを届けるので、待機には向きません。`onAnimationStarted` は、止めるかどうかにかかわらず `play()` で発火します。

## ライフサイクル

`onAnimationStarted`・`onAnimationChanged`・`onAnimationLooped`・`onAnimationFinished` はいずれもアニメーション名を運びます。1 つのプレイヤーは、その上に載るアニメーションより長生きするからです。

それぞれの発火のしかたは次のとおりです。

- **Started** は再生が先頭から始まるときに発火します。`playing` がオンのままパックを読み込み終えたとき、`play()` のとき、まだ一度も再生していないビューで `playing` が true になったときです。一時停止のあとで `playing` が true に戻ったときは再開なので、発火しません。
- **Changed** は別のアニメーションに替わったときに発火し、パックの読み込み時に最初のアニメーションについても 1 回発火します。設定済みのものを選び直しても何も起きず、`play()` でのやり直しは start として報告されます。
- **Finished** は、有限の `loop` の最後のループを再生し終えたときに 1 回発火します。既定の `loop={0}` は無限なので発火しません。その後プレイヤーは最後のフレームで止まり、`isPlaying` は false になります。
- **Looped** は最後以外の各ループの終わりで発火し、最後は Finished になります。`loop={3}` なら looped・looped・finished の順です。

::: warning ハンドラ内の例外はクロックを止めます
ユーザーデータ・オーディオ・シグナル・ループ・終了のハンドラは `advance()` の中で配送され、それはフレームループの中で走ります。つまりそれらのハンドラからの throw はアニメーションを止めます — シーンの中であれば、そのすべてのスプライトを止めます。これは意図的です。その例外はあなたのものであり、ここで握りつぶされるのではなく、ビュー（またはシーン）の `onError` プロップへ、無ければ `console.error` へ届きます。クロックは、ビューがマウントし直されるか、サイズが変わるか、新しいプレイヤーを得るまで止まったままです。シーンでは、`paused` やスプライトの構成が変わったときにも動き出します。`onAnimationStarted` と `onAnimationChanged` は代わりに `play()`・`setAnimation()`・`crossfade()` の中で配送されるので、そこでの throw は呼び出し元に届き、クロックは止まりません。
:::
