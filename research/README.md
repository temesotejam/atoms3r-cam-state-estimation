# 調査進捗

- [001 ハードウェア原典確認・画像取得予算](001_hardware_camera_budget.md): 公式仕様確認、画像帯域と同期誤差の理論計算。実機未検証。

- [002 GC0308ネイティブ輝度出力と共有カメラ設計](002_gc0308_native_grayscale.md): 固定コミットのソース監査、Y8対応、DMA経路、視野・時刻・帯域の比較。実機未検証。

- [003 BMI270のODR・FIFO・共通時計](003_bmi270_odr_fifo_timing.md): 公式仕様・固定M5Unifiedソース、400kHz I2C占有率、非対称ODR、タイムスタンプ復元。実機未検証。

- [004 計測環境と期限超過](004_benchmark_environment_and_deadlines.md): Arduino設定監査、CPU余力/期限測定設計、ホスト思考実験4ケース通過。実機・ビルド未検証。

- [005 ESP32-S3 SIMD・画像パッチ距離とINT8演算](005_simd_patch_metrics.md): ESP-DSP/ESP-NN固定ソース監査、探索量・RAM予算、SSD整数恒等式のホスト検証500組と極値・順位反例。実機SIMD未検証。

- [006 arduino-nano-lm原典とKVキャッシュ](006_nano_lm_source_and_cache.md): 固定コミット監査、13,600パラメータ・28,096 MAC確認、実重みの位置移動K/V差をホスト検証。実機未検証。

- [007 非対称周期IMU姿勢推定基準](007_multirate_imu_baseline.md): 比例型相補フィルタのホスト思考実験、400/200Hz補正、ノルムゲート反例、欠測処理と計測設計。実機未検証。

- [008 C++ IMU基準と初期計測ファーム](008_cpp_imu_baseline.md): C++11移植、実g++回帰通過、ホストsizeof 56B、依存候補をSHA固定、診断ファーム作成。ESP32ビルド・実機未検証。

- [009 ホスト回帰とESP32ビルドCI基盤](009_firmware_ci.md): 独立2ジョブ、PlatformIO Core・Actions固定、診断バイナリ保存、ターゲット実行結果待ち。実機未検証。

- [010 初回ESP32ビルドと非同期マスク監査](010_ci_result_and_imu_masks.md): CI両ジョブ成功、静的サイズ、固定版ソース監査、同時マスク制約の位相モデル。実機未検証。

- [011 非同期IMUと静止初期化のホスト基準](011_async_imu_reference.md): 独立受理、10位相・重力初期化・バイアス・欠測回帰PASS、PC sizeof 104B。診断mainへの統合・実機未検証。

- [012 非同期診断統合と明示静止初期化](012_async_diagnostic_integration.md): 旧方式/非同期切替、2秒の静止校正、10位相・棄却・一定回転反例のCIホスト回帰PASS。ESP32統合ビルド成功（静的RAM 22,328B）、実機未検証。

- [013 観測鮮度・周期診断](013_observation_freshness.md): 独立した観測/受理時刻、100Hz位相固定の出力候補、欠落・最大間隔・ログ時間計測。CI結果・実機未確認。

- [014 共有カメラの有界スナップショットプール](014_shared_camera_snapshot_pool.md): 013 CI両ジョブ成功（RAM 22,512B）、固定ドライバ監査、2利用者の3/4スロット反例とホスト所有権モデル。実機・並行処理未検証。

- [015 旧Arduinoカメラ監査と単独診断](015_camera_diagnostic.md): 2.0.16 SDK設定/API確認、Y8/YUV422の独立取得・コピー・メモリ診断、CI追加。ビルド結果・実機・共有プールC++未確認。

- [016 共有プールC++基準とI2C分離](016_shared_camera_pool_cpp.md): 015 CI全4ジョブ成功、固定容量チケット/リース実装と回帰追加、バス分離の原典監査。新規CI・実機・並行処理未確認。

- [017 SCCB既定ポートの競合と明示借用診断](017_sccb_port_selection.md): 016 CI全4ジョブ成功、ホスト184B・10万操作PASS。固定SDKのI2C1既定値を発見、I2C0明示借用の別環境を追加。新CI・実機未確認。

- [018 ロック付きPSRAM共有プール診断](018_locked_psram_pool.md): 017 CI全5ジョブ成功、共通ロック・コピー/読み取りコールバックの分離、ホスト並行回帰とPSRAM診断追加。新CI・実機未確認。

- [019 カメラ・IMU独立タスク診断](019_independent_camera_imu_tasks.md): 018 CI全6ジョブ成功、ホスト240B・300/300・2000並行公開PASS。core0カメラ/core1 IMUの新規combined環境、スタック/ログ時間診断。新CI・実機・CPU余力未確認。

- [020 有界非同期診断ログとCPU余力計測の制約](020_bounded_diagnostic_logging.md): 019 CI全7ジョブ成功、固定HWCDCのTX待ち・runtime stats無効を確認、比較envと固定キュー、ホスト整形試験PASS。新CI・実機未確認。

- [021 疎な整数SADと予測中心探索](021_sparse_sad_reference.md): 020 CI全8ジョブ成功、8×8パッチ追跡C++11基準、49合成平行移動と棄却試験・ASan/UBSan通過。新CI・実画像・IMU予測統合・実機未確認。

- [022 回転予測の幾何学と同期・並進残差](022_rotation_prediction_geometry.md): 021 CI全8ジョブ成功、16点のピンホール投影・時刻ずれ・並進・パッチ変形の再現実験、r2→r4の比較予算。実追跡・C++統合・実機未検証。

- [023 C++3D射影と時刻付き姿勢履歴](023_rotation_prediction_cpp_history.md): 3380点の独立double参照・NLERP・リング履歴回帰とASan/UBSan PASS、固定容量C++11部品、CI追加。実機・同期・統合未検証。

- [024 連続姿勢履歴と実ジャイロ鮮度](024_continuous_pose_history.md): 023 CI全8ジョブ成功、状態時刻と受理/出力時刻の差を監査、15ms実gyro欠測反例・epochリングモデル10,240ペア照合PASS。C++統合・並行処理・実機未検証。

- [025 C++連続姿勢履歴と確定済みgyro区間](025_continuous_pose_history_cpp.md): C++11固定リング・同期付きペア取得・epoch公開ゲート、10,240ペア照合・20,000並行挿入・ASan/UBSan PASS（最小Quatヘッダのホスト検証）、CI追加。実機・統合未検証。

- [026 AsyncTiltと連続姿勢履歴の接続](026_async_pose_history_integration.md): 025 CI全8ジョブ成功、時刻付きsnapshot、同時刻イベント集約・ESPロック付き履歴producerの比較env、10位相10000pollとASan/UBSanホストPASS。新CI・カメラ側接続・実機未確認。

- [027 カメラ時刻と確定姿勢履歴の接続](027_camera_pose_pair_diagnostic.md): 026 CI全9ジョブ成功、時刻・順序・epoch・期限ゲートのC++ホスト回帰とASan/UBSan PASS、比較用カメラペア診断env追加。新CI・実機・同期校正未確認。

- [028 参照ハローと有界再探索・局所前後整合](028_patch_halo_budget.md): 027 CI全10ジョブ成功、16点/49ペアのホストJS思考実験、局所逆検査の棄却例と誤採用反例、フレーム予算とRAM試算。C++・実機未検証。

- [029 C++固定容量参照ハロー追跡](029_patch_halo_tracker_cpp.md): 028のJSと同一686/784採用・98予算棄却・52626候補をC++で再現、参照画像上書き・stride・境界・ASan/UBSan PASS、ホストbank2496B、CI追加。新CI・実画像・実機未確認。

- [030 参照世代と独立した画像ペア・結果期限](030_frame_reference_deadlines.md): 029 CI全10ジョブ成功、10/20/30Hz×6遅延のJSモデル3042 assertions PASS、参照commit/失敗・epoch・重複・公開期限を検証。C++・実画像・実機未検証。

- [031 C++参照世代・独立期限ゲート](031_frame_reference_gate_cpp.md): 10/20/30Hz×6遅延、6409 checks・ASan/UBSan PASS、PC gate144B、captureと観測の分離・期限ticket消費・CI追加。新CI・実bank/リース・実機未検証。

- [032 共有カメラ利用者間遅延とepoch公開境界](032_camera_consumer_schedule.md): 既存順次callbackの監査、300フレーム×8条件×2方式とepoch境界のホストJS試験75 assertions PASS。C++統合・独立task・実機未検証。

- [033 共有リースと単一参照bankのC++接続](033_shared_patch_consumer.md): 既存pool/history/gate/trackerを接続する診断部品とC++回帰・CI追加。新CI・実機・独立task・融合未確認。

- [034 独立patch consumer比較ファーム](034_independent_patch_task.md): 033 CI全10ジョブ成功、core0独立約10Hz・client0専有・client1軽量probe、未校正診断と時間/stack計測を追加。新CI・実機未確認。

- [035 空間分布付き疎な特徴選択](035_grid_feature_selection.md): 034 CI全11ジョブ成功、144候補/16勾配の固定予算モデル、6合成画像・1932 checks PASS、空セルと周期模様の反例、可変点数の統合要件。C++・実機未検証。

- [036 C++固定容量特徴選択と部分参照bank](036_grid_feature_selector_cpp.md): 14,400品質判定・実SAD2点追跡・部分保存失敗/空選択・ASan/UBSan PASS、ホスト66B、CI追加。consumer統合・新CI・実機未確認。

- [037 可変特徴点の共有カメラ比較ファーム](037_grid_patch_integration.md): 036 CI全11ジョブ成功、grid consumer/新比較env/選択時間・分布診断・統合回帰追加。新CI・実機未確認。

- [038 小角度回転残差と並進・動的物体の反例](038_robust_rotation_residual.md): 037 CI全12ジョブ成功、JS 8条件・8 checks PASS、2点コンセンサスの外れ値改善と純並進誤採用を確認。C++・融合・実機未検証。

- [039 並進nuisanceと回転情報の退化](039_translation_nuisance_observability.md): 非単位IMU予測・6変数LS・軸別量子化分散、400回×2条件のホスト試験と並進分離の代償。C++・実機未検証。

- [040 IMU事前分布と並進周辺化の残差ゲート](040_rotation_prior_gate.md): 5,000合成ケース・6 checks PASS、MAPと29自由度ゲートの比較、動的場面・過小事前の反例。C++・融合・実機未検証。

- [041 有界ロバストMAPと選択後ゲート](041_bounded_robust_prior.md): 6,000合成ケース・6 checks PASS、4点誤対応の回収と不均一奥行きでの誤採用反例、固定5 solve。C++・融合・実機未検証。

- [042 除外点を含む空間残差相関](042_spatial_residual_diagnostic.md): 7,500合成ケース・9,342 checks PASS、奥行き勾配の誤採用抑制と局所誤対応回収喪失の反例。姿勢補正への採用保留。C++・実機未検証。

- [043 並進方向への残差投影・逆奥行き勾配診断](043_translation_depth_projection.md): 8,500合成ケース・17,795 checks PASS、局所誤対応の回収改善と並進平行誤対応・前方並進の反例。姿勢補正への採用保留。C++・実機未検証。

- [044 画像ペア間の時間整合と持続見かけ回転の反例](044_temporal_rate_consistency.md): 25,600合成観測＋3,200同一入力反例、51,364 checks PASS、3値窓で一時的誤補正を抑制する代償と持続動的場面の非識別性を確認。補正ゲート採用保留。C++・実機未検証。

- [045 固定容量C++の6変数MAPと時刻付き事後共分散](045_rotation_map_cpp.md): 全点基準、2000件double照合・28,008 checks・ASan/UBSan PASS、ホスト入出力304/88B、CI追加。統合・実機・新CI未確認。

- [046 共有画像解放後のMAP診断接続](046_rotation_map_diagnostic_integration.md): 045 CI全12成功、未丸め予測コピー、独立MAP診断env、時刻・世代・残差・共分散ログ、統合回帰追加。新CI・実機未確認。

- [047 固定容量C++ロバストMAP](047_rotation_robust_map_cpp.md): 046 CI全13成功、点単位Huber3反復・選択mask・全点基準の再利用、独立JS線形fixtureとC++回帰追加。新CI・実機・統合未確認。

- [048 非線形射影のC++回帰と条件付きロバスト推定](048_rotation_map_nonlinear_cpp.md): 047 CI全13成功、6,000件・33,750 checks・ASan/UBSan PASS、条件付き推定のfit回数予算20.69%減と最悪増加・動的場面反例。採用保留、実機未検証。

- [049 常時ロバストMAP比較ファーム](049_robust_map_diagnostic_integration.md): 048 CI全13成功、独立robust env・選択maskとfit回数診断・既存全点比較維持。新CI・実機未確認。

- [050 公開棄却を含む全SAD探索量の診断](050_all_sad_work_accounting.md): 049 CI全14成功、publish前の全候補・再探索計数、既存host回帰拡張、比較env維持。新CI・実機未確認。

- [051 コア別固定需要・期限達成率プローブ](051_core_deadline_probe.md): 050 CI全14成功、100Hz固定整数負荷/skip計数・C++ホスト回帰PASS、2比較env追加。新CI・実機未確認。

- [052 1kHz通知駆動模擬制御の期限設計](052_control_probe_notification.md): 051 CI全16成功、1000slot×4条件とepoch境界のJSモデル14 checks PASS、通知まとめ・位相・期限曖昧性、資源試算。C++・実機未検証。

- [053 固定10秒・1kHz模擬制御probe C++](053_control_probe_cpp.md): 上流timer起点監査、論理release grid、100万合成周期・ASan/UBSan PASS、独立2比較envとCI追加。新CI・実機未確認。

- [054 手動開始の定常1kHz probeと共通時計窓](054_steady_control_probe_windows.md): 053 CI全18成功、手動比較env、ログ絶対窓、1000位相のJS count上下界2006 checks PASS。新CI・実機未確認。

