# 242: 名目姿勢増分と既存FのA/Bを事前積分へ共用
2026-12-31 JST / 開始main b0779ef07238227f6d248df61d5ce219aa308be4

## 問いとソース監査
#232/#238/#241の事前積分維持費を削減する。README/AGENTS/PROJECT_POLICY/TINY_NN、全研究索引、#070/#071/#073/#074/#075/#105/#156/#232/#238/#241、実atomic・transition・physical noise・gyro history、#236試験を確認。現行 cloneNominalCandidate は多項式で増分Dを計算済み（局所c,a,b,d）、cloneTransitionはFの[A B]を生成済み。clonePhysicalNoiseは別計算。D=Exp(phi), A=D^T, B=-dt Jr(phi) は#232のprefix更新そのもの。新しい指数・Jrを計算する代わりに、同じowner、同じ区間/補正rate/固定基準biasであれば qprefix'=normalize(qprefix*D), J'=A J+B を実行できる。Dは名目qの積の直前に取り出し、q前後の差から復元しない。FのAは近似数値でありDの回転行列とbit一致するとは限らないため誤差を評価。共分散F/Q/Pは省略しない。本番変更なし。

## V8 合成モデル
tests/gyro_shared_increment_model.js。seed242、各400 block、200/1000Hz、K4/8/16、dt±20%。rate20は各軸±20rad/s、stressは回転量0〜0.99rad/stepの数値境界用（実IMUの測定範囲ではない）。FP32は各基本演算Math.fround、三角関数はdouble結果を丸める。現行atomic多項式/transitionの式をモデル化し、#236相当の個別Exp/Jrと比較。独立double参照はA/Jrの18項行列級数、qは三角関数。合成回転の誤差deg、JのFrobenius差s。合計44800 step、4800 block、全12条件で閾値検査PASS（q 0.001deg、J 1e-5sの試験閾値、採用保証ではない）。Node CLI/C++実行は未実施。実機精度ではない。
|Hz|K|mode|steps|max q shared deg|max q separate deg|max J shared s|max J separate s|
|---:|---:|---|---:|---:|---:|---:|---:|
|200|4|rate20|1600|4.4544e-6|4.2349e-6|7.1109e-9|4.0439e-9|
|200|4|stress|1600|2.0082e-5|1.8422e-5|4.9272e-9|9.1261e-9|
|200|8|rate20|3200|8.7787e-6|6.9345e-6|1.3129e-8|1.1694e-8|
|200|8|stress|3200|2.7538e-5|3.3988e-5|1.1656e-8|1.7269e-8|
|200|16|rate20|6400|1.2051e-5|1.2596e-5|3.9869e-8|2.8044e-8|
|200|16|stress|6400|3.6155e-5|4.2363e-5|3.1522e-8|4.3864e-8|
|1000|4|rate20|1600|5.9301e-7|6.3179e-7|9.9589e-10|8.2603e-10|
|1000|4|stress|1600|1.5686e-5|1.6737e-5|8.4588e-10|1.2907e-9|
|1000|8|rate20|3200|1.5022e-6|1.2145e-6|2.5184e-9|1.9230e-9|
|1000|8|stress|3200|2.7180e-5|2.8727e-5|2.3003e-9|3.8267e-9|
|1000|16|rate20|6400|3.0832e-6|3.1139e-6|7.3990e-9|5.9339e-9|
|1000|16|stress|6400|4.1363e-5|4.1073e-5|6.0679e-9|9.0335e-9|

全条件最大: shared q=0.00004136304111044598 deg、separate q=0.00004236296203964564 deg、shared J=3.9868660024173144e-8 s、separate J=4.386425783314683e-8 s、shared A単要素最大差=1.142495503758667e-7、B=1.7138181277235286e-9s。丸め/FMA/コンパイラ/libm差、長時間・部分端点・bias変更後の一次近似全体は未検証。

## 再利用の成立条件（重要）
cacheの固定biasとownerのbiasが一致する間だけそのまま共用。重力・視覚更新でbiasが変われば、固定基準を維持する場合は再計算が必要。epoch、校正revision、基準bias、区間始終端、補間規則、左端温度補正、断絶/品質を一致させ、事前積分の生成とowner確定を同一契約に束縛する。失敗した伝播でcacheを進めない。途中の撮影境界分割により全区間Expと2区間Expが異なるため無条件に流用しない。数値反例（raw端点(20,0,0)→(0,20,0)rad/s、midpoint対右端保持、midpoint対半区間分割、固定bias差0.5rad/s）は [{"hz":200,"endpointDeg":4.050579358601923,"splitDeg":0.03580582148997844,"biasDeg":0.14322452965270058},{"hz":1000,"endpointDeg":0.8102779321633976,"splitDeg":0.001432388022179116,"biasDeg":0.02864777039086068}]。既存#105/#156の契約と整合。実ownerでの一致率は未測定。計算途中Dの取り出しとP確定後のcache commitの順序、cache不成立時に名目/Pを巻き戻さない設計を次に検証。

## 資源（理論）
同一区間の共用が成立すると追加のExpとJr生成を省ける。A J+B は3x3行列積27 MAC+9加算（Fから直接参照、行列コピー不要）。qprefixの積・正規化は別、局所D16B、J staging36B候補、既存prefix/blockの永続payload変更0B、画像追加0B。stack/ABI未測定。#232の例（10Hz視覚、15→3指数、1000cycle/指数仮定）では追加維持費上限200Hz 600、1kHz 120cycle/tick、query追加費なしと仮定。回転/J共用でも積/正規化、ID/品質、commit費が残る。別計算を回避できる割合をh、別計算の追加費をCmiss、共用時維持費をCshare、query節約をS cycles/sとすれば fIMU*(Cshare+(1-h)*Cmiss)<S が採用条件。仮にCshare=100、Cmiss=500、S=120000、1kHzでは h>96%、200Hzではh>0%（等号は損益ゼロ）。純粋な仮定でESP32実測でない。視覚10Hzだけでなく#128公開専用replayの実query頻度も測る。bias更新頻度・cache hit率が未測定のため採用未確定。

## 一次資料
- https://arxiv.org/abs/1512.02363 (Forster et al. 右摂動の回転事前積分・bias補正)
- https://arxiv.org/abs/1711.02508 (Solà, quaternion/error-state規約)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (2026-12-31確認、240MHz dual-core、最大30fps、8MB PSRAM)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b0779ef07238227f6d248df61d5ce219aa308be4/include/clone_atomic_propagation.hpp (blob 3bb552c2ab0adde7c84cdbe80861f9d1aa37fe26)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b0779ef07238227f6d248df61d5ce219aa308be4/include/clone_block_propagation.hpp (blob e2b5dad85a6fd6177472cdb54abe0b1254498877)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b0779ef07238227f6d248df61d5ce219aa308be4/include/clone_physical_noise.hpp (blob e1387be8c55aaa52965a8f0634495f6f805ed977)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b0779ef07238227f6d248df61d5ce219aa308be4/include/clone_gyro_history.hpp
外部コードコピーなし。前回#241 push CI照会0件（不明）。今回CI/実C++/ESP32/RTOS/実機未検証。

## 次
既存atomicのD/F取り出しとcache stagingをC++で試験し、実history（温度含む）で区間一致・bias更新時のhit率、失敗時不変を確認。実cycle/WCET、共分散の時間block合成、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。基本方針を変更しない。