- [055 独立client1画像走査負荷](055_independent_image_probe.md): 054 CI全20成功、固定Y8走査・独立10Hz比較env、lease/期限/帯域診断・host回帰追加。新CI・実機未確認。

- [056 並行処理ログ共通窓の比較解析](056_parallel_log_analysis.md): 055 CI全21成功、実ログ形式に基づくホスト解析器、1000位相・3013 checks PASS（JSランタイム）、欠落/矛盾棄却・差の上下界、CI追加。Node CLI・実ログ・実機未確認。

- [057 IMU事前の二重利用と相対回転の相関](057_relative_rotation_fusion_information.md): 056 CI全21成功、30万スカラー合成・42 checks PASS、弱観測時の過信と前後相関無視の反例、視覚尤度直接抽出とclone設計案。3D・C++・実機未検証。

- [058 事前なし3D視覚情報のQR圧縮とFP32退化](058_visual_information_qr.md): 1200合成幾何・2404 checks PASS、独立double比較、部分rankと並進退化拒否、Schurキャンセル反例。C++・実機未検証。

- [059 固定容量C++視覚QRと軸別数値回帰](059_visual_information_qr_cpp.md): 1200合成幾何・4805 checks・ASan/UBSan PASS、軸別情報/rhs比較、PC scratch/result 896/60 B、CI追加。対象ビルド・統合・実機未確認。

- [060 時刻付き視覚QRの比較診断接続](060_timed_visual_qr_diagnostic.md): 059 CI success確認、全点白色化・時刻epoch付き候補・独立診断env・100合成条件のC++回帰コード追加。新CI・実機未確認。

- [061 3D相対回転cloneヤコビアンと遅延反例](061_relative_clone_jacobian_delay.md): 060 CI全22成功、1000回転組・11010 checks PASS（JS倍精度）、左右誤差・gauge・遅延相関の設計と資源試算。C++・FP32・実機未検証。

- [062 視覚QR残差tailとinnovation gateの分離](062_visual_tail_innovation_gate.md): 18条件18万評価・180042 checks PASS（JS合成）、tail/NIS相補性とsplit/joint比較、資源試算。実QR・C++・FP32・実機未検証。

- [063 C++固定容量QR残差tail](063_visual_qr_tail_cpp.md): 5400合成行列・5境界・ASan/UBSan PASS、既知直交残差の最大絶対差3.73e-6、結果+8B、CI追加。新CI・ログ統合・実機未確認。

- [064 時刻付きQR tail診断とrank別窓集計](064_visual_tail_diagnostics.md): 063 CI全22成功、既存2ログ行を拡張・24B集計・100条件独立double参照＋1px摂動、C++回帰拡張。新CI・実機未確認。

- [065 12状態cloneのJoseph共分散更新と右誤差reset](065_clone_joseph_reset.md): 064 CI全22成功、600合成12状態・3605 checks PASS、FP32簡易更新の分散消失反例、厳密Jr差分・完全相関clone・棄却時不変、時刻契約案。C++・実機未検証。

- [066 固定容量C++12状態Joseph更新と右誤差reset](066_clone_joseph_update_cpp.md): 065 push CI success、900条件double逐次参照・棄却出力不変・完全相関clone・強観測・ASan/UBSan PASS、PC scratch2016B/out628B、CI追加。物理H統合・PSD時系列・新CI・実機未確認。

- [067 時刻付きclone寿命と参照昇格の契約](067_clone_lifecycle.md): 066 CI全22成功、600共分散条件・672 schedule・7106 checks PASS、過去時刻clone拒否、bank/観測採否分離、更新済みblock選択。C++・並行task・実機未検証。

- [068 固定容量C++ clone寿命・metadata](068_clone_lifecycle_cpp.md): 600共分散条件・392 schedule・351517 checks・ASan/UBSan PASS（最小既存型ヘッダ）、PC metadata104B、行列scratch0B、校正変更時再seed/invalidate、CI追加。新CI・D/C・transaction・実機未確認。

- [069 固定容量C++物理視覚ヤコビアン](069_clone_visual_jacobian_cpp.md): 068 CI全22成功、1200非単位回転組・66000 checks・ASan/UBSan PASS、double差分最大6.41e-7、PC snapshot72B/rows88B、CI追加。新CI・snapshot統合・実機未確認。

- [070 高周期IMU共分散のブロック伝播](070_clone_block_propagation.md): 7200合成step・842419 checks PASS（JS FP32模擬）、密double比較・clone固定block・MAC/資源試算。C++・物理Q・実機未検証。

- [071 固定容量C++ cloneブロック伝播](071_clone_block_propagation_cpp.md): 070 CI全22成功（069単独runなし）、9000 step・独立double級数/密行列比較・棄却不変・ASan/UBSan PASS（既存型の最小ヘッダ）、scratch192B、CI追加。物理Q・実機・新CI未検証。

- [072 等方gyro物理Qの安定級数](072_clone_physical_noise.md): 071 CI全22成功、540回転・2160物理スケール合成、独立double級数積分・FP32模擬・正規化Cholesky PASS、単一中点の過小分散反例。C++・実機未検証。

- [073 固定容量C++物理gyro Q](073_clone_physical_noise_cpp.md): 072 CI成功、800合成条件・9000 step、独立double Simpson積分、正規化Cholesky・棄却不変・ASan/UBSan PASS（最小既存型ヘッダ）。Q144B再利用、新CI・実機未確認。

- [074 nominal姿勢・共分散・時刻の原子的伝播](074_clone_atomic_propagation.md): 073 CI全22成功、1200合成伝播・失敗注入・6000連続step・FP32名目/独立double照合、単一owner no-fail commit契約。物理F/Qは合成代替、C++・並行task・実機未検証。

- [075 固定容量C++ nominal/物理F/Q/P/時計一体伝播](075_clone_atomic_propagation_cpp.md): 074 CI全22成功、実既存ヘッダSHA一致、9000 step・811棄却不変・ASan/UBSan PASS、PC scratch408B、時刻一本化。新CI・視覚補正統合・実機未確認。

- [076 固定容量C++視覚補正・参照昇格一体commit](076_clone_visual_commit_cpp.md): 075 CI全22成功、既存4ヘッダSHA一致、5100 pair＋300注入試験・ASan/UBSan PASS、owner snapshot128B、追加Pバックアップなし。新CI・連続伝播補正・worker同期・実機未確認。

- [077 遅延画像補正と物理IMU伝播の連続回帰](077_clone_delayed_sequence.md): 076 CI全22成功、独立double平面モデル2×6011 step・300画像/回・gauge差保持PASS。実ヘッダ連続C++回帰とCI追加（未実行）。実機未確認。

- [078 3D非零補正後のgauge輸送反例](078_clone_3d_gauge_transport.md): 077 CI全22成功・C++平面ログ確認、独立double任意軸2×2011step・100画像/回、瞬間H N=0でも履歴輸送gaugeが漏れる反例。C++3D・NEES・実機未検証。

- [079 clone限定のgauge射影と実C++3D回帰](079_clone_gauge_projection.md): 078 CI全22成功、4×2011step・8461 checks PASS（独立double）、輸送gauge制約・prior差の保持、実C++任意軸回帰とCI追加（未実行）。FP32射影・NEES・実機未検証。

- [080 FP32 clone射影の安定性とrank棄却](080_clone_gauge_fp32_projection.md): 079 CI全22成功、2703合成条件（FP32模擬）、MGS2/Gram比較・悪条件正pivot反例、通常基底600条件PASS。C++・統計整合性・実機未検証。

- [081 遅延3D回転融合のobservable NEES/NIS](081_clone_observable_nees.md): 独立64 seed×2方式・402 step/本、最終補正前の相対回転+bias NEES/NIS・実輸送double MGS比を検証。C++・FP32・実画像・実機未検証。

- [082 共有画像の時間相関とbias推定](082_shared_frame_noise.md): 512 seed×3真値条件×2方式・60秒のスカラー合成、共有画像誤差の状態拡張を独立batch GLSと照合、雑音相関不一致で過信する反例。3D・C++・実機未検証。

- [083 固定容量C++ FP32 clone gauge射影](083_clone_gauge_projection_cpp.md): 実g++ C++11・ASan/UBSan PASS、正常1800・異常1806条件、独立double参照最大相対差2.38e-7、棄却不変、CI追加。実輸送・本体統合・実機未検証。

- [084 実C++連続融合へのFP32 gauge射影接続](084_clone_gauge_sequence_cpp.md): 083 CI全22成功、実atomic commitのtest-only seam、FP32 N輸送・基準/射影/故障3本の回帰・CI追加（新試験未実行）。本体統合・実機未検証。

- [085 欠測・ゲート選択を区別する時間相関診断](085_innovation_lag_diagnostic.md): 084 CI全22成功・FP32射影後HN 3.05e-7、115200合成入力・Welford相関・ゲート選択反例、実画像/C++未検証。

- [086 固定容量C++ innovation時間相関診断](086_innovation_lag_cpp.md): 085 CI全22成功、96万合成入力・192試行・FP32対double最大差1.95e-6、PC sizeof 56B/軸・ASan/UBSan PASS、固定epoch/basis/周期窓・欠測と順序棄却・CI追加。実innovation/S接続・新CI・実機未検証。

- [087 QR圧縮innovationの物理軸復元](087_innovation_physical_axes.md): 086 CI全22成功、1800合成条件・9006 checks PASS、直交行混合不変・部分rank棄却・行符号による相関反転の反例、ゲート前S取り出し契約。FP32/C++/実画像/実機未検証。

- [088 実Josephゲート前innovation snapshot](088_joseph_innovation_snapshot.md): 087 CI全22成功、既存API維持・S再計算なしの任意診断出力、既存900条件の回帰拡張（新規実行未確認）。物理軸FP32・owner接続・実機未検証。

- [089 固定容量FP32物理軸innovation復元](089_innovation_axes_cpp.md): 088 CI全22成功、実g++・ASan/UBSan PASS、6000合成条件・12000軸採用/6000棄却、double参照最大差3.49e-6、GramなしMGS2・CI追加。実snapshot/Lag接続・新CI・実機未検証。

- [090 実Joseph・物理軸・Lagのtest-only接続](090_innovation_pipeline_cpp.md): 089 CI全22成功、実atomic commitの診断seam、20frameのticket/期限/rank/ゲート/欠測回帰と独立batch比較をCI追加（新試験未実行）。本体・実機未検証。

- [091 実owner向け同一ticket診断API](091_clone_pair_diagnostic_api.md): 090 CI全22成功・20frame/14 Joseph/13採用/4skip/1invalidate/2seed確認、test seamなしの任意診断出力APIと旧API比較回帰を追加（新規未実行）。実機・worker未検証。

- [092 単一owner診断集計と64bit識別子契約](092_clone_innovation_monitor.md): 091 CI全22成功、固定6集計と全幅ID/重複/欠測/画像世代の管理、既存20frame回帰拡張（新規未実行）。実機・worker未検証。

- [093 画像worker/融合ownerの固定遅延と壁期限](093_clone_owner_lag_schedule.md): 092 CI全22成功、実worker/lifecycle監査、1600条件×2方式・38.4万合成frame、論理期限だけの期限超過反例、二段ticketと固定遅延案。C++・実機未検証。

- [094 実画像worker共通時計タイミング診断](094_owner_timing_diagnostic.md): 独立比較env、受信/lease区間/履歴pair/QR完了の時刻ログ、既存回帰拡張とCI追加。新試験・実機未確認。

- [095 固定容量owner transportと期限切れACK隔離](095_clone_owner_transport.md): 094 CI全23成功、実g++/ASan/UBSan 1440合成条件PASS、PC sizeof 64B、壁期限/epoch reset後もACKまで再発行禁止。実RTOSキュー・融合/worker接続・新CI・実機未検証。

- [096 静的長さ1 mailboxとACK再試行](096_clone_owner_static_mailbox.md): 095 CI全23成功、実g++/ASan/UBSan 2288合成条件PASS、送信失敗rollback/ACK保持、実FreeRTOS静的queue adapterと独立target smoke/CI追加。実融合・並行task・実機未検証。

- [097 ownerとclone状態の送信一体化](097_clone_owner_transaction.md): 096 CI全24成功、実mailbox/lifecycle/P/nominal/visual commit接続、Pバックアップなし、期限/epoch/full ticket異常時のdiscardと再seed。88条件のC++回帰追加（未実行）。実worker・実機・新CI未確認。

- [098 owner姿勢対と凍結D/Cからのworker射影](098_clone_pose_projection.md): 097 CI全24成功、同一Dの射影adapter、600姿勢組のC++回帰追加（未実行）、線形化点ずれ1度で中心2.531pxのJS合成反例。実worker・新CI・実機未確認。

- [099 射影CI修復と広角境界回帰](099_clone_pose_projection_ci_repair.md): 098 CI 23/24成功・host Werror失敗、修復・実g++14/ASan/UBSan PASS、5400画素比較・361広角条件・画像外パッチ棄却。新CI・実worker・実機未確認。

- [100 撮影通知と同一画像のexact lease](100_exact_camera_frame_lease.md): 099 CI全24成功、公開ID通知・exact lease・reserve/cancel失効・既存2 C++回帰拡張（未実行）、366合成スケジュール、追加画像0B。新CI・実worker/実機未確認。

- [101 exact lease・凍結D・worker QR/完了値接続](101_clone_exact_worker.md): 100 CI全24成功、既存Halo/grid/QRとexact lease接続、物理bank照合・失敗無効化・lease後QR、C++回帰追加（未実行）、JS fixture 16点一意一致。実task・新CI・実機未確認。

- [102 worker ACK再送pump](102_clone_worker_pump.md): 101 CI全24成功、単一処理/ACK保持、実g++ 808条件・3636処理・181800再送・ASan/UBSan PASS（fake mailbox、blob一致）、実exact worker/mailbox回帰追加（未実行）。実task・新CI・実機未確認。

- [103 撮影時刻gyro区間分割と有界preflight](103_clone_gyro_bracket.md): 102 CI全24成功、5000線形rate条件・5000位相・40023 checks PASS（JS合成）、欠落/時刻/epoch棄却・分割積分と時刻丸め比較。C++・実機未検証。

- [104 固定容量C++ gyro履歴と欠落preflight](104_clone_gyro_history_cpp.md): 実g++/ASan/UBSan PASS、5000線形rate・15失敗位置、ホストsizeof 400B、断絶フラグ・二巡検査・prefix報告。CI追加、実atomic/実機未検証。

- [105 gyro履歴とatomic伝播の接続・非可換回転](105_clone_history_atomic.md): 104 CI全24成功、同一epoch/clockのadapterと305 C++合成回帰（未実行）、独立double非可換回転456 checks PASS。新CI・実機未検証。

- [106 撮影通知から履歴伝播・owner dispatch](106_clone_capture_dispatch.md): 105 CI全24成功、exact時刻・D/C・壁期限再検査のadapter、1313条件C++回帰追加（未実行）、561合成時刻条件の55期限超過棄却を確認。実task・新CI・実機未検証。

- [107 撮影通知保留と固定horizonのスナップショット](107_clone_capture_horizon_snapshot.md): 106 CI全24成功、9471合成時刻条件・後読時計の見逃し反例、3825条件付き保留比較、主要値80B設計。C++/実機未検証。

- [108 撮影通知の固定容量C++保留と取得時タグ検査](108_clone_capture_pending.md): 実g++/ASan/UBSan 11346合成条件PASS、PC主要値80B、静的queue adapter・host CI追加。実tag lock/owner loop/RTOS/新CI/実機未検証。

- [109 撮影タグの短時間ロックと校正変更quiesce](109_clone_capture_tag_gate.md): 108 CI全24成功、4000境界・20000並行設定切替のg++/ASan/UBSan PASS（既存型/関数の最小ヘッダ）、短時間spinlockとtarget smoke追加。新CI・実driver/owner接続・実機未検証。

- [110 通知駆動のlost-wakeup反例と有界待機](110_clone_event_wake.md): 109 CI全24成功、840合成順列、公開後通知・手動clear禁止で喪失0、worker空poll削減の仮定試算。C++/実RTOS/実機未検証。

- [111 通知駆動C++ adapterと公開成否の分離](111_clone_event_wake_cpp.md): 110 CI全24成功、g++/ASan/UBSan各1026条件PASS、task通知adapter・独立target smoke・CI追加。実mailbox接続・新CI・実RTOS/実機未検証。

- [112 絶対期限と有限tick待機のC++基準](112_clone_wake_deadline.md): 111 CI全24成功、g++/ASan/UBSan各68620条件・500万理想tick位相PASS、64bit境界・期限最小化・有限cap。実RTOS/owner接続・新CI・実機未検証。

- [113 capture transactionとworker ACKの公開後通知](113_clone_pipeline_wake.md): 112 CI全24成功、worker局所g++/ASan/UBSan各202条件・10302 step PASS（手動転記pump/最小bitヘッダ）、capture 1313回帰拡張・CI追加（未実行）。実loop/有限待機/実機未検証。

- [114 ACK再試行絶対期限と連続通知下の起床抑制](114_clone_ack_retry_schedule.md): 113 CI全24成功、15352条件×3方式のJS合成PASS、gateだけでは起床を抑えない反例、有限通知非依存待機と遅延の比較。C++/実RTOS/実機未検証。

- [115 ACK再試行絶対期限のC++ adapter](115_clone_timed_worker.md): 114 CI全24成功、既存4 header blob一致、g++/ASan/UBSan各2424条件・123624送信・242400期限前拒否PASS、PC期限8B、有限通知非依存wait adapterとCI追加。target/実loop/停止復旧/実機未検証。

- [116 実FreeRTOS timed worker独立target smoke](116_clone_timed_wake_smoke.md): 115 CI全24成功、既存診断taskに実待機/clock・fake ACK失敗を接続、理想tick位相60000条件のJS合成検証。新target build/実機・実owner/worker loop未検証。

- [117 協調停止のACK drainとworker終了許可](117_clone_stop_drain.md): 116 CI全24成功、有限非同期モデル10条件・安全方式135状態/180遷移、即時停止反例、ACK公開とworker終了の分離。C++/実RTOS/実機未検証。

- [118 固定容量C++協調停止とACK drain](118_clone_stop_drain_cpp.md): 117 CI全24成功、実mailbox/transport/pump原文blob一致、g++/ASan/UBSan各202条件・10302試行・1000 thread handoff PASS、PC sizeof 4B、CI追加。実owner/worker/tag/RTOS/実機未検証。

- [119 共有カメラsubscriberのpublisher退役と通知寿命](119_clone_publisher_quiesce.md): 118 CI全24成功、3frame×8失敗maskの有限JS状態探索（guard 582状態/1055遷移）、flight完了後のqueue/notify寿命反例、他app継続契約。C++/実RTOS/実機未検証。

- [120 固定容量C++ publisher guard](120_clone_publisher_guard_cpp.md): 119 CI全24成功、g++/ASan/UBSan各4000条件・1000 thread handoff・例外経路PASS、PC sizeof 56B（mutex込み）、CI追加。実tag/queue/RTOS・新CI・実機未検証。

- [121 実FreeRTOS publisher guardのtag/queue/notify接続](121_clone_publisher_target_smoke.md): 120 CI全24成功、既存診断task/queueに実IDF spinlock/tag/notifyを接続、close 3境界の診断追加（未実行）。新CI/実2core/本番/実機未検証。

- [122 実2core publisher停止の同期境界診断](122_clone_publisher_cross_core.md): 121 CI全24成功、core0 publisher/core1 owner・2静的semaphore・3停止境界・失敗時資源隔離の独立診断追加（新規未ビルド/未実行）。本番/実機未検証。

- [123 owner停止時の視覚補正棄却とACK drain](123_clone_visual_stop_discard.md): 122 CI全24成功、owner-only停止latch/transport abandon・既存host回帰24条件追加（未実行）、JS合成88条件、停止後に補正・参照昇格なし。新CI/実loop/実機未検証。

- [124 publisher/owner/worker協調停止と故障隔離](124_clone_stop_integration.md): 123 CI全24成功、JS有限状態探索102条件・安全側9768状態/25860遷移、不正解放0、timeout後正常退役とsticky fault隔離の契約。C++/実RTOS/実機未検証。

- [125 固定容量C++統合停止adapter](125_clone_stop_integration_cpp.md): 124 CI全24成功、実guard/transaction/drain/pump接続、92条件＋100回連続失敗prefixの回帰をCI追加（新規未実行）、sticky fault/timeout/独立退役証明。実RTOS/実loop/実機未検証。

- [126 同一core停止とOS退役診断](126_clone_stop_same_core_retire.md): 125 CI全24成功、実FreeRTOS transaction/pump/guard/notify/同一core suspend-deleteを診断へ接続（新規未ビルド/未実行）、IDF 4.4.7上流source監査、静的資源再利用なし。実外部sender・実loop・実機未検証。

- [127 遅延ownerからの高周期姿勢公開とbias再伝播](127_clone_live_output_replay.md): 126 CI全24成功、JS合成2400回転・6408 coverage算術条件、左補正恒等式/古いbias誤差/16標本容量制約、出力専用replay契約。C++・実loop・実機未検証。

- [128 固定容量C++公開専用姿勢replay](128_clone_live_output_cpp.md): 127途中CI全24成功、実gyro履歴/nominalCandidate接続、2400条件×2 bias・欠落/鮮度/部分失敗回帰をCI追加（未実行）、snapshot64B設計。実loop/新CI/実機未検証。

- [129 live replay CI修復候補と別core snapshot鮮度契約](129_clone_live_snapshot_contract.md): 128 CI 23/24、host status assertion failure、anchor先行時wait分類・回復fixture追加（新CI未確認）、JS合成2772順序・208鮮度条件、期限超過150条件棄却。C++ mailbox/実loop/実機未検証。

- [130 固定容量live snapshot mailboxとreader鮮度検査](130_clone_live_snapshot_cpp.md): 129修復CI全24成功、g++/ASan/UBSan各10万書込・30万読取PASS（最小value fixture）、実ヘッダCIとIDF診断追加（未確認）。実owner/実2core/実機未検証。

- [131 実2core live snapshotとreplay/reset診断](131_clone_live_cross_core.md): 130 CI全24成功・実host 30万読取PASS、実history/replay/mailboxをcore1→core0診断に接続、6境界＋4096 burst読書・elapsed計測を追加（未ビルド/未実行）。本番/実機未検証。

- [132 200Hz/1kHz周期・履歴容量と期限skip](132_clone_live_periodic_schedule.md): 131 CI全24成功、32条件・32,000読取枠のJS合成PASS、skipで公開9%削減・有効読取同数、同一sample残存と400Hz/16標本の60ms coverage不足を確認。実RTOS/本番/実機未検証。

- [133 実FreeRTOS有限周期live診断](133_clone_live_periodic_target.md): g++ slot helper 240400条件PASS、実history/replay/mailboxの200Hz/1kHz別core診断、期限skip・鮮度・履歴・同一sampleの集計を追加（target未ビルド/未実行）。本番/実機未検証。

- [134 独立IMU acquisitionと有界入口queue](134_clone_imu_ingress.md): 133 CI全24成功、6400合成条件＋欠落2条件、400Hzの1標本欠落を連番で検出、queue容量とdrain予算の復旧比較。C++/実RTOS/実機未検証。

- [135 固定容量C++ IMU入口とsingle-owner履歴接続](135_clone_imu_ingress_cpp.md): 実historyと5576条件・10万send試行・ASan/UBSan PASS、欠落伝播/epoch拒否/有界drain、target lock alias・CI追加（未確認）。本番/実RTOS/実機未検証。

- [136 独立IMU producerの実FreeRTOS周期診断](136_clone_imu_ingress_target.md): 135 CI全24成功、core0 200/400Hz→core1 200Hz replay、12/60ms停止、epoch境界、共通開始tick修正、JS 3610理想tick条件PASS。新target build/実機/本番未検証。

- [137 長時間3D姿勢と軽量相対回転bias補助](137_clone_long_bias_feedback.md): 136 CI全24成功、V8合成16 seed×60s×4方式×2条件・153.6万step・7810 checks、clean 5Hz RMSE 2.34deg対IMU 4.70deg、20Hz bias悪化反例。既存clone EKF/実画像/実機未検証。

- [138 長時間実clone EKF回帰と参照間隔制約](138_clone_long_noise_cpp.md): 137関連CI全24成功、5Hz=200msでは140ms上限で全seed、理想位相36000 capture検査、実C++長時間8 seed×3周期回帰とCI追加（未実行）。実画像・実機未検証。

- [139 長時間clone CI結果と共有frame雑音3D回帰](139_clone_long_shared_frame_noise.md): 138 CI全24成功、10Hz RMSE 3.62deg対gyro 23.71deg、20Hz 3.65deg。共有frame雑音2条件・bias NEESを実C++回帰に追加（新CI未確認）。実画像/実機未検証。

- [140 共有frame長時間結果と同一gyro重力基準](140_clone_gravity_baselines.md): 139 CI全24成功、共有10/20Hz RMSE 1.35/2.05deg・bias NEES 0.76/0.63。実Tiltと適応PIの同一gyro比較、水平0.25g外乱を既存C++回帰へ追加（新CI未確認）。実画像/実機未検証。

- [141 同一合成条件と遅延付き軽量bias補助](141_clone_delayed_bias_gravity.md): 140 CI全24成功、Tilt/PI clean 5.38/3.36deg・0.25g 7.42/6.89deg。JS合成96万step・62562 checks、共有10Hz clean 2.39deg、独立20Hz 4.19deg、外乱中13.70deg。10ms遅延モデル、実画像/実C++候補/実機未検証。

- [142 重力方向innovation gateと復旧・緩加速反例](142_clone_gravity_innovation.md): JS合成153.6万step・84739 checks PASS。急加速hard 2.59deg対norm 13.70deg、初期30degでは重力全棄却、緩加速は全方式同一7.87deg。soft/splitの復旧と誤重力追従のtradeoff。実画像/C++/実機未検証。

- [143 独立gyro/visual-biasアンカーと明示静止初期化](143_clone_gravity_anchor.md): JS合成172.8万step・95336 checks PASS、ramp RMSE 7.87→4.68deg、clean誤棄却7.26%、欠測時のanchor driftと初期30deg全棄却を確認。明示静止初期化で5s tilt 0.37deg。実画像/C++/実機未検証。


- [144 アンカー有効期限と誤再設定・重力非識別反例](144_clone_anchor_expiry.md): V8 1軸合成288万step・14406 checks PASS、20s期限後norm復帰/補正停止/主姿勢コピーのtradeoff、誤静止宣言8/8汚染、norm=1gの厳密反例。3D/C++/実画像/実機未検証。

- [145 回転補償視差の100/300msと再設定拒否根拠](145_clone_parallax_motion_evidence.md): V8合成6500試行・18543 checks PASS、遠距離0.25g相当の加速motion 5.8→98.8%、遠距離低速/共動全点の偽low、欠測unknown。lowを静止証明にしない。実追跡/3Dアンカー統合/C++/実機未検証。

- [146 3Dアンカーの誤差予算と三値視差veto・復旧](146_clone_anchor_budget_veto.md): V8合成307.2万step・169180 checks PASS、ramp誤再設定8/8→0/8 (motion/unknown/古いlow)、偽lowは8/8、信頼宣言で拒否、正常復旧時の誤motionで8/8拒否。予算内でも真tilt超過22.39% (clean)。実視差接続/C++/実機未検証。

- [147 走行単位のアンカー予算校正とbias分布変化](147_clone_anchor_budget_calibration.md): V8合成345.6万step、146超過12975/57944再現、40校正seedペア・64評価ペア、係数2.3376で全時刻coverage 62/64・利用可24.475%、bias尺度2倍では17/32。統計的評価であり保証なし。主姿勢/C++/実画像/実機未検証。

- [148 複数標本の重力再整列・相関雑音と回転補償](148_clone_anchor_window_alignment.md): V8合成3072窓・307200標本・12292 checks PASS、白色100点RMSE 0.125deg対単一1.265deg、相関100点0.701deg、回転raw7.424→補償0.147deg、持続並進全512偽採用。長時間校正/C++/実機未検証。

- [149 3D長時間窓再整列と初期項/age項の校正](149_clone_anchor_window_budget.md): V8合成336走行・4032000 step、reset RMSE 1.262→0.130deg、縮小初期項利用可29.092%、分布変化/偽静止反例。主姿勢/C++/実画像/実機未検証。

- [150 短窓ブロック平均による適応初期予算](150_clone_anchor_batch_budget.md): V8合成9728窓・972800標本・9729 checks PASS、5ブロック分散指標、通常/相関条件の独立校正評価、rho=.99と持続加速/固定バイアスの反例。age/3D統合/C++/実機未検証。

- [151 3D長時間適応初期予算と全体校正の副作用](151_clone_anchor_adaptive_long.md): V8合成512走行・614.4万step・30722 checks PASS、相関群校正で固定大c2.79/適応c5.23、通常利用可18.91→9.13%、rho.99適合26/32、誤静止全32失敗。適応採用保留。主姿勢/C++/実画像/実機未検証。

- [152 初期項とage項の分離校正](152_clone_anchor_split_budget.md): V8合成608走行・7296000 step、age独立学習と残差校正、通常分離適応利用可12.317%・全時刻64/64、rho.99 26/32、bias2 32/32、誤静止反例。C++/実機未検証。

- [153 固定分離予算の新規seedと温度ランプ評価](153_clone_anchor_temperature_holdout.md): V8合成416走行・4992000 step・24960 checks、通常固定/適応 48/48・48/48、+40K温度追加 24/24→24/24、利用可 12.233→8.200%。実温度/主姿勢/C++/実機未検証。

- [154 BMI270温度取得経路と温度係数の独立評価](154_gyro_temperature_calibration.md): 固定M5Unified無効値未検査、V8合成448試行・5376000評価標本、20K終端RMSE 16.137→0.561deg、校正汚染/欠測/非線形反例。固定軸モデル、3D/C++/実機未検証。

- [155 温度補正と視覚残差biasの3D統合](155_gyro_thermal_residual_fusion.md): V8合成320走行・384万step・19847 checks PASS、通常SO3 RMSE 視覚1.315→残差統合.398deg、二重補正3.189deg、欠測/係数変化/温度一定対照。C++/実機未検証。

- [156 温度ZOH履歴と遅延replay整合性](156_gyro_thermal_history_replay.md): V8合成2400条件・8273 checks PASS、温度段差の区間左保持と最新温度再適用・端点補間比較、epoch/rebase/staleの契約。C++/長時間同時欠測/実機未検証。

- [157 固定容量C++温度ZOH履歴と区間鮮度preflight](157_gyro_thermal_history_cpp.md): g++/ASan+UBSan各5000積分・20000鮮度条件・15失敗位置PASS、PC sizeof 784B、厳格拒否/許容継続と温度/gyro欠落分離。独立候補、実owner/CI/実機未検証。

- [158 温度履歴の公開replayとanchor品質継承](158_gyro_thermal_live_output.md): 実history/tilt＋独立指数step、g++/ASan+UBSan各1792条件と境界/失敗PASS、単軸解析差3.30e-9rad、PC出力72B・履歴784B、欠測anchorをfreshで上書きしない。実nominal/atomic/ingress/CI/実機未検証。

- [159 温度校正変更の残差bias rebaseとepoch境界](159_gyro_thermal_epoch_rebase.md): V8合成2688条件・13449 checks PASS、200Hz/2deg/s混在旧履歴最大0.14deg、正しい分割1e-10deg以内、傾き変化の60s反例6deg。旧ticket drain/境界seed契約。実C++/実機未検証。

- [160 C++温度校正rebaseの局所preflightと境界seed](160_gyro_thermal_rebase_cpp.md): 実header blob一致、g++/ASan+UBSan各3744成功・22467拒否検査PASS、最大角速度差5.96e-8rad/s、PC履歴784B維持、旧epoch/旧時刻拒否と1点seed。全owner transaction/CI/実機未検証。

- [161 温度校正rebaseと実owner transactionの接続候補](161_gyro_thermal_owner_rebase.md): V8独立契約576条件/1154 checks PASS、固定history stage→owner reset→残差/revision確定、C++回帰128条件追加（未実行）、producer/ingress/公開/CI/実機未検証。

- [162 温度付きIMU入口とrebase後の先頭・末尾欠落](162_gyro_thermal_imu_ingress.md): 実history blob一致、g++/ASan+UBSan各768条件・3072区間PASS、先頭381/末尾384欠落条件、PC record64B・ingress16B。実FIFO/stop ACK/161回帰/CI/実機未検証。

- [163 温度付き固定FIFOと停止ACK境界](163_gyro_thermal_stop_fifo.md): g++/ASan+UBSan各561条件・3077 checks・10万送信試行PASS（独立fixture）、PC queue1072B/fence24B/ACK32B、nonce/epoch/末尾時刻照合。実thermal ingress/161回帰/RTOS/CI/実機未検証。

- [164 実thermal FIFO/ingress/history接続と再開gap反例](164_gyro_thermal_stop_ingress.md): 既存3 header blob一致、g++/ASan+UBSan各4608条件・16440区間・再開120条件PASS、ready1920中gap1914、brokenなし51/60誤受理・明示broken60/60棄却。161/実RTOS/CI/実機未検証。

- [165 再開gap後の公開品質latchと旧snapshot隔離](165_gyro_thermal_quality_latch.md): V8合成3456条件・53857 checks PASS、局所正常の誤公開反例1080→0、tilt/full復旧の分離、旧token/期限棄却。C++/RTOS/CI/実機未検証。

- [166 固定容量C++公開品質latchと標本ticket](166_gyro_thermal_quality_latch_cpp.md): g++/ASan+UBSan各3456条件・98720 checks PASS、旧標本/世代/duplicate拒否、PC latch40B/ticket32B。実owner/RTOS/CI/実機未検証。

- [167 通常advance間の有効姿勢保持と鮮度・失効境界](167_gyro_thermal_publish_availability.md): V8合成1920条件・192000 reader slots・472140 checks PASS、400Hz/1.5msで現行40%→保持100%（10ms期限）、D>=Tの全棄却反例、gap/strict/failure失効。C++/RTOS/CI/実機未検証。

- [168 独立完了snapshotと有界coalescing](168_gyro_thermal_publish_coalescing.md): V8合成3600条件・144万読取・1575488 checks PASS、400Hz/C2.6ms/P5msで最新0→完了100%・200Hz公開・片core52%仮定、gap/rebase旧世代拒否。canonical全標本処理を前提、C++/RTOS/CI/実機未検証。

- [169 保持姿勢の短時間外挿と誤差予算](169_gyro_thermal_publish_prediction.md): V8合成720条件・3296 checks PASS、7.5ms指数外挿RMS 0.2964deg対保持4.2194deg、上限仮定違反・静止偽rate反例。C++/RTOS/CI/実機未検証。

- [170 三角関数なしC++姿勢外挿と保守的L1予算](170_gyro_thermal_pose_extrapolation_cpp.md): 実tilt blob一致、g++/ASan+UBSan各720条件・1548 checks PASS、採用408/720・最大0.20084deg、PC budget24B/output40B、同時刻/鮮度/軸mask検査。実snapshot/RTOS/CI/実機未検証。

- [171 同時刻温度補正済み端点角速度とsnapshot契約](171_gyro_thermal_endpoint_rate.md): V8単軸合成1080運動・11520 gate条件・18003 checks PASS、7.5ms RMSE 区間平均0.281→端点0.181deg、端点鮮度/累積品質分離、72B概算。実accessor/C++/RTOS/CI/実機未検証。

- [172 温度補正済み端点角速度の実history accessor](172_gyro_thermal_endpoint_rate_cpp.md): 元header blob一致、g++/ASan+UBSan各480条件PASS、10成功/470拒否でout不変、温度境界/zero-length/rebase/1点seed、PC endpoint40B/history784B不変。実snapshot/RTOS/CI/実機未検証。

- [173 同時刻pose/rate snapshotと利用時検証C++](173_gyro_thermal_pose_snapshot_cpp.md): 実5依存blob一致、g++/ASan+UBSan各336条件PASS、4採用/332拒否、温度期限境界と旧ticket拒否、PC snapshot96B/prediction72B。exact-ticketのみ、保持/RTOS/CI/実機未検証。

- [174 完了姿勢保持認可と計算失敗barrier C++](174_gyro_thermal_retained_latch_cpp.md): 実latch blob一致、g++/ASan+UBSan各3360条件PASS、98採用・単純世代判定の再認可5条件全拒否、PC latch40→48B。payload/RTOS/CI/実機未検証。

- [175 完了姿勢payloadの私有slotと独立期限C++](175_gyro_thermal_retained_slot_cpp.md): 実166/174 blob一致、g++/ASan+UBSan各1296条件PASS、216採用・duplicate108/108拒否・copy改変隔離、PC fixture96B/slot144B。実173型builder/owner寿命/RTOS/CI/実機未検証。

- [176 実snapshot builder・保持slot・外挿の接続](176_gyro_thermal_retained_pose_integration.md): 実依存8 blob一致、g++/ASan+UBSan各2400条件PASS、360予測成功（advance/旧ticket後168）、予算拒否96で元pose保持、PC実slot144B。実nominal/RTOS/CI/実機未検証。

- [177 実完了時計の鮮度再検査とduplicate preflight](177_gyro_thermal_completion_clock.md): V8合成12096条件・72576 checks PASS、完了不適合586→0、builder 10584→3024、時計逆行432/432失効。C++/RTOS/CI/実機未検証。

- [178 実完了時計注入C++・duplicate preflight](178_gyro_thermal_completion_clock_cpp.md): 実latch/slot blob一致、g++/ASan+UBSan各13,500条件とINT64_MAX境界PASS、177保存/5223失効/8100事前拒否（時計・builderなし）、PC slot144B維持。実adapter追加・未ビルド、176回帰/RTOS/CI/実機未検証。

- [179 実history・timed adapter統合回帰](179_gyro_thermal_timed_pose_regression.md): 実9 header/176 test blob一致、g++/ASan+UBSan各1440新規＋2400既存条件PASS、84保存/1356失効、期限またぎ41・時計逆行25棄却、duplicate/旧ticket2880試行で時計・step 0。PC slot144B/history784B。実nominal/RTOS/CI/実機未検証。

- [180 owner寿命nonce・時計domain・旧producer隔離](180_gyro_thermal_owner_lifetime.md): V8合成810 envelope＋128停止条件・2622 checks PASS、同一boot再構築旧ID誤受理45→0、別boot owner ID再利用45件はdomain追加で0、再stamp反例・退役証明分離。C++/RTOS/CI/実機未検証。

- [181 同一bootのowner寿命handle・固定容量envelope C++](181_gyro_thermal_owner_lifetime_cpp.md): g++/ASan+UBSan各1734 fixture条件・65025狭幅counter照合PASS、旧ID callback拒否1638/1638、PC envelope +8B/counter8B、実型mode未ビルド・再stamp/counter再構築反例。実ingress/fence/slot・RTOS/CI/実機未検証。

- [182 実thermal ingress/FIFO/stop ACKのowner寿命回帰](182_gyro_thermal_owner_ingress_regression.md): 実4 header blob一致、g++/ASan+UBSan各576条件PASS、裸record/ACK各576誤受理→旧record1440/旧ACK576全拒否、満杯144条件で現行send失敗、PC 16件FIFO+128B。実snapshot/RTOS/CI/実機未検証。

- [183 owner再構築前の有界FIFO排出と再開容量](183_gyro_thermal_owner_queue_restart.md): 実寿命envelope/FIFO 2 blob一致、g++/ASan+UBSan各576条件PASS、旧3780 packet排出・24対照全てpark前空確認後の旧sendで新burst容量1減、16件/4件drain/200Hzで20ms枠試算。fixture/直列park仮定、実snapshot/RTOS/CI/実機未検証。

- [184 旧ownerの完了・独立gapと現行保持姿勢の隔離](184_gyro_thermal_owner_pose_slot.md): 実4 header blob一致、g++/ASan+UBSan各432条件PASS、裸旧event432誤受理→旧完了576/旧gap288全拒否、現行288保存/144期限失効、PC fixture snapshot96→104B。実snapshot型/RTOS/CI/実機未検証。

- [185 保持予測コピーの利用時認可と遅延誤差予算](185_gyro_thermal_prediction_use.md): V8合成3840条件・3120発行・12480単軸真値比較、ownerのみ誤受理2216→ticket/期限/遅延予算で0、採用512・正常advance256、check後gap反例512。実C++/RTOS/CI/実機未検証。

- [186 誤差予算変更をまたぐ保持予測の利用時C++数値ゲート](186_gyro_thermal_use_budget_cpp.md): 実外挿/tilt blob一致、g++/ASan+UBSan各7776条件・31104解析比較PASS、採用4729、元区間過小評価の対照誤受理332→0、PC budget24B。固定軸、実slot/RTOS/CI/実機未検証。

- [187 期限付きprepare/commitと発行budget一体化](187_gyro_thermal_prepare_commit.md): V8合成43200条件・14784固定軸真値比較PASS、prepare 36000・commit 3696・通常advance 1848、commit契約違反0。policy revision/期限/owner/ticket省略反例あり。実C++/RTOS/CI/実機未検証。

- [188 非再利用policy revisionの固定容量C++](188_gyro_thermal_policy_revision_cpp.md): 実4依存blob一致、g++/ASan+UBSan各32640照合・旧32385全拒否、無効設定510、枯渇後255拒否、実外挿/数値ゲート45条件中旧policy36全拒否、PC snapshot32B/policy40B。実slot/期限付きcommit/RTOS/CI/実機未検証。

- [189 保持姿勢のコピーなしretained ticket再検査](189_gyro_thermal_retained_match_cpp.md): 実3 header blob一致、g++/ASan+UBSan各270条件・20790照合PASS、read+ticket照合との不一致0、正常advance旧保持87許可、PC fixture snapshot96B/slot144B、追加永続RAM0B。実型/統合commit/RTOS/CI/実機未検証。

- [190 保持姿勢・設定・期限を一体化したC++利用transaction候補](190_gyro_thermal_use_transaction.md): V8独立整数モデル3888条件・222採用・違反0、実型C++候補/回帰追加（未ビルド）、mailbox退役/RTOS/CI/実機未検証。

- [191 mailbox消費時の再認可と物理効果期限余裕](191_gyro_thermal_mailbox_effect_deadline.md): V8整数モデル5880条件、採用648、oracle不一致0、owner/policy省略432・効果上限省略522誤採用。#190既存CI 24 jobs成功だが実型テスト未登録、専用CI追加・結果未確認。実mailbox/RTOS/実機未検証。

- [192 実姿勢型mailboxのowner/policy束縛と効果期限ゲート](192_gyro_thermal_mailbox_cpp.md): #191 CI全25成功・実型3888条件通常/ASan+UBSan PASS、PC capture144B/prepared128B/旧box96B。private mailbox実装・実型972条件追加（run 52440176921通常/ASan+UBSan各972条件PASS、99採用、正常advance33、失敗commit旧box33）。新box136B PC実測、RTOS/driver/実機未検証。

- [193 2スレッド同一直列化と時計取得位置の回帰](193_gyro_thermal_serialized_clock.md): #192 CI全25成功、実型2スレッド540条件通常/ASan+UBSan PASS（run 52446974079）、fresh108採用/cached180採用/誤採用72、PC mutex40B。1kHz+400Hz仮定で2us保持ならdual合計0.34%、RTOS/実測未検証。

- [194 ESP task-context spinlock adapter と独立smoke](194_gyro_thermal_target_serialized.md): #193全25 CI成功、取得後clock/RAII adapter、実型648条件＋負clock capture通常/ASan+UBSan PASS（run 52455021758、108採用/負clock108全拒否、host48B）、独立512 trial target smoke（#195でCI全26成功確認・未実行）。24B参照理論、画像0B。実RTOS競合/実機未検証。

- [195 400Hz producer / 1kHz consumer別core計測](195_gyro_thermal_cross_core_probe.md): #194 CI全26成功、smoke静的RAM18904B/Flash270701B。独立5秒2core診断とwait/hold別集計・CI追加（新target未確認）。JS位相各12500条件、D=100us平均4%・固定位相0/20%棄却。実RTOS/実camera/実機未検証。

- [196 camera等のバースト負荷と姿勢利用の比較モデル](196_gyro_thermal_camera_blackout.md): #195 CI run未登録（確認時点）、整数usモデル1000位相条件・100万consumer枠、同じ2%片core負荷の集中/分散とcore配置を比較。実camera/RTOS/精度/CI未検証。

- [197 固定容量の遅延ヒストグラムと2core診断](197_gyro_thermal_latency_histogram.md): #196 CI全27成功（cross-core build含む）、実g++/ASan+UBSan各20002分類＋飽和＋1000件fixture PASS、4 metrics×2 cores 512B、診断接続/CI登録、実機未検証。

- [198 両worker終了後の単一ログ出力と測定完全性](198_gyro_thermal_probe_completion.md): #197 CI全27成功、C++ completion gate 2000順序＋4生成組合せ・通常/ASan+UBSan PASS、PC gate4B、2 report静的約512B、終了後の単一出力とcount検査を診断へ接続。新target/CI/実機未検証。

- [199 capture→commit実時計と発行重複の層別計測](199_gyro_thermal_probe_phase.md): #198 CI全27成功、V8整数15000条件/1650重複、実時計stamp・6 age帯・2 histogram 208Bの診断追加、C++回帰/CI登録（未実行）、実機未検証。

- [200 同一5秒姿勢診断のcamera取得/共有走査比較](200_pose_camera_load.md): #199 CI全27成功、独立2 camera env・共通100ms×50枠、g++/ASan+UBSan各535077 poll比較PASS、slot8B、追加pool 76800B PSRAM理論。新CI/実機未検証。

次回: #200 CI確認、実camera比較の計測手順・独立scan task/core配置、物理効果上限・退役、181 real mode、183 park/queue退役、161回帰、168 coalescing、実nominal、ESP32/実機計測。基本方針は変更しない。

- [201 独立共有画像走査タスクのcore配置比較](201_pose_camera_scan_dispatch.md): #200 CI全29成功、mode3/4で独立scan core0/1比較・最新lease/期限/終了同期・2hist、整数モデル5600条件+pool100組合せPASS、新規CI/実機未検証。

- [202 画像処理admissionと遅延feedback負荷制御](202_pose_camera_admission.md): #201 CI success・取得30jobs成功、V8合成100025検査/条件PASS、固定負荷比較・見積超過/外乱反例。C++/CI/実機未検証。

次回: #202 窓ID付き姿勢telemetry・chunk/lease契約・最低観測頻度と劣化通知、#201実機比較。基本方針は変更しない。

- [203 窓ID付き姿勢feedbackと過剰抑制反例](203_pose_window_feedback.md): C++11通常/ASan+UBSan各2187条件・200000並行query PASS、PC24B、host blob一致、CI登録。正当な論理棄却と期限違反の混同で復帰不能の反例。target/実機未検証。

次回: timing/availability分離・#195固定位相の回帰・target atomic lock-free確認・既存比較を残すtelemetry-only接続、最低視覚観測頻度/lease境界。基本方針は変更しない。

- [204 期限・認可・鮮度の分離](204_pose_window_split.md): V8 1512状態条件・48混合・250000位相slot PASS、旧500/2500固定位相不健全→timing0、論理棄却10000は維持、2word/worker案、64B理論、実C++/CI/実機未検証。

次回: #204 C++11型・並行回帰・target atomic確認・telemetry-only診断、長時間epoch/最低視覚観測/lease境界。基本方針は変更しない。

- [205 期限・品質分離の固定容量C++11](205_pose_window_split_cpp.md): g++通常/ASan+UBSan各1512列挙・48混合・204700 record・200000並行query PASS、PC32B/worker、blob一致、CI登録。target/RTOS/実機未検証。

次回: #205 target atomic確認・telemetry-only診断・共通slot/clock、長時間epochと最低視覚観測/lease境界。基本方針は変更しない。

- [206 実PoseWindowSplitのtarget ABI・命令列診断](206_pose_window_atomic_probe.md): #205実C++の2 CI run成功、独立atomic probe・host通常/ASan+UBSan各4950 record・50窓PASS、PC32B/align4/lock-free、wrapper命令列を新target CIで収集（未確認）。実機未検証。

次回: #206 target CI/ABI/逆アセンブル確認、既存比較を保持した共通slot/clock telemetry-only接続、論理棄却とlateの独立分類、synthetic freshness区別、長時間epoch/最低視覚観測/lease境界。基本方針は変更しない。

- [207 共通時計の期限・品質telemetry-only接続](207_pose_probe_telemetry.md): #206 CI取得30jobs成功、Xtensa record/read命令列確認（read memset call、memwあり）、g++通常/ASan+UBSan各390625条件PASS、lateReject625000・未公開窓156250合成通算、PC64B/worker。独立2env追加、実機/新CI未検証。

次回: #207 CI・同条件telemetry比較、末尾欠落窓の明示close、camera reader接続・最低観測頻度・lease・長時間epoch。基本方針は変更しない。

- [208 末尾・完全欠落窓の明示closeと有界catch-up](208_pose_window_close.md): #207 CI取得30jobs成功、V8合成6480条件・130474 checks PASS、末尾欠落未公開1080→0（close後）、49窓jumpで1公開・4898欠落集計。C++/RTOS/実機未検証。

次回: #208 C++互換close、in-flight/退役ACKとreader時計、長時間epoch/counter、#207 telemetry比較・最低観測頻度/lease。基本方針は変更しない。

- [209 固定容量C++の明示closeと欠落累積](209_pose_window_close_cpp.md): 実split blob一致、g++通常/ASan+UBSan各6480条件、旧未公開1080→close後0、49窓jump4898欠落/1公開、200000自由query＋2047同期query PASS、PC48B/worker（+16B）、CI登録。RTOS/新CI/実機未検証。

次回: #209 in-flight/退役ACK・reader時計鮮度、#207 telemetry-only接続とオン/オフ比較、長時間epoch・最低視覚観測頻度/lease。基本方針は変更しない。

- [210 reader時計鮮度と単一owner退役契約](210_pose_window_reader_retire.md): V8合成14336条件・21許可・healthyのみ7147誤許可、退役189条件・早期close49（late45）→契約違反0（構成上）。最大age99999us、C++/RTOS/lease/実機未検証。

次回: #210 実close C++ reader/owner/ACK・放棄・epoch回帰、#207 telemetry-only比較、最低視覚観測頻度とchunk lease、実機。基本方針は変更しない。

- [211 固定容量C++11鮮度・停止要求・退役ACK](211_pose_window_retire_cpp.md): 実close/split blob一致、g++通常/ASan+UBSan各2764条件・2000実2thread試行PASS、PC56B/worker（+8B）、RMW追加負荷仮定0.0292〜0.1167%、CI登録。RTOS/target/実機未検証。

次回: #211 RMW target確認と低頻度停止確認比較、elapsed horizon時計束縛・reader退役・長時間epoch、#207 telemetry比較、最低視覚観測頻度/chunk lease、実機。基本方針は変更しない。

- [212 停止確認の低頻度化と単一owner load案](212_pose_stop_poll.md): V8合成4760条件・追加予約3640条件・blackout反例24件PASS、K=4最大3追加/worker・10/4ms検出（理想条件）、厳格なK=1 load案を優先。C++/Node/CI/target/実機未検証。

次回: #211 RMWとK=1 load候補のtarget命令列・C++並行回帰、時計束縛・reader退役・長時間epoch、#207 telemetry比較・最低視覚観測頻度/chunk lease、実機。基本方針は変更しない。

- [213 単一ownerの毎周期stop loadと退役ACK C++11](213_pose_window_stop_load_cpp.md): 実close/split blob一致、g++通常/ASan+UBSan各2112条件（旧/新）・600実2thread試行PASS、PC64B/worker（旧56B）、通常周期RMW 2800/s→0・load1400/s、CI登録。target/RTOS/実機未検証。

次回: #213 旧RMW/新loadのtarget命令列・stop/ACK latency、時計束縛・reader退役・長時間epoch、#207 telemetry比較・最低観測頻度/chunk lease、実機。基本方針は変更しない。

- [214 停止管理RMW/loadの同条件codegenプローブ](214_pose_stop_codegen.md): 実4header blob一致、g++14.2 -Os/-O2/ASan+UBSan各13800 record・200窓PASS、x86通常RMW除去/stop SC storeはxchg、wrapperサイズ削減保証なし。既存target CIに24 symbolの独立object比較追加、Xtensa/新CI/実機未検証。

次回: #214 target CIログ・s32c1i/memw/call、stop/ACK latencyと実機cycle測定手順。効果が小さければ#207 telemetry比較・最低視覚観測頻度/chunk lease、時計束縛・長時間epochを優先。基本方針は変更しない。

- [215 Xtensa停止管理の実codegen確認と計測優先度](215_pose_stop_xtensa_result.md): #214 CI取得30jobs全成功、GCC8.4.0 Xtensa独立objectで通常CAS位置2→0、begin memw1→5、target sizeof56→64B、25仮定条件感度で新有利14/不利11。実時間未確定、計測手順と画像負荷優先を整理。実機/RTOS/精度未検証。

次回: #207 telemetry-onlyオン/オフ・同条件比較、#202任意chunkと必須視覚観測の分離・最低頻度と劣化通知、chunk lease、時計束縛と長時間epoch。#215実機計測は実機利用時。基本方針は変更しない。

- [216 必須視覚観測の予約と任意chunk分離](216_pose_visual_reservation.md): V8合成8条件×3方式×100窓・境界3456比較PASS、late採用90→100/任意400→390、soft採用90→100、hard/無模様/古い/重複は90のまま、overrun10反例、24B理論。実C++/lease/RTOS/実機未検証。

次回: #216 有界lease付きC++候補・完了時計/ticket/鮮度・停止解放・overrun繰越、#207同条件telemetry比較、時計束縛・長時間epoch。基本方針は変更しない。

- [217 視覚lease解放境界・overrun繰越](217_pose_visual_lease_carry.md): V8 432条件・43200窓PASS、4slot drop0、通常最大lease32.2→12.2ms、15ms gapでexact失敗99、190ms過走でlate5+欠落5、release期限違反10反例。C++/RTOS/実機未検証。

次回: #217/#216 実LockedCameraPoolとC++候補、解放後の時計・ticket・停止同期、exact失敗/予算とoverrun回帰、#207 telemetry比較、長時間epoch。基本方針は変更しない。

- [218 解放後の視覚結果commitと停止・世代同期 C++11](218_pose_visual_commit_cpp.md): g++通常/ASan+UBSan各1536条件（release由来late42）・200停止2thread・実pool100fixture/1700publish PASS、PC96B/gate、実pool/新規コードblob一致、CI登録。target/自由競合/実機未検証。

次回: #218共通世代/複数chunk停止ACKと消費側再検査、#216予約/#217carry接続、実pool並行producer、#207 telemetry比較、clock domain/長時間epoch/実機。基本方針は変更しない。

- [219 共通停止境界と複数視覚結果の消費時再認可](219_pose_visual_group_stop.md): V8 739200順序・3方式2217600 runs、独立stop後publish88200→0、共通stopのみ不正use280→再検査0、正当use40、ACK oracle不一致0、epoch静的216条件。C++/RTOS/実機未検証。

次回: #219共通owner C++11・複数channelの停止/世代/ACK・同一frame部分失敗・消費時commit、実pool並行producer、#216予約/#217carry/#207 telemetry、時計domain/実機。基本方針は変更しない。

- [220 共通owner C++11と同一frame結果の一回消費](220_pose_visual_group_cpp.md): g++通常/ASan+UBSan各2880条件・49採用・200停止先行2worker試行PASS、旧ticket/世代/重複拒否、PC248B/group・Pair104B、実pool未接続、CI/target/実機未検証。

次回: #220 実LockedCameraPool RAII接続・別thread producer/2reader、exact missと部分失敗/窓ID、消費と姿勢owner、#216予約/#217carry/#207 telemetry、CI/実機。基本方針は変更しない。

- [221 実LockedCameraPoolと共通視覚結果の並行回帰](221_pose_visual_group_pool.md): 実3header blob一致、g++通常/ASan+UBSan各240 fixture・8160 publish（保持中7680）・同frame40採用/異frame40拒否/stop等160棄却 PASS、exact missと旧pair残存反例。PC248B/group、追加画像0B。CI/RTOS/実機未検証。

次回: #221 窓ID/要求frame束縛の消費、片側失敗/期限・再取得、CI登録、#216予約/#217carry/#207 telemetry、実機。基本方針は変更しない。

- [222 観測窓・要求frame束縛と有界再試行](222_pose_visual_window_request.md): V8合成24576条件・49152 oracle比較・16境界fixture PASS、旧窓/要求誤帰属998→0、同frame回復132/新frame回復128、64B増分理論。#220/#221および#222をCI登録（新CI未確認）。C++/実機未検証。

次回: #222 C++11要求束縛と既存pool接続、片側失敗再試行・低FPS/旧未消費frameの別計上・世代/期限、CI結果、#216予約/#217carry/#207 telemetry統合、実機。基本方針は変更しない。

- [223 観測窓要求 C++11・既存画像プールへの接続](223_pose_visual_window_request_cpp.md): g++通常/ASan+UBSan各4608条件・9216比較、実pool40 fixture/560 publish/20 exact miss/80停止・late棄却 PASS。owner240B、試行2/channel/窓、追加画像0B。CI登録、実機未検証。

次回: #223 低FPS未消費frame再利用と新規観測計上の分離、#216予約/#217carry/#207 telemetry統合、CI・実機。基本方針は変更しない。

- [224 低FPS未消費frame再試行と新規観測の分離](224_pose_visual_low_fps_retry.md): #223 CI全30成功、V8合成375条件/1125 runs/112500窓、strict→bounded確定採用4600→6072、blind重複2184→0、4fps transient 40回復、追加40B理論。C++/実適用境界/RTOS/実機未検証。

次回: #224 C++11候補・適用watermark/窓横断channel試行残数/曖昧ACK・実pool、#216予約/#217carry/#207 telemetry統合、実機。基本方針は変更しない。

- [225 窓横断試行台帳と適用ACK C++11](225_pose_visual_retry_ledger_cpp.md): g++通常/ASan+UBSan各216条件＋境界assert PASS、PC64B ledger/24B ticket、開始2/channel/frame・適用確定watermark・曖昧ACK隔離。#224/#225 CI登録、実pool/実姿勢owner/実機未検証。

次回: #225 実pool/#223接続・実適用とACKの線形化・unknown timeout回復、#216予約/#217carry/#207 telemetry統合、CI/実機。基本方針は変更しない。

- [226 姿勢ownerの補正適用とwatermark一体化](226_pose_visual_owner_commit.md): V8合成840順序・各15120条件・oracle30240比較PASS、再検査＋split最終不一致630→owner一体化0、stage-only不正7044、revision厳密一致は200Hz/d4msで20%理論。実C++/history/RTOS/CI/実機未検証。

次回: #226 history再伝播とrevision棄却率・owner確定snapshot/#225/#223の一意予算・実pool、#216予約/#217carry/#207 telemetry統合、CI/実機。基本方針は変更しない。

- [227 遅延視覚補正のowner再伝播予算](227_pose_visual_replay_admission.md): V8合成25920条件×3方式・208800 checks PASS、即時/有界/1tick延期採用14138/8728/10656、tick越え10548/270/340（見積過小含む）、完了再検査は遅延を取り消せない。C++/RTOS/実機未検証。

次回: #227 実historyの区間数preflight・完了時計C++候補、IMU ingress backlogとWCET、epoch/gap・延期取消、#225/#223/#216/#217/#207統合、CI/実機。基本方針は変更しない。

- [228 実gyro履歴の再伝播予算・候補確定](228_pose_visual_replay_budget_host.md): 実header blob一致、g++/ASan+UBSan各2048条件PASS、6採用/2042棄却live不変、4走査最大60区間訪問。合成時計・scalarのみ、CI/RTOS/実機未検証。

次回: #228 専用count/preflight APIで走査削減、実温度history・ownerの候補確定・backlogと最小観測頻度・延期取消、#225/#223/#216/#217/#207統合、CI/実機。基本方針は変更しない。

- [229 実gyro履歴の1走査preflight API](229_clone_gyro_preflight.md): g++通常/ASan+UBSan各591680条件、独立oracle/advance一致、7370許可/584310拒否、上書き/epoch/途中失敗PASS、最大60→45区間訪問（理論）、PC400B維持。実owner呼出し未移行、温度/CI/target/実機未検証。

次回: #229 温度品質付きpreflight、#228候補との比較・CI・target cycle、owner確定・backlogと最低観測頻度・延期取消、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [230 温度品質付きgyro履歴の1走査preflight](230_clone_thermal_gyro_preflight.md): g++通常/ASan+UBSan各14200320合成条件、独立oracle一致、88186許可/14112134拒否（strict温度44474）、overflow/gap/epoch/全区間品質維持、PC784B維持、最大60→45訪問（理論）。#228-230 CI登録、新CI/実owner/target/実機未検証。

次回: #228の候補を新温度・非温度preflightへ移行して同条件比較、target cycle/WCET、owner確定・backlogと最低観測頻度、IMU事前積分、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [231 温度/非温度preflightの再伝播予算比較](231_pose_visual_replay_preflight.md): g++通常/ASan+UBSan各26880条件・80640 attempt、同一cost旧/新全一致、棄却live不変、半preCost仮定819→931採用は全てゼロ長、非ゼロ35→35、strict温度112棄却、CI登録。実owner/target/実機未検証。

次回: 非ゼロ再伝播のtarget cycle/WCET・IMU事前積分（3D回転/バイアス/共分散）、owner確定・backlogと最低観測頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [232 SO(3) prefixとbias Jacobianによる名目再伝播](232_gyro_prefix_bias.md): V8合成1800範囲・7200 bias比較PASS、固定bias最大1.46e-14deg、200Hz/±20rad/s/db0.5でRMSE1.114→0.001082deg、prefix832B理論。query指数最大15→3だが別構築では総指数150→230/s、D再利用・J費用・FP32/共分散/実機未検証。

次回: #232 FP32長時間prefix差分・ring wrap/rebase、D再利用とtarget cycle、共分散・owner確定・backlogと最低観測頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [233 FP32 prefix長時間差分・ring wrapと再基準化](233_gyro_prefix_fp32.md): V8格納FP32モデル432万静止tick・30843 3D比較PASS、200Hz/1h/15区間/db0.5数値誤差0.05036deg、B256の60s J最大誤差1.956e-5→5.401e-7s (200Hz)、境界fallback3.39/3.07%、純FP32/C++/CI/実機未検証。

次回: #233 旧block終端bridgeで境界fallback削減、部分端点/epoch/ring wrap、D再利用/純FP32/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [234 旧block終端bridgeによる境界再積分削減](234_gyro_prefix_bridge.md): V8格納FP32合成32901正常query（境界22062）、134403 checks PASS、境界最大15→2個別指数（共通bias補正除外、raw再計算対照）、52B payload追加、gap/tag/上書き負例。純FP32/C++/CI/実機未検証。

次回: #234 純FP32 C++・実history preflight・D再利用/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [235 FP32右Jacobianの小角係数安定化](235_gyro_jr_fp32.md): x86_64 g++通常/ASan+UBSan各200025評価PASS、級数閾値0.001→0.2radで係数起因Jr最大Frobenius誤差4.127e-5→2.086e-7、永続RAM/画像追加0B理論。全bridge/実history/CI/target/実機未検証。

次回: #235級数候補を純FP32 C++ bridge全体へ、実history preflight・D再利用/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [236 純FP32 prefix/bridge核のC++標本端点検証](236_gyro_bridge_fp32.md): g++通常/ASan+UBSan各575370正常query（境界117750）、最大一次補正数値差5.163e-5deg、変更bias直接積分との差最大0.01381deg、PC ring1084B、維持費損益分岐。部分端点・実history/温度/epoch/CI/target/実機未検証。

次回: 同一物理遅延の履歴容量・演算予算、D共有とJ維持費/target cycle、実history preflight・部分端点・gap/epoch/温度・共分散、owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [237 同一100ms遅延の固定block事前積分](237_gyro_block_lag.md): V8 FP64合成3483正常query・6797棄却検査PASS、200/1000Hzで25/125区間容量（dt±20%仮定）、K8/1kHz追加理論RAM 7560→1072B、部分端点・block wrap、変更bias一次近似差も評価。実C++/温度/epoch/covariance/CI/target/実機未検証。

次回: #237 純FP32 C++固定容量blockと実history preflight、D共有・J維持費/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [238 固定容量FP32 block事前積分・部分端点とgap](238_gyro_block_fp32.md): g++通常/ASan+UBSan各7086 query（5115正常/1971 gap棄却）、最大名目差4.775e-5deg、一次補正数値差4.383e-5deg、1kHz/K8 PC全体5584B（raw4500B、追加1084B）、最大8 step/20 compose。既存history契約との差・BMM150公式記載差も確認。実history/温度/共分散/CI/target/実機未検証。

次回: #238 時刻→ID索引・gap/温度品質のblock要約と実history preflight契約、D共有とJ維持費/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機revision確認。基本方針は変更しない。

- [239 時刻索引とblock品質要約のpreflight短縮](239_gyro_block_quality.md): V8合成62343 query+2境界assertでstatus/count/quality一致、1kHz/K8/100ms正常latest訪問124.90→26.57（cycle非実測）、品質追加288B理論、bad blockは順次fallback。C++/実history push契約/CI/target/実機未検証。

次回: #239 同一入力binary-only/要約比較・固定容量C++11と実historyの温度/gap/epoch/uint64接続、D共有とJ維持費/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [240 同一入力binary-only対block品質管理](240_gyro_block_quality_ablation.md): V8合成25183 query、75549 block比較一致、uint64高位時刻・3軸FP32モデル、1kHz/K8/100ms binary-only 107.41→26.51訪問（cycle非実測）。公式V1B BMM150削除確認。C++/CI/target/実機未検証。

次回: 実history binary-only C++11と同一入力比較、温度rebase/epoch、block維持費とD共有/target cycle、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [241 実gyro履歴binary-only C++11 A/B](241_gyro_binary_history_cpp.md): g++通常/ASan+UBSan各962841 query、非温度/温度preflight・advance・652786 callback試行bit一致、rebase/高位時刻/overflow、PC400/784B維持。実16標本のみ、長履歴理論、CI/target/実機未検証。

次回: 短長区間target cycle/WCET、長履歴容量・D共有/J維持費・共分散・owner確定/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [242 名目増分・既存FのA/B共用](242_gyro_shared_increment.md): V8合成44800 step/4800 block、shared最大q 4.136e-5deg/J 3.987e-8s、区間分割・bias不一致反例、hit率損益条件。C++/target/CI/実機未検証。

次回: 実atomic D/F取り出し・cache staging・温度history/固定bias一致・hit率/target cycle、共分散時間block、owner確定/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [243 時間方向共分散事前積分・Q合成](243_gyro_temporal_covariance.md): #242 CI success、V8合成1800試験/16800 step PASS、block P相対最大3.862e-7、Q相対最大3.962e-7、単純Q加算・逆順・途中観測反例、K8維持費と再利用損益試算。C++/CI/target/実機未検証。

次回: #242実atomic D/F取得・cache stage・温度history/固定bias hit率、#243特異clone/観測境界/C++、cycle/WCET、owner確定/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [244 時間block共分散の特異clone・弱分散](244_gyro_temporal_psd.md): V8合成4320試験/40320 step PASS、strict PD棄却3540、block正規化最小固有値-2.508e-7、相対P最大3.407e-7、ゼロ雑音・完全相関・弱分散。C++/CI/target/実機未検証。

次回: #242実atomic D/F取得・cache stage、#243/#244 C++・弱方向innovation/観測境界、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [245 時間block後の弱い相対姿勢innovationと桁落ち](245_gyro_relative_innovation.md): V8単軸432条件/13824 step/1296観測、正分散消失 絶対逐次276/絶対block206/相対0、ゲート不一致272/140/0 (2592入力)、相対S最大1.342e-6。3D/実Joseph/C++/CI/target/実機未検証。

次回: 3D相対誤差座標/gauge・観測/reset/clone境界、#242実atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [246 3D相対誤差座標と弱方向innovation](246_gyro_relative_covariance_3d.md): V8合成216条件/6912 step/1296 gate PASS、正分散非正対角 絶対91/相対0、S Cholesky失敗144/0、gate不一致196/0、相対S最大9.167e-7。3D相関・zero noise・単純差gauge反例。実Joseph/reset/C++/CI/target/実機未検証。

次回: 12状態遅延clone・非零注入resetと弱分散/gauge輸送、参照切替・実Joseph、#242実atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [247 12状態相対誤差resetの差分ヤコビアン](247_gyro_relative_reset.md): V8合成1920条件/3840対 PASS、直接差の相対共分散誤差1%超799件→差分級数0件、C相対最大2.079e-7、非零注入輸送・零delta厳密保持。実Joseph/参照昇格/C++/CI/target/実機未検証。

次回: 相対Josephと遅延clone/参照昇格・delta取得・gauge輸送、#242 atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [248 遅延cloneの入れ子相対誤差と参照昇格](248_gyro_nested_promotion.md): V8合成1296条件PASS、非零lag相対P誤差1%超 648→0、zero lag破損 216→0、rank1–3 Joseph/reset/9状態昇格、追加画像0B。実IMU連続/実Joseph C++/CI/target/実機未検証。

次回: #248 連続clone→観測→昇格、NIS/絶対注入上限・gauge輸送・拒否不変性、#242 atomic D/F・#243/#244 C++、cycle/WCET、owner/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [249 入れ子相対誤差の連続観測・棄却・絶対注入上限（単軸）](249_gyro_nested_sequence_scalar.md): V8合成96列/7680観測/460800step、採用6077/NIS棄却672/角度棄却259/invalid672、ゼロlag破損0、相対分散最大誤差3.727e-6、絶対注入上限の反例。3D/C++/CI/target/実機未検証。

次回: 3D連続物理F/Q・NIS/絶対注入・reset/gauge輸送・旧参照復帰とbank契約、#242 atomic D/F・#243/#244 C++、cycle/WCET、owner/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [250 3D入れ子相対誤差の連続伝播・棄却輸送（零注入）](250_gyro_nested_sequence_3d_zero_innovation.md): V8合成24列/192観測/11520step、採用96/NIS棄却48/invalid48、局所6x6相対誤差2.575e-5、gauge差0、ゼロlag維持32/32、N=I棄却復帰反例3.055%。有限注入/C++/CI/target/実機未検証。

次回: 3D有限注入・#247差分reset/絶対注入上限・gauge/重力観測・bank owner、#242 atomic D/F・#243/#244 C++、cycle/WCET、backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [251 3D入れ子相対誤差の連続有限注入・絶対補正ゲート](251_gyro_nested_sequence_3d_finite.md): V8合成24列/288観測/17280step、採用96/NIS48/角度96/invalid48、局所6x6最大相対誤差3.640e-5、採否一致、zero lag32/32。合成残差・小角、閉ループ/gauge/C++/CI/target/実機未検証。

次回: 真値残差・bias feedback・現実的補正上限・重力/gauge/NEES、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [252 真値相対回転残差とgyro bias feedback](252_gyro_nested_closed_loop.md): V8合成12列/720観測/43200step、姿勢RMSE IMU 9.3473→融合 2.9546deg、最終bias RMSE 0.005746rad/s、採否一致。合成/名目double、重力/NEES/C++/CI/target/実機未検証。

次回: 重力観測・全体gauge/NEES、純FP32 C++・実画像/同期、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [253 相対誤差9状態の重力観測ヤコビアンとV1B仕様更新](253_gyro_relative_gravity_jacobian.md): V8線形合成72条件/18432標本PASS、tilt RMSE 5.205→0.324deg（参照項なし5.531）、NIS超過922対16039、yaw gauge Hn≈0、FP32模擬tilt P相対差1.935e-5。公式2026-12-29 V1B BMM150削除。閉ループ/reset/C++/CI/target/実機未検証。

次回: #252へのrank2重力・reset・全体yaw gauge/NEES、40ms遅延の共通乱数比較、V1B磁気欠測監査、純FP32 C++・実画像/同期、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [254 閉ループ相対誤差へのrank2重力統合・数値基準未達](254_gyro_nested_gravity_loop.md): V8合成24列/1440視覚/86400step、重力688/720採用、tilt 1.351→0.115deg、全姿勢 1.771→3.126deg、旧FP32数値基準2項未達、採用保留。C++/CI/target/実機未検証。

次回: yaw整列・gauge輸送/NEES・初期共通yaw分散と複数seed、FP32誤差原因、clone中重力/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [255 重力統合後yaw誤差・初期gauge分散・reset輸送診断](255_gyro_nested_yaw_diagnostics.md): V8合成20列/1200視覚/24000step、seed0大分散のyaw整列後1.578→2.344deg悪化、小分散で重力あり2.874→0.319deg、seed1 6.603→0.326deg。大分散旧FP32基準未達、小分散内、重力reset gauge残差最大3.387e-3。初期真値一致の感度試験、採用保留。C++/CI/target/実機未検証。

次回: gauge固定と物理初期方位拘束の区別・reset gauge輸送制約候補・観測可能成分NEES・初期yawずれ/複数seed/1kHz/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [256 rank-one gauge輸送制約の閉ループA/B](256_gyro_nested_gauge_transport.md): V8合成40列/2400視覚/48000step、seed0大分散重力あり姿勢2.874→0.319deg、seed1 6.603→0.327deg、FP64 reset gauge残差0.00730597→3.37661e-16、大分散旧FP32基準未達継続。採用保留、C++/CI/target/実機未検証。

次回: 独立共通yaw分散分離・観測可能成分NEES・初期yawずれ/複数seed/1kHz/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [257 独立共通yaw分散の分離とFP32閉ループA/B](257_gyro_nested_gauge_split.md): V8合成40列/2400視覚/48000step、FP64復元最大P差1.11196e-15、局所FP32 P差1.54340e-3→1.45364e-5、姿勢FP32差2.49839e-3→4.65525e-6deg、旧閾値分離側両PASS。採用保留、NEES/C++/CI/target/実機未検証。

次回: 初期yawずれ・観測可能NEES・初期誤差抽選/複数seed/1kHz/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [258 有限yaw gaugeを除いた8自由度NEES診断](258_gyro_gauge_quotient_nees.md): V8 FP64合成8条件/32768標本PASS、平均NEES 7.977 (期待8)、yaw sigma2radで単純log射影13.498/超過22.607%対商座標7.977/5.322%、共分散投影差最大3.479e-16。評価器単体、閉ループ/rank/FP32/C++/CI/target/実機未検証。

次回: #257閉ループへ#258評価器接続・特異rank/初期yawずれ/初期tilt・bias抽選/独立seed/1kHz/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [259 特異商座標のrank-aware NEES診断](259_gyro_gauge_rank_nees.md): V8合成45056標本・null反例6 PASS、zero-lag rank5/全零、FP32弱分散1e-8でrank未確定、負固有値棄却。診断のみ、閉ループ/純FP32/C++/CI/target/実機未検証。

次回: #257閉ループへ#258/#259診断接続・構造rank/初期yawずれ/初期tilt・bias抽選/独立seed/1kHz/並進外乱、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [260 閉ループ商座標NEESと構造rankの初回Monte Carlo](260_gyro_nested_closed_nees.md): V8合成96軌跡/38400伝播、固定時刻FP64/FP32評価、yaw誤差不変最大1.657e-12、採否不一致0。診断構造PASS、統計整合性の合否保留。C++/CI/target/実機未検証。

次回: rank別独立標本拡大・ゲート無効対照・離散化誤差、1kHz/長時間/並進外乱、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [261 NISゲートの有無と閉ループNEES標本拡大](261_gyro_nested_nees_gate_ablation.md): V8合成1024軌跡/409600伝播、各遅延256 seed、NEES比 on 1.121–1.210→off 1.051–1.094、診断全有効・採否不一致0、ゲート無効は対照のみ。C++/CI/target/実機未検証。

次回: 離散生成器に一致したJ diag(q) J^T dtと対角QのA/B、別seed/ゲート個別比較、1kHz/長時間/並進外乱、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [262 区間一定ジャイロ雑音の離散QヤコビアンA/B](262_gyro_nested_discrete_q_ablation.md): V8合成512軌跡/204800伝播、64新seed/遅延/腕、右Jと対角QのNEES比最大差1.587e-5、構造検査PASS。C++/CI/target/実機未検証。

次回: 視覚/重力ゲート個別A/B、初期分布/観測ヤコビアン監査、1kHz/高速回転/長時間/並進外乱、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [263 視覚・重力NISゲートの個別A/B](263_gyro_nested_sensor_gate_ablation.md): V8合成512軌跡/204800伝播、各遅延64 seed/腕、重力ゲート解除で1s参照傾斜RMSE 0.7325→0.1581deg(0ms)、0.6906→0.1532deg(40ms)、ゲート前/採用NIS分離、構造PASS。採用保留、C++/CI/target/実機未検証。

次回: 重力棄却連鎖・seed別誤差分位点/初期分布・並進外乱注入と再捕捉候補、1kHz/高速回転/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [264 重力NIS連続棄却と少数軌跡のRMSE感度](264_gyro_nested_gravity_streak_audit.md): V8合成256軌跡/102400伝播、#263同一seed。trial43全10棄却、1s参照tilt 5.691→0.055deg(0ms)、5.305→0.083deg(40ms)、上位3件の二乗誤差比94–95%。診断PASS、等ノルム並進外乱反例、採用保留。独立seed/C++/CI/target/実機未検証。

次回: 独立seed・初期tilt分散スイープ、並進外乱（等ノルム含む）と限定再捕捉候補A/B、1kHz/高速回転/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [265 重力再捕捉の単軸A/Bと等ノルム外乱](265_gyro_gravity_reacquisition_scalar.md): V8合成9216軌跡/5529600伝播、clean sd=.06 RMSE 2.9762→0.0735deg、等ノルム5deg sd=.03 RMSE 0.8507→4.9936deg、限定救済の外乱誤採用を確認、構造PASS。単軸・採用保留、3D/C++/CI/target/実機未検証。

次回: 独立静止条件付き再捕捉/劣化フラグ・外乱解除後の回復、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [266 独立静止証拠の時間相関と重力再捕捉・鮮度フラグ](266_gyro_gravity_evidence_reacquisition.md): V8合成18432軌跡/18432000伝播/921600観測、930507 checks PASS。sd=.03等ノルム持続外乱でiid5/burst5救済誤採用3/21軌跡、oracle救済0でもsd=.06汚染通常採用610、鮮度flag単独は精度保証不可。採用保留、3D/C++/CI/target/実機未検証。

次回: moving/unknown/stationary三値証拠で通常重力更新もA/B、TTL・遅延・相関誤判定/品質誤陰性、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [267 三値静止証拠と重力通常更新のTTL A/B](267_gyro_gravity_evidence_ttl.md): V8合成55296軌跡/55296000伝播、5579331 checks PASS。ideal/0ms持続外乱の通常含む汚染採用 rescue-only 1542→tri 72、500ms遅延/TTL300ms strict正常採用0、古い証拠と可用性のトレードオフ。採用保留、3D/C++/CI/target/実機未検証。

次回: 3D回転と並進の証拠契約・露光時刻/順序逆転/epoch・既存特徴共用、1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [268 重力証拠の撮影区間・順序・epoch契約](268_gyro_gravity_evidence_window.md): V8合成9216走行/737280判定、1278868 checks PASS。pulse基礎100ms外乱中S arrival2044→end744→whole213/6144、正常S4361→2898→1489/14336。旧epoch・逆順受理0、300ms whole正常S0。合成証拠のみ、採用保留、C++/CI/target/実機未検証。

次回: #267非同期接続・実姿勢誤差、独立Sなしfallback/信頼性、露光時計変換/実特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [269 非同期重力証拠と単軸フィルタの接続・確認継続](269_gyro_gravity_async_fusion.md): V8合成41472軌跡/33177600伝播/1658880更新、3922677 checks PASS。clean sd=.06/100ms whole救済0/RMSE2.915→history45/0.852deg、persistent sd=.03/burst history誤救済3/peak p95 0.396→4.385deg。採用保留、単軸代理、3D/C++/CI/target/実機未検証。

次回: 確認窓の時間カバレッジ/初期静止保証と運用中救済の分離・独立Sなし信頼性、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [270 重力再捕捉の確認窓カバレッジと鮮度](270_gyro_gravity_coverage.md): V8合成55296軌跡/44236800伝播、3539914 checks PASS。clean sd=.06/100ms、窓100 count RMSE1.056→contiguous3.207deg、窓200 contiguous2.376deg。persistent burst窓100 count汚染救済6→contiguous0、peak p95 5.145→0.385deg。連続窓と鮮度の必要条件 P+D<=TTL。採用保留、C++/CI/target/実機未検証。

次回: 起動時静止保証と初期化/運用救済の分離・独立Sなし信頼性、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [271 起動時静止初期化と運用中再捕捉の分離](271_gyro_gravity_boot_init.md): V8合成18432軌跡/14745600伝播、14771716 checks PASS。clean correct 初期化で4s RMSE2.819→0.215deg、起動時等ノルム外乱の偽保証で外乱解除後も5.016deg/全20480棄却、白色平均Pの初期NEES166.817。既存#012明示操作を維持、初期化出所と現在品質を分離。採用保留、C++/CI/target/実機未検証。

次回: 外部許可の区間・epoch/一回消費契約と既存RestWindow/AsyncTiltの照合、初期P/系統誤差モデル・外乱解除後回復、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [272 静止初期化の区間付き一回消費許可](272_gyro_boot_permit_contract.md): V8合成103680条件/311070 checks PASS、受信のみ代理の契約外許可21376→0、候補の物理的偽保証許可112（真の静止は保証不可）。40B概算、採用保留、C++/CI/target/実機未検証。

次回: RestWindow/AsyncTiltとのC++11接続・両ストリーム時刻/取消競合・出所と現在品質/初期P、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [273 静止初期化の両ストリーム実span・C++11接続](273_rest_window_dual_span.md): g++14.2 C++11 O2/ASan/UBSan合成235条件PASS、従来accel実span不足ready195→候補0、ready235→162、最大不足28ms/追加待ち30ms、AsyncTilt接続162成功、PC追加状態0B。既存feed/main動作維持、外部許可統合/CI/target/実機未検証。

次回: #272許可契約とfeedCovered接続、適用時刻/取消競合/epoch/seq・出所と現在品質/初期P、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [274 外部静止許可とRestWindow/AsyncTiltのC++11接続](274_boot_permit_cpp_integration.md): g++14.2 C++11 O2/ASan/UBSan 1200条件PASS、適用178/拒否1022、旧key probe240条件、拒否時姿勢/出所変更0、PC BootPermit176B (RestWindow置換+88B)、適用一時AsyncTilt104B。単一owner合成時刻、採用保留、main動作維持、CI/target/実機未検証。

次回: 公開時刻WCET余裕・owner queue/取消順・出所と現在品質のsnapshot・期限切れpending解放、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [275 静止初期化の公開期限・WCET余裕と期限切れ解放](275_boot_permit_publish_budget.md): V8合成50040条件/146974 checks PASS、bounded entry違反2817→reserve/late 0、late誤拒否1043→395、tail超過ではlate違反720。期限切れ述語のみ、C++/CI/target/実機未検証。

次回: prepare/commit C++候補・期限切れ解放/新seq・owner取消順/原子的snapshot・tail実機計測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [276 公開期限・期限切れ判定のC++11独立カーネル](276_boot_deadline_cpp.md): g++14.2 C++11 O2/ASan/UBSan PASS、10936期限/816失効oracle比較、開始時のみ違反1104（tail超過含む）、late tail<=20us違反0、tail超過6、追加永続0B。独立ヘルパー、BootPermit接続/CI/target/実機未検証。

次回: opt-in applyTimed/expire接続・新seq/取消順/時計逆行/原子的snapshot・tail実機計測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [277 BootPermitの公開直前再判定とkey付き期限解放](277_boot_permit_timed_cpp.md): g++14.2 C++11 O2/ASan/UBSan PASS、810適用/6期限解放条件、成功197/拒否613（late115、うち逆行52）、仮定tail内成功全件fresh、旧key・seq再使用拒否、PC追加永続0B。旧apply/main維持、owner並行/旧回帰/CI/target/実機未検証。

次回: owner取消・期限通知順序/原子的snapshot・初期化出所と現在品質/全イベント時計単調性・tail実機計測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [278 BootPermitの公開時刻逆行と連続性watermark](278_boot_permit_publish_watermark.md): 実5ヘッダーblob一致、g++通常/ASan+UBSan各2412合成条件PASS、期限内2352成功中1797時刻逆行（最大19ms）、同一連続区間guardで逆行0/成功555、拒否時状態・出所保持。実owner/再伝播/CI/target/実機未検証。

次回: 同一連続区間の公開・内部watermark/明示resetのowner API、遅延適用時の再伝播と期限・取消順序/同期snapshot、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [279 BootPermit再伝播の非同期IMUイベント保存契約](279_boot_replay_event_contract.md): 実AsyncTilt/Tilt blob一致、g++通常/ASan+UBSan各5760条件PASS、false accel6952中4186時刻進行、全event再生不一致0、trueのみ時刻686/最大姿勢差1.730deg、gyroのみ1380/3.130deg。PC event24B、最大28件672B。BootPermit統合/CI/target/実機未検証。

次回: 固定長ownerイベント履歴・候補準備/再伝播/期限再検査・欠落/overflow/epoch/取消/同期snapshot・出所と現在品質、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [280 BootPermit再伝播の固定長イベント境界・欠落検出](280_boot_event_ring_contract.md): V8合成109152区間/804365 checks PASS、許可26352/拒否82800、等時刻開始境界12669件、連番/独立owner末尾/epoch/overflow検査。32slot 800〜1056B概算＋cursor、C++/CI/target/実機未検証。

次回: 固定長C++11・実AsyncTilt再生・入口gap/独立watermark・BootPermit期限/取消/同期snapshot・出所と現在品質、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [281 固定長IMUイベントリングのC++11実装・実AsyncTilt再生](281_boot_event_ring_cpp.md): g++14.2 C++11 O2/ASan+UBSan各109152区間PASS、許可26352全q成分/時刻/補正回数一致、拒否82800状態保持、入口gap/未来時刻/overflow/20ms超gyro gap検査。PC ring32=1072B/ring64=2096B、候補104B。単一owner、採用保留、CI/target/実機未検証。

次回: 候補と開始cursorの一体化、独立owner watermark・入口gap生成、BootPermit期限/取消/連続状態公開/同期snapshot・出所と現在品質、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [282 初期化seedとイベント境界の一体化・独立owner watermark](282_boot_seed_cut_owner.md): V8合成4320条件、観測可能oracle不一致0、時刻のみ60/128不一致、ring末尾代用128誤許可、seed未結合256誤許可、未報告入口欠測128許可。追加33Bフィールド概算、C++/CI/target/実機未検証。

次回: owner限定seed/cursor一体型C++・batch境界/独立末尾/入口gap/期限・取消・連続状態公開/同期snapshot、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [283 BootPermitと固定長IMU再伝播のowner限定C++11統合](283_boot_replay_owner_cpp.md): g++14.2 C++11 O2/ASan+UBSan各2072条件PASS、許可128件逐次状態一致、拒否1944件live/出所維持、旧key/再開始/連番境界PASS。PC owner32=1440B/64=2464B、ring+permit比192B増。単一owner・外部watermark/tail契約、CI/target/実機未検証。

次回: owner内watermark・同期snapshot、batch境界/入口gap世代・FIFO実装、期限tail計測/旧回帰、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [284 BootReplayOwnerの同期snapshot公開・lock待ちと期限境界](284_boot_publish_lock_deadline.md): V8合成25200条件/135 reset/100038 checks PASS、tail予約内12600条件の取得前判定違反693→取得後0、予約超過では違反405。取得後再判定＋owner watermark/epoch案、C++/実並行/CI/target/実機未検証。

次回: prepare/commit C++・同期snapshotと通常/invalid/resetのwatermark一体管理・lock tail計測/旧回帰、batch境界/FIFO欠測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [285 期限付きsnapshot mailboxのC++11候補と並行読取試験](285_boot_timed_mailbox_cpp.md): g++14.2 C++11 O2/ASan+UBSan/TSan PASS、6720合成条件受理384/拒否6336、oracle不一致0、1writer/2reader 200000読取試行/整合性違反0、PC mailbox104B（48B値+40B mutex+16B管理）。独立候補、実owner commit/target/CI/実機未検証。

次回: BootReplayOwner prepare/commitとmailboxの原子性・permit消費/取消/等時刻順序/通常未来時刻・reset競合、lock tail計測/旧回帰、batch境界/FIFO欠測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [286 owner/mailbox commit境界・一回性契約](286_boot_owner_mailbox_transaction.md): V8合成10080条件、guarded oracle不一致0、reject時状態変更0、live先行拒否時変更902、mailbox単独誤許可1444、等時刻旧候補82。revision追加16B概算。C++/CI/target/実機未検証。

次回: owner prepare/commit C++・revision/取消/通常未来時刻/reset/overflow・lock tail計測/旧回帰・高周期成功率、batch境界/FIFO欠測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [287 高周期IMU入力によるrevision競合・owner直列化の待ち時間](287_boot_revision_phase_sweep.md): V8合成68000位相条件/136024検査PASS、1kHz+400Hz/500us optimistic40%、Q2容量100%・Q4/250us待ち条件73.6%、1ms optimistic0%。周期・空queue・独立位相仮定、C++/CI/target/実機未検証。

次回: owner prepare/commit C++・取消の線形化・queue drain/jitter/batch/overflow・lock tail計測、FIFO欠測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [288 owner直列化の入力batch・queue drain・観測鮮度](288_boot_queue_drain.md): V8合成36000条件/344493検査PASS、無限容量FCFS oracle一致、容量と観測鮮度を分離、1.4kevent/sでC=50/150/300usは2core負荷3.5/10.5/21%仮定。C++/CI/target/実機未検証。

次回: owner prepare/commit C++・独立gap/取消世代線形化・実FIFO ODR/遅延・WCET計測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [289 満杯queueの独立gap/取消公開フェンス](289_boot_gap_cancel_fence.md): V8合成28800条件/28832 checks PASS、同一queue/独立precheck/commit再照合の誤公開7208/4560/0、末尾欠落代理450/180/0、ACK盲目clear24→0。C++/実並行/CI/target/実機未検証。

次回: owner prepare/commit C++・独立gap/取消/ACK世代・旧epoch/上限/品質失効・実FIFO ODR/時刻・WCET計測、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [290 独立gap/取消フェンスのC++11候補](290_boot_gap_fence_cpp.md): g++14.2 C++11 O2/ASan+UBSan各5760条件PASS、許可2700/拒否3060、実2thread競合各1000、旧ACK/key/epoch・世代飽和拒否。PC gate80B（mutex40B）/token24B。独立候補、実owner/期限/品質/TSan/CI/target/実機未検証。

次回: owner prepare/commit C++・単一lockでの通常/初期化snapshot・品質失効・旧queue隔離・実FIFO ODR/時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [291 単一lockの姿勢状態・公開値・欠測失効境界](291_boot_atomic_state_cpp.md): g++14.2 C++11 O2/ASan+UBSan各1344条件PASS、許可48/拒否1296、通常commit/gap実2thread競合各500後の有効残存0、旧key付替/ACK後旧候補/逆行拒否。PC box248B（模擬State104B/Value48B/mutex40B）、stamp32B。実owner/AsyncTilt接続・CI/target/実機未検証。

次回: 実owner private prepareと単一lock commit・同一推定state/value・permit/key/期限結合・旧queue隔離/ACK・reader/飽和回帰・実FIFO ODR/時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [292 実AsyncTiltの原子的公開値・状態/gyro二重鮮度](292_boot_pose_dual_freshness.md): g++14.2 C++11 O2/ASan+UBSan各46494読取条件PASS、state時刻のみ誤許可8424→二重鮮度0（20ms gyro条件1753→0）、通常commit861中210が既にgyro失効。実AsyncTilt104B/Value40B/box240B、追加clock/lockなし。read候補のみ、commit修正/実owner/並行/CI/target/実機未検証。

次回: 通常commitのlock内gyro鮮度/期限余裕、実owner private prepare・同一state/value/permit、旧queue隔離/ACK、reader/飽和回帰・実FIFO ODR/時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [293 実AsyncTiltのcommit時二重鮮度・期限余裕・state/value整合性](293_boot_pose_commit_policy.md): g++14.2 C++11 O2/ASan+UBSan各9471条件でnormal/boot oracle一致、normal許可3746/瞬時鮮度拒否5115/tailのみ拒否610、boot許可1535、旧#292 46494条件O2再現。PC box240B増分0、追加clock/lockなし。opt-in候補、実owner/実並行/CI/target/実機未検証。

次回: 実owner private prepare/commit・permit/epoch/cursor/state/value一体化・通常拒否後イベント欠落gap/回復・旧read隔離・FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [294 通常commit拒否後のIMUイベント連続性・有界再生](294_boot_normal_reject_replay.md): V8単軸合成8640条件、oracle一致、再生1356件全角度一致、skip非zero誤差2240/2520（最大3.500deg）、物理欠落4320件拒否。ring8 PC外挿304B。C++/CI/target/実機未検証。

次回: 実owner normal拒否とaccepted cursor一体commit・全event再生/旧revision/epoch/gap/ACK/permit・FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [295 連番正常でも消費できないIMUイベントの厳格再生](295_boot_checked_event_replay.md): g++14.2 C++11 O2/ASan+UBSan各1944条件PASS、正常648逐次一致、NaN/重複4種の旧成功1296→厳格0、拒否時seed保持、PC state104B/ring8=304B増分0。opt-in経路、旧回帰/実owner/CI/target/実機未検証。

次回: accepted cursor/state同一commit・期限拒否と異常gapの型付き分類・#281/#294回帰・旧revision/epoch/ACK/permit・FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [296 厳格IMU再生の拒否理由と遅延観測復旧](296_boot_replay_status.md): g++14.2 C++11 O2/ASan+UBSan各14976条件PASS、7分類oracle/旧bool不一致0、正常248逐次一致、遅延観測でfinal_unavailableから復旧する反例、PC ring8=304B増分0。opt-in、実owner/旧全回帰/CI/target/実機未検証。

次回: accepted cursor/state同一commit・現revision再照合付きgap/期限再試行・#281/#295回帰・旧epoch/ACK/permit・FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [297 姿勢stateとaccepted cursorの同一commit・旧診断の失効防止](297_boot_accepted_cursor_atomic.md): V8合成396条件/方式、分割不整合305→0、誤B commit61→0、旧gap診断30→0（112条件）。追加cursor 8B概算、C++/実並行/CI/target/実機未検証。

次回: 実AsyncTiltのaccepted cursor/state/value原子commit・独立ingress末尾/現stampと対象範囲・期限再試行・#281/#295/#296回帰、FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [298 実AsyncTiltのaccepted cursor同一commit候補](298_boot_cursor_atomic_cpp.md): g++14.2 C++11 O2/ASan+UBSan各2340条件PASS、初回拒否576でstate/cursor保持、時計再設定後逐次基準一致（実時間復旧率ではない）、末尾不一致/履歴消失/gap注入/時計逆行拒否。PC box248B(+8B)、戻り値56B。実owner/実並行/CI/target/実機未検証。

次回: 単調時計下の期限再試行・追加観測、実ownerの独立ingress末尾/boot cut provenance/診断stamp範囲再照合・#281/#295/#296回帰、FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。

- [299 単調時計下の期限拒否・追加観測再生と事前鮮度gate](299_boot_monotonic_retry_budget.md): V8合成31104条件/25275 checks PASS、期限拒否12636の同一観測1404復旧0、新観測11232中4817復旧、gateで再生59778→46782event（許否不変）。条件付きgyroのみ、C++/実owner/CI/target/実機未検証。

次回: 単調時計実AsyncTilt C++・追加gyro/accel・tail可変・上書き/gap/revision・早期gate metadata契約、実owner/独立ingress末尾/boot cut provenance・#281/#295/#296回帰、FIFO物理時刻/WCET、初期P/系統誤差、露光時計/特徴共有・レバーアーム、3D/1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針は変更しない。
