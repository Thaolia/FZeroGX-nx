> Version française : [FINDINGS.fr.md](FINDINGS.fr.md)

# What blocks a native port — probe findings (decomp `016f811a4`, 2026-12-29)

Raw numbers: [probe_016f811a4.md](reports/probe_016f811a4.md), with src/compat:
[probe_compat_016f811a4.md](reports/probe_compat_016f811a4.md) (previous runs: [probe_ba799e318.md](reports/probe_ba799e318.md), [probe_compat_ba799e318.md](reports/probe_compat_ba799e318.md), [probe_572c1dec7.md](reports/probe_572c1dec7.md), [probe_compat_572c1dec7.md](reports/probe_compat_572c1dec7.md), [probe_d7054f7dd.md](reports/probe_d7054f7dd.md), [probe_compat_d7054f7dd.md](reports/probe_compat_d7054f7dd.md), [probe_d6e47122c.md](reports/probe_d6e47122c.md), [probe_compat_d6e47122c.md](reports/probe_compat_d6e47122c.md), [probe_537217cfe.md](reports/probe_537217cfe.md), [probe_compat_537217cfe.md](reports/probe_compat_537217cfe.md), [probe_2cd8f17bc.md](reports/probe_2cd8f17bc.md), [probe_compat_2cd8f17bc.md](reports/probe_compat_2cd8f17bc.md), [probe_69f61a34d.md](reports/probe_69f61a34d.md), [probe_compat_69f61a34d.md](reports/probe_compat_69f61a34d.md), [probe_e918c15a7.md](reports/probe_e918c15a7.md), [probe_compat_e918c15a7.md](reports/probe_compat_e918c15a7.md), [probe_818ad51fc.md](reports/probe_818ad51fc.md), [probe_compat_818ad51fc.md](reports/probe_compat_818ad51fc.md), [probe_42d454bf0.md](reports/probe_42d454bf0.md), [probe_compat_42d454bf0.md](reports/probe_compat_42d454bf0.md), [probe_fbc5b3c4b.md](reports/probe_fbc5b3c4b.md), [probe_compat_fbc5b3c4b.md](reports/probe_compat_fbc5b3c4b.md), [probe_0f9133b65.md](reports/probe_0f9133b65.md), [probe_compat_0f9133b65.md](reports/probe_compat_0f9133b65.md), [probe_85cdaeea0.md](reports/probe_85cdaeea0.md), [probe_compat_85cdaeea0.md](reports/probe_compat_85cdaeea0.md), [probe_047814407.md](reports/probe_047814407.md), [probe_compat_047814407.md](reports/probe_compat_047814407.md), [probe_b1272836e.md](reports/probe_b1272836e.md), [probe_compat_b1272836e.md](reports/probe_compat_b1272836e.md), [probe_db735dc8e.md](reports/probe_db735dc8e.md), [probe_compat_db735dc8e.md](reports/probe_compat_db735dc8e.md), [probe_a980f8503.md](reports/probe_a980f8503.md), [probe_compat_a980f8503.md](reports/probe_compat_a980f8503.md), [probe_2a82aac14.md](reports/probe_2a82aac14.md), [probe_compat_2a82aac14.md](reports/probe_compat_2a82aac14.md), [probe_9e803249d.md](reports/probe_9e803249d.md), [probe_compat_9e803249d.md](reports/probe_compat_9e803249d.md), [probe_22d7b12f8.md](reports/probe_22d7b12f8.md), [probe_compat_22d7b12f8.md](reports/probe_compat_22d7b12f8.md), [probe_fdd1b514c.md](reports/probe_fdd1b514c.md), [probe_compat_fdd1b514c.md](reports/probe_compat_fdd1b514c.md), [probe_919588c0a.md](reports/probe_919588c0a.md), [probe_compat_919588c0a.md](reports/probe_compat_919588c0a.md), [probe_3443539d8.md](reports/probe_3443539d8.md), [probe_compat_3443539d8.md](reports/probe_compat_3443539d8.md), [probe_a945a2e00.md](reports/probe_a945a2e00.md), [probe_compat_a945a2e00.md](reports/probe_compat_a945a2e00.md), [probe_fdc843ae4.md](reports/probe_fdc843ae4.md), [probe_compat_fdc843ae4.md](reports/probe_compat_fdc843ae4.md), [probe_55c51fd49.md](reports/probe_55c51fd49.md), [probe_compat_55c51fd49.md](reports/probe_compat_55c51fd49.md), [probe_e774068e2.md](reports/probe_e774068e2.md), [probe_compat_e774068e2.md](reports/probe_compat_e774068e2.md), [probe_1e7d3acd8.md](reports/probe_1e7d3acd8.md), [probe_compat_1e7d3acd8.md](reports/probe_compat_1e7d3acd8.md), [probe_4a92599a1.md](reports/probe_4a92599a1.md), [probe_compat_4a92599a1.md](reports/probe_compat_4a92599a1.md), [probe_48de627c9.md](reports/probe_48de627c9.md), [probe_compat_48de627c9.md](reports/probe_compat_48de627c9.md), [probe_4e6283bd7.md](reports/probe_4e6283bd7.md), [probe_compat_4e6283bd7.md](reports/probe_compat_4e6283bd7.md), [probe_c3485e8a0.md](reports/probe_c3485e8a0.md), [probe_compat_c3485e8a0.md](reports/probe_compat_c3485e8a0.md), [probe_a731bc4e0.md](reports/probe_a731bc4e0.md), [probe_compat_a731bc4e0.md](reports/probe_compat_a731bc4e0.md), [probe_e86c72736.md](reports/probe_e86c72736.md), [probe_compat_e86c72736.md](reports/probe_compat_e86c72736.md), [probe_8f532c4e3.md](reports/probe_8f532c4e3.md), [probe_compat_8f532c4e3.md](reports/probe_compat_8f532c4e3.md), [probe_dfc444cd2.md](reports/probe_dfc444cd2.md), [probe_compat_dfc444cd2.md](reports/probe_compat_dfc444cd2.md), [probe_c6584438c.md](reports/probe_c6584438c.md), [probe_compat_c6584438c.md](reports/probe_compat_c6584438c.md), [probe_23b315e8b.md](reports/probe_23b315e8b.md), [probe_compat_23b315e8b.md](reports/probe_compat_23b315e8b.md), [probe_9ca80445e.md](reports/probe_9ca80445e.md), [probe_compat_9ca80445e.md](reports/probe_compat_9ca80445e.md), [probe_b34ee6931.md](reports/probe_b34ee6931.md), [probe_compat_b34ee6931.md](reports/probe_compat_b34ee6931.md), [probe_4dc02337c.md](reports/probe_4dc02337c.md), [probe_compat_4dc02337c.md](reports/probe_compat_4dc02337c.md), [probe_cd3251674.md](reports/probe_cd3251674.md), [probe_compat_cd3251674.md](reports/probe_compat_cd3251674.md), [probe_9d0c8d954.md](reports/probe_9d0c8d954.md), [probe_compat_9d0c8d954.md](reports/probe_compat_9d0c8d954.md), [probe_db0e9e879.md](reports/probe_db0e9e879.md), [probe_compat_db0e9e879.md](reports/probe_compat_db0e9e879.md), [probe_e72c1fb03.md](reports/probe_e72c1fb03.md), [probe_compat_e72c1fb03.md](reports/probe_compat_e72c1fb03.md), [probe_8556d5ac3.md](reports/probe_8556d5ac3.md), [probe_compat_8556d5ac3.md](reports/probe_compat_8556d5ac3.md), [probe_d9a66023c.md](reports/probe_d9a66023c.md), [probe_compat_d9a66023c.md](reports/probe_compat_d9a66023c.md), [probe_e6adb411a.md](reports/probe_e6adb411a.md), [probe_compat_e6adb411a.md](reports/probe_compat_e6adb411a.md), [probe_0d2b25352.md](reports/probe_0d2b25352.md), [probe_compat_0d2b25352.md](reports/probe_compat_0d2b25352.md), [probe_9466f1375.md](reports/probe_9466f1375.md), [probe_compat_9466f1375.md](reports/probe_compat_9466f1375.md), [probe_f0e1b64db.md](reports/probe_f0e1b64db.md), [probe_compat_f0e1b64db.md](reports/probe_compat_f0e1b64db.md), [probe_a3ffdbce3.md](reports/probe_a3ffdbce3.md), [probe_compat_a3ffdbce3.md](reports/probe_compat_a3ffdbce3.md), [probe_5c8f06724.md](reports/probe_5c8f06724.md), [probe_compat_5c8f06724.md](reports/probe_compat_5c8f06724.md), [probe_393435981.md](reports/probe_393435981.md), [probe_compat_393435981.md](reports/probe_compat_393435981.md), [probe_746026a3a.md](reports/probe_746026a3a.md), [probe_compat_746026a3a.md](reports/probe_compat_746026a3a.md), [probe_e58bb25f4.md](reports/probe_e58bb25f4.md), [probe_compat_e58bb25f4.md](reports/probe_compat_e58bb25f4.md), [probe_b0bbc69ae.md](reports/probe_b0bbc69ae.md), [probe_compat_b0bbc69ae.md](reports/probe_compat_b0bbc69ae.md), [probe_5e648b9c5.md](reports/probe_5e648b9c5.md), [probe_compat_5e648b9c5.md](reports/probe_compat_5e648b9c5.md), [probe_e1540c47c.md](reports/probe_e1540c47c.md), [probe_compat_e1540c47c.md](reports/probe_compat_e1540c47c.md), [probe_6412a170a.md](reports/probe_6412a170a.md), [probe_compat_6412a170a.md](reports/probe_compat_6412a170a.md), [probe_3dd44ca44.md](reports/probe_3dd44ca44.md), [probe_compat_3dd44ca44.md](reports/probe_compat_3dd44ca44.md), [probe_5d8b6a715.md](reports/probe_5d8b6a715.md), [probe_compat_5d8b6a715.md](reports/probe_compat_5d8b6a715.md), [probe_08f383034.md](reports/probe_08f383034.md), [probe_compat_08f383034.md](reports/probe_compat_08f383034.md), [probe_76e9d1059.md](reports/probe_76e9d1059.md), [probe_compat_76e9d1059.md](reports/probe_compat_76e9d1059.md), [probe_763f0b294.md](reports/probe_763f0b294.md), [probe_compat_763f0b294.md](reports/probe_compat_763f0b294.md), [probe_c0e413359.md](reports/probe_c0e413359.md), [probe_compat_c0e413359.md](reports/probe_compat_c0e413359.md), [probe_d4d8ded7b.md](reports/probe_d4d8ded7b.md), [probe_compat_d4d8ded7b.md](reports/probe_compat_d4d8ded7b.md), [probe_65a1dc000.md](reports/probe_65a1dc000.md), [probe_compat_65a1dc000.md](reports/probe_compat_65a1dc000.md), [probe_13070f56e.md](reports/probe_13070f56e.md), [probe_compat_13070f56e.md](reports/probe_compat_13070f56e.md), [probe_4de44cdf8.md](reports/probe_4de44cdf8.md), [probe_compat_4de44cdf8.md](reports/probe_compat_4de44cdf8.md), [probe_d67699c1c.md](reports/probe_d67699c1c.md), [probe_compat_d67699c1c.md](reports/probe_compat_d67699c1c.md), [probe_506c4d874.md](reports/probe_506c4d874.md), [probe_compat_506c4d874.md](reports/probe_compat_506c4d874.md), [probe_00ee9ce56.md](reports/probe_00ee9ce56.md), [probe_compat_00ee9ce56.md](reports/probe_compat_00ee9ce56.md), [probe_a2b798a98.md](reports/probe_a2b798a98.md), [probe_compat_a2b798a98.md](reports/probe_compat_a2b798a98.md), [probe_40e18c3d2.md](reports/probe_40e18c3d2.md), [probe_compat_40e18c3d2.md](reports/probe_compat_40e18c3d2.md), [probe_73231ba33.md](reports/probe_73231ba33.md), [probe_compat_73231ba33.md](reports/probe_compat_73231ba33.md), [probe_01793b53c.md](reports/probe_01793b53c.md), [probe_compat_01793b53c.md](reports/probe_compat_01793b53c.md), [probe_99894478d.md](reports/probe_99894478d.md), [probe_compat_99894478d.md](reports/probe_compat_99894478d.md), [probe_035186203.md](reports/probe_035186203.md), [probe_3281670bc.md](reports/probe_3281670bc.md), [probe_84c9b081b.md](reports/probe_84c9b081b.md), [probe_af37513ec.md](reports/probe_af37513ec.md), [probe_ccc9f1f22.md](reports/probe_ccc9f1f22.md), [probe_95b107f49.md](reports/probe_95b107f49.md), [probe_757efa3df.md](reports/probe_757efa3df.md), [probe_910cb4e8a.md](reports/probe_910cb4e8a.md), [probe_08ba58524.md](reports/probe_08ba58524.md), [probe_b68b64521.md](reports/probe_b68b64521.md), [probe_a3d98353b.md](reports/probe_a3d98353b.md), [probe_69e8ccefa.md](reports/probe_69e8ccefa.md), [probe_488a48720.md](reports/probe_488a48720.md), [probe_da5c2835a.md](reports/probe_da5c2835a.md), [probe_53a593ddf.md](reports/probe_53a593ddf.md), [probe_5c60fe8ff.md](reports/probe_5c60fe8ff.md), [probe_3365aa20e.md](reports/probe_3365aa20e.md), [probe_905dbc081.md](reports/probe_905dbc081.md), [probe_3415d496f.md](reports/probe_3415d496f.md), [probe_4905c63f9.md](reports/probe_4905c63f9.md), [probe_61a6c7b99.md](reports/probe_61a6c7b99.md), [probe_fe769c765.md](reports/probe_fe769c765.md), [probe_58be4b92e.md](reports/probe_58be4b92e.md), [probe_55c8f78e8.md](reports/probe_55c8f78e8.md), [probe_6525142af.md](reports/probe_6525142af.md), [probe_fc6b07e59.md](reports/probe_fc6b07e59.md), [probe_429c8c5ca.md](reports/probe_429c8c5ca.md), [probe_d8277858c.md](reports/probe_d8277858c.md), [probe_e1b321d0f.md](reports/probe_e1b321d0f.md), [probe_9e84d2ec2.md](reports/probe_9e84d2ec2.md), [probe_559a35fb6.md](reports/probe_559a35fb6.md), [probe_f1c1cb694.md](reports/probe_f1c1cb694.md), [probe_6c391e907.md](reports/probe_6c391e907.md), [probe_e8d07ad91.md](reports/probe_e8d07ad91.md), [probe_c7820da5b.md](reports/probe_c7820da5b.md), [probe_d47b60687.md](reports/probe_d47b60687.md), [probe_7f25e6747.md](reports/probe_7f25e6747.md), [probe_3124ae2e0.md](reports/probe_3124ae2e0.md), [probe_1083daa2f.md](reports/probe_1083daa2f.md), [probe_8c17437c0.md](reports/probe_8c17437c0.md), [probe_809795972.md](reports/probe_809795972.md), [probe_4feb4aad7.md](reports/probe_4feb4aad7.md), [probe_2b2c2ac3f.md](reports/probe_2b2c2ac3f.md), [probe_ae1ef0fb0.md](reports/probe_ae1ef0fb0.md), [probe_b2cb0efe9.md](reports/probe_b2cb0efe9.md), [probe_6ebe4d985.md](reports/probe_6ebe4d985.md), [probe_38c84bf68.md](reports/probe_38c84bf68.md), [probe_f53c4ff39.md](reports/probe_f53c4ff39.md), [probe_ee114bb51.md](reports/probe_ee114bb51.md), [probe_e3fab6214.md](reports/probe_e3fab6214.md), [probe_142df4454.md](reports/probe_142df4454.md), [probe_662269b34.md](reports/probe_662269b34.md), [probe_1d35b8665.md](reports/probe_1d35b8665.md), [probe_9605b0b26.md](reports/probe_9605b0b26.md), [probe_decb1a785.md](reports/probe_decb1a785.md), [probe_837667198.md](reports/probe_837667198.md),
[probe_f6a18f4dd.md](reports/probe_f6a18f4dd.md),
[probe_32f4b7e82.md](reports/probe_32f4b7e82.md),
[probe_7804d27d0.md](reports/probe_7804d27d0.md),
[probe_fdcf4abf5.md](reports/probe_fdcf4abf5.md),
[probe_85c52caa3.md](reports/probe_85c52caa3.md),
[probe_f74079116.md](reports/probe_f74079116.md),
[probe_269e77d6b.md](reports/probe_269e77d6b.md),
[probe_0c60fd91a.md](reports/probe_0c60fd91a.md),
[probe_a54c17c07.md](reports/probe_a54c17c07.md),
[probe_9821e4f78.md](reports/probe_9821e4f78.md),
[probe_c5ec3810f.md](reports/probe_c5ec3810f.md),
[probe_a259a586d.md](reports/probe_a259a586d.md),
[probe_b4b194c0b.md](reports/probe_b4b194c0b.md),
[probe_b4f661d35.md](reports/probe_b4f661d35.md),
[probe_d1e0b7ac4.md](reports/probe_d1e0b7ac4.md),
[probe_77db8c473.md](reports/probe_77db8c473.md),
[probe_5c6638905.md](reports/probe_5c6638905.md),
[probe_232f2dc3d.md](reports/probe_232f2dc3d.md),
[probe_fc5340282.md](reports/probe_fc5340282.md),
[probe_77554535f.md](reports/probe_77554535f.md),
[probe_ae4996421.md](reports/probe_ae4996421.md),
[probe_0c150c85a.md](reports/probe_0c150c85a.md),
[probe_f04f46a66.md](reports/probe_f04f46a66.md),
[probe_4fa80e16e.md](reports/probe_4fa80e16e.md),
[probe_bf3ac65fb.md](reports/probe_bf3ac65fb.md),
[probe_a7f9ff445.md](reports/probe_a7f9ff445.md),
[probe_da0b4b0af.md](reports/probe_da0b4b0af.md),
[probe_3cf2aebad.md](reports/probe_3cf2aebad.md),
[probe_1bb31d8da.md](reports/probe_1bb31d8da.md),
[probe_60c6e5b85.md](reports/probe_60c6e5b85.md),
[probe_c5c21abf9.md](reports/probe_c5c21abf9.md),
[probe_b57f8d4d6.md](reports/probe_b57f8d4d6.md),
[probe_7b0ea8dd5.md](reports/probe_7b0ea8dd5.md),
[probe_1306f8689.md](reports/probe_1306f8689.md),
[probe_6cff9afe3.md](reports/probe_6cff9afe3.md),
[probe_1108ee231.md](reports/probe_1108ee231.md),
[probe_c0ed0790e.md](reports/probe_c0ed0790e.md),
[probe_233ecb4dc.md](reports/probe_233ecb4dc.md),
[probe_2a6b85d69.md](reports/probe_2a6b85d69.md),
[probe_71b216520.md](reports/probe_71b216520.md),
[probe_9c81825b4.md](reports/probe_9c81825b4.md),
[probe_ee372625b.md](reports/probe_ee372625b.md),
[probe_cce01cffc.md](reports/probe_cce01cffc.md),
[probe_e40aa622b.md](reports/probe_e40aa622b.md),
[probe_0c06854e3.md](reports/probe_0c06854e3.md),
[probe_a8529f28e.md](reports/probe_a8529f28e.md),
[probe_ddd53323b.md](reports/probe_ddd53323b.md),
[probe_8e3151434.md](reports/probe_8e3151434.md),
[probe_e713847de.md](reports/probe_e713847de.md),
[probe_1ffbd8eb0.md](reports/probe_1ffbd8eb0.md),
[probe_6a161fc74.md](reports/probe_6a161fc74.md),
[probe_555aac3ae.md](reports/probe_555aac3ae.md),
[probe_b7653b012.md](reports/probe_b7653b012.md),
[probe_b58578e00.md](reports/probe_b58578e00.md),
[probe_6416ee51c.md](reports/probe_6416ee51c.md),
[probe_dbd185ab7.md](reports/probe_dbd185ab7.md),
[probe_a1779196a.md](reports/probe_a1779196a.md),
[probe_046ddbe03.md](reports/probe_046ddbe03.md),
[probe_54e34b508.md](reports/probe_54e34b508.md),
[probe_76d4bf790.md](reports/probe_76d4bf790.md),
[probe_871ba8e22.md](reports/probe_871ba8e22.md),
[probe_62b2be4de.md](reports/probe_62b2be4de.md),
[probe_e0b5ac7bf.md](reports/probe_e0b5ac7bf.md),
[probe_200ed9bb9.md](reports/probe_200ed9bb9.md),
[probe_d23526cd5.md](reports/probe_d23526cd5.md),
[probe_cfd21e501.md](reports/probe_cfd21e501.md),
[probe_4f39d395e.md](reports/probe_4f39d395e.md),
[probe_2282402c0.md](reports/probe_2282402c0.md),
[probe_5515fbcce.md](reports/probe_5515fbcce.md),
[probe_cc36288dc.md](reports/probe_cc36288dc.md),
[probe_3b7f98a9a.md](reports/probe_3b7f98a9a.md),
[probe_02a6d0302.md](reports/probe_02a6d0302.md),
[probe_29f94a5a2.md](reports/probe_29f94a5a2.md),
[probe_f7b3333.md](reports/probe_f7b3333.md), [probe_143202a.md](reports/probe_143202a.md)).
Link-level analysis: [link_016f811a4.md](reports/link_016f811a4.md), [link_ba799e318.md](reports/link_ba799e318.md), [link_572c1dec7.md](reports/link_572c1dec7.md), [link_d7054f7dd.md](reports/link_d7054f7dd.md), [link_d6e47122c.md](reports/link_d6e47122c.md), [link_537217cfe.md](reports/link_537217cfe.md), [link_2cd8f17bc.md](reports/link_2cd8f17bc.md), [link_69f61a34d.md](reports/link_69f61a34d.md), [link_e918c15a7.md](reports/link_e918c15a7.md), [link_818ad51fc.md](reports/link_818ad51fc.md), [link_42d454bf0.md](reports/link_42d454bf0.md), [link_fbc5b3c4b.md](reports/link_fbc5b3c4b.md), [link_0f9133b65.md](reports/link_0f9133b65.md), [link_85cdaeea0.md](reports/link_85cdaeea0.md), [link_047814407.md](reports/link_047814407.md), [link_b1272836e.md](reports/link_b1272836e.md), [link_db735dc8e.md](reports/link_db735dc8e.md), [link_a980f8503.md](reports/link_a980f8503.md), [link_2a82aac14.md](reports/link_2a82aac14.md), [link_9e803249d.md](reports/link_9e803249d.md), [link_22d7b12f8.md](reports/link_22d7b12f8.md), [link_fdd1b514c.md](reports/link_fdd1b514c.md), [link_919588c0a.md](reports/link_919588c0a.md), [link_3443539d8.md](reports/link_3443539d8.md), [link_a945a2e00.md](reports/link_a945a2e00.md), [link_fdc843ae4.md](reports/link_fdc843ae4.md), [link_55c51fd49.md](reports/link_55c51fd49.md), [link_e774068e2.md](reports/link_e774068e2.md), [link_1e7d3acd8.md](reports/link_1e7d3acd8.md), [link_4a92599a1.md](reports/link_4a92599a1.md), [link_48de627c9.md](reports/link_48de627c9.md), [link_4e6283bd7.md](reports/link_4e6283bd7.md), [link_c3485e8a0.md](reports/link_c3485e8a0.md), [link_a731bc4e0.md](reports/link_a731bc4e0.md), [link_e86c72736.md](reports/link_e86c72736.md), [link_8f532c4e3.md](reports/link_8f532c4e3.md), [link_dfc444cd2.md](reports/link_dfc444cd2.md), [link_c6584438c.md](reports/link_c6584438c.md), [link_23b315e8b.md](reports/link_23b315e8b.md), [link_9ca80445e.md](reports/link_9ca80445e.md), [link_b34ee6931.md](reports/link_b34ee6931.md), [link_4dc02337c.md](reports/link_4dc02337c.md), [link_cd3251674.md](reports/link_cd3251674.md), [link_9d0c8d954.md](reports/link_9d0c8d954.md), [link_db0e9e879.md](reports/link_db0e9e879.md), [link_e72c1fb03.md](reports/link_e72c1fb03.md), [link_8556d5ac3.md](reports/link_8556d5ac3.md), [link_d9a66023c.md](reports/link_d9a66023c.md), [link_e6adb411a.md](reports/link_e6adb411a.md), [link_0d2b25352.md](reports/link_0d2b25352.md), [link_9466f1375.md](reports/link_9466f1375.md), [link_f0e1b64db.md](reports/link_f0e1b64db.md), [link_a3ffdbce3.md](reports/link_a3ffdbce3.md), [link_5c8f06724.md](reports/link_5c8f06724.md), [link_393435981.md](reports/link_393435981.md), [link_746026a3a.md](reports/link_746026a3a.md), [link_e58bb25f4.md](reports/link_e58bb25f4.md), [link_b0bbc69ae.md](reports/link_b0bbc69ae.md), [link_5e648b9c5.md](reports/link_5e648b9c5.md), [link_e1540c47c.md](reports/link_e1540c47c.md), [link_6412a170a.md](reports/link_6412a170a.md), [link_3dd44ca44.md](reports/link_3dd44ca44.md), [link_5d8b6a715.md](reports/link_5d8b6a715.md), [link_08f383034.md](reports/link_08f383034.md), [link_76e9d1059.md](reports/link_76e9d1059.md), [link_763f0b294.md](reports/link_763f0b294.md), [link_c0e413359.md](reports/link_c0e413359.md), [link_d4d8ded7b.md](reports/link_d4d8ded7b.md), [link_65a1dc000.md](reports/link_65a1dc000.md), [link_13070f56e.md](reports/link_13070f56e.md), [link_4de44cdf8.md](reports/link_4de44cdf8.md), [link_d67699c1c.md](reports/link_d67699c1c.md), [link_506c4d874.md](reports/link_506c4d874.md), [link_00ee9ce56.md](reports/link_00ee9ce56.md), [link_a2b798a98.md](reports/link_a2b798a98.md), [link_40e18c3d2.md](reports/link_40e18c3d2.md), [link_73231ba33.md](reports/link_73231ba33.md), [link_01793b53c.md](reports/link_01793b53c.md), [link_99894478d.md](reports/link_99894478d.md), [link_035186203.md](reports/link_035186203.md), [link_3281670bc.md](reports/link_3281670bc.md), [link_84c9b081b.md](reports/link_84c9b081b.md), [link_af37513ec.md](reports/link_af37513ec.md), [link_ccc9f1f22.md](reports/link_ccc9f1f22.md), [link_95b107f49.md](reports/link_95b107f49.md) (previous: [link_757efa3df.md](reports/link_757efa3df.md), [link_910cb4e8a.md](reports/link_910cb4e8a.md), [link_6c553de75.md](reports/link_6c553de75.md), [link_5aa8e4b5d.md](reports/link_5aa8e4b5d.md), [link_b0a3ccf25.md](reports/link_b0a3ccf25.md), [link_6c850dd13.md](reports/link_6c850dd13.md), [link_08ba58524.md](reports/link_08ba58524.md), [link_b68b64521.md](reports/link_b68b64521.md), [link_a3d98353b.md](reports/link_a3d98353b.md), [link_69e8ccefa.md](reports/link_69e8ccefa.md), [link_488a48720.md](reports/link_488a48720.md), [link_da5c2835a.md](reports/link_da5c2835a.md), [link_53a593ddf.md](reports/link_53a593ddf.md), [link_5c60fe8ff.md](reports/link_5c60fe8ff.md), [link_3365aa20e.md](reports/link_3365aa20e.md), [link_905dbc081.md](reports/link_905dbc081.md), [link_3415d496f.md](reports/link_3415d496f.md), [link_4905c63f9.md](reports/link_4905c63f9.md), [link_61a6c7b99.md](reports/link_61a6c7b99.md), [link_fe769c765.md](reports/link_fe769c765.md), [link_58be4b92e.md](reports/link_58be4b92e.md), [link_55c8f78e8.md](reports/link_55c8f78e8.md), [link_6525142af.md](reports/link_6525142af.md), [link_fc6b07e59.md](reports/link_fc6b07e59.md), [link_429c8c5ca.md](reports/link_429c8c5ca.md), [link_d8277858c.md](reports/link_d8277858c.md), [link_e1b321d0f.md](reports/link_e1b321d0f.md), [link_9e84d2ec2.md](reports/link_9e84d2ec2.md), [link_559a35fb6.md](reports/link_559a35fb6.md), [link_f1c1cb694.md](reports/link_f1c1cb694.md), [link_6c391e907.md](reports/link_6c391e907.md), [link_e8d07ad91.md](reports/link_e8d07ad91.md), [link_c7820da5b.md](reports/link_c7820da5b.md), [link_d47b60687.md](reports/link_d47b60687.md), [link_7f25e6747.md](reports/link_7f25e6747.md), [link_3124ae2e0.md](reports/link_3124ae2e0.md), [link_1083daa2f.md](reports/link_1083daa2f.md), [link_8c17437c0.md](reports/link_8c17437c0.md), [link_809795972.md](reports/link_809795972.md), [link_4feb4aad7.md](reports/link_4feb4aad7.md), [link_2b2c2ac3f.md](reports/link_2b2c2ac3f.md), [link_ae1ef0fb0.md](reports/link_ae1ef0fb0.md), [link_b2cb0efe9.md](reports/link_b2cb0efe9.md), [link_6ebe4d985.md](reports/link_6ebe4d985.md), [link_38c84bf68.md](reports/link_38c84bf68.md), [link_f53c4ff39.md](reports/link_f53c4ff39.md), [link_ee114bb51.md](reports/link_ee114bb51.md), [link_e3fab6214.md](reports/link_e3fab6214.md), [link_142df4454.md](reports/link_142df4454.md), [link_662269b34.md](reports/link_662269b34.md), [link_1d35b8665.md](reports/link_1d35b8665.md), [link_9605b0b26.md](reports/link_9605b0b26.md), [link_decb1a785.md](reports/link_decb1a785.md), [link_837667198.md](reports/link_837667198.md),
[link_f6a18f4dd.md](reports/link_f6a18f4dd.md),
[link_32f4b7e82.md](reports/link_32f4b7e82.md),
[link_7804d27d0.md](reports/link_7804d27d0.md),
[link_fdcf4abf5.md](reports/link_fdcf4abf5.md),
[link_85c52caa3.md](reports/link_85c52caa3.md),
[link_f74079116.md](reports/link_f74079116.md),
[link_269e77d6b.md](reports/link_269e77d6b.md),
[link_0c60fd91a.md](reports/link_0c60fd91a.md),
[link_a54c17c07.md](reports/link_a54c17c07.md),
[link_9821e4f78.md](reports/link_9821e4f78.md),
[link_c5ec3810f.md](reports/link_c5ec3810f.md),
[link_a259a586d.md](reports/link_a259a586d.md),
[link_b4b194c0b.md](reports/link_b4b194c0b.md),
[link_b4f661d35.md](reports/link_b4f661d35.md),
[link_d1e0b7ac4.md](reports/link_d1e0b7ac4.md),
[link_77db8c473.md](reports/link_77db8c473.md),
[link_5c6638905.md](reports/link_5c6638905.md),
[link_232f2dc3d.md](reports/link_232f2dc3d.md),
[link_fc5340282.md](reports/link_fc5340282.md),
[link_77554535f.md](reports/link_77554535f.md),
[link_ae4996421.md](reports/link_ae4996421.md),
[link_0c150c85a.md](reports/link_0c150c85a.md),
[link_f04f46a66.md](reports/link_f04f46a66.md),
[link_4fa80e16e.md](reports/link_4fa80e16e.md),
[link_bf3ac65fb.md](reports/link_bf3ac65fb.md),
[link_a7f9ff445.md](reports/link_a7f9ff445.md),
[link_da0b4b0af.md](reports/link_da0b4b0af.md),
[link_3cf2aebad.md](reports/link_3cf2aebad.md),
[link_1bb31d8da.md](reports/link_1bb31d8da.md),
[link_60c6e5b85.md](reports/link_60c6e5b85.md),
[link_c5c21abf9.md](reports/link_c5c21abf9.md),
[link_b57f8d4d6.md](reports/link_b57f8d4d6.md),
[link_7b0ea8dd5.md](reports/link_7b0ea8dd5.md),
[link_1306f8689.md](reports/link_1306f8689.md),
[link_6cff9afe3.md](reports/link_6cff9afe3.md),
[link_1108ee231.md](reports/link_1108ee231.md),
[link_c0ed0790e.md](reports/link_c0ed0790e.md),
[link_233ecb4dc.md](reports/link_233ecb4dc.md),
[link_2a6b85d69.md](reports/link_2a6b85d69.md),
[link_71b216520.md](reports/link_71b216520.md),
[link_9c81825b4.md](reports/link_9c81825b4.md),
[link_ee372625b.md](reports/link_ee372625b.md),
[link_cce01cffc.md](reports/link_cce01cffc.md),
[link_e40aa622b.md](reports/link_e40aa622b.md),
[link_0c06854e3.md](reports/link_0c06854e3.md),
[link_a8529f28e.md](reports/link_a8529f28e.md),
[link_ddd53323b.md](reports/link_ddd53323b.md),
[link_8e3151434.md](reports/link_8e3151434.md),
[link_e713847de.md](reports/link_e713847de.md),
[link_1ffbd8eb0.md](reports/link_1ffbd8eb0.md),
[link_6a161fc74.md](reports/link_6a161fc74.md),
[link_555aac3ae.md](reports/link_555aac3ae.md),
[link_b7653b012.md](reports/link_b7653b012.md),
[link_b58578e00.md](reports/link_b58578e00.md),
[link_6416ee51c.md](reports/link_6416ee51c.md),
[link_dbd185ab7.md](reports/link_dbd185ab7.md),
[link_a1779196a.md](reports/link_a1779196a.md),
[link_046ddbe03.md](reports/link_046ddbe03.md),
[link_54e34b508.md](reports/link_54e34b508.md),
[link_76d4bf790.md](reports/link_76d4bf790.md),
[link_871ba8e22.md](reports/link_871ba8e22.md),
[link_62b2be4de.md](reports/link_62b2be4de.md), [link_e0b5ac7bf.md](reports/link_e0b5ac7bf.md)).
Per-file requests to the decomp: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md).
Regenerate with `make probe` (or `python3 src/probe_build.py` then `--requests`).

## Method and limits

- Every C file the matching build compiles (3,898: unit sources, data units and the 158 TU files;
  asm units and the `PORT_REPLACED` sources excluded) is passed to
  `clang -fsyntax-only -std=gnu11 -ffreestanding -nostdinc` with the decomp's include paths and defines, for `powerpc-none-eabi` (ILP32 big-endian, the
  GameCube's data model) and `aarch64-none-elf` (LP64 little-endian, the Switch).
- The difference between the two targets is what the change of data model alone breaks; the
  errors common to both are CodeWarrior dialect and source-consistency issues.
- `tu_split` files are compiled whole although the matching build still compiles them as several
  generated units: their errors measure the distance to R1 (one TU = one unit).
- Syntax-only: inline-asm mnemonics, endianness and link-level problems are not seen. Endianness
  surfaces only at run time, when data from the disc is read.
- Since `f7b3333` the probe classifies `cast to 'T *' from smaller integer type` as `ptr_int_cast`
  (it was `other`): the 143202a cast counts are not comparable.
- Since this run (`e0b5ac7bf`, second probe) clang also reports incompatible pointer types
  (`-Wincompatible-pointer-types`), and the probe classifies as `ptr_width` those whose two types,
  arrays and functions decayed, differ only by `long` against `int`. PPC32 reports the same
  messages, but there both widths are 32 bits: only the AArch64 sites are requests.
- `make compile-game` (`src/tools/compile_game.py`) compiles every one of these files to an object
  with devkitA64 GCC and the port's flags, which sees what clang only warns about. `make
  link-game` (`src/tools/link_game.py`) reads those objects' global symbols, links every module
  into one executable as the port does, and attributes each undefined reference through the
  decomp's `units.json`, `symbols.txt` and `ldscript.tpl`.

## Findings

1. **The portable types work.** On `port/portable-types`, `u32`/`s32` are `int` outside MWCC and
   addresses go in `uptr`/`sptr`. The 15 `CHECK_SIZE`/`CHECK_OFFSET` failures and 51 negative-size
   assertions that were AArch64-only at `143202a` are gone, and so is the last one
   (`strtold.c`, fixed in `bb97a147a`).
2. **AArch64-only errors: none.** Both targets now report the same errors. The last 21 were
   file-scope tables initialised with `(u32)&symbol` (request M-002, fixed in `4939c80ae`; 22 at
   `29f94a5a2`).
3. **Integer-to-pointer casts: none** at `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3`, `5c8f06724`, `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44`, `5d8b6a715`, `08f383034`, `76e9d1059`, `763f0b294`, `c0e413359`, `d4d8ded7b`, `65a1dc000`, `13070f56e`, `4de44cdf8`, `d67699c1c`, `506c4d874`, `00ee9ce56`, `a2b798a98`, `40e18c3d2`, `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca`, `d8277858c`, `e1b321d0f`, `9e84d2ec2`, `559a35fb6`, `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35`, `d1e0b7ac4`, `77db8c473`, `5c6638905`, `232f2dc3d`, `fc5340282`, `77554535f`, `ae4996421`, `0c150c85a`, `f04f46a66`, `4fa80e16e`, `bf3ac65fb`, `a7f9ff445`, `da0b4b0af`, `3cf2aebad`, `1bb31d8da`, `60c6e5b85`, `c5c21abf9` and `b57f8d4d6` (`bc41f9325`). There were 5 at `7b0ea8dd5`, `1306f8689` and `6cff9afe3`, all in `ranking.c` (automatic request P-5d5332; none at `1108ee231`). The last 50, in 10 files at `b7653b012` (24
   in `game.c`, 13 in `coli.c`), are fixed in `09f9e3d1a`. There were 75 in 25 files at
   `b58578e00` and none at `6416ee51c`: M-036's first pass (`8b84a42c5`) made calls agree with
   their definitions by casting 32-bit integers that hold addresses to pointers (and back), and its
   third pass (`16c9cc500`) made most of those integers pointer-wide. The 16 that `c1b08c4b8`
   brought back (tables typed `u32 *` whose words hold addresses) are fixed in `1165c6cf3` (M-019):
   each table is pointer-width slots, or fixed 32-bit words written with `FZGX_MMU_HANDLE` and read
   with `FZGX_MMU_ADDR`. Earlier counts: 27 at `200ed9bb9` (all in `OSLink.c`, which the port
   replaces and the probe no longer compiles), 110 at `d23526cd5`, 237 at `cfd21e501`, 343 at
   `4f39d395e`, 453 at `5515fbcce`, 587 at `cc36288dc`, 841 at `3b7f98a9a`, 881 at `02a6d0302`, 985
   at `29f94a5a2`, 1,467 at `f7b3333`.
4. **Errors common to both targets: 15 distinct sites** at `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3`, `5c8f06724`, `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44`, `5d8b6a715`, `08f383034`, `76e9d1059`, `763f0b294`, `c0e413359`, `d4d8ded7b`, `65a1dc000`, `13070f56e`, `4de44cdf8`, `d67699c1c`, `506c4d874`, `00ee9ce56`, `a2b798a98`, `40e18c3d2`, `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` and `d8277858c` (the DVD and CARD libraries and `VI.c` now compile with GCC: what is left is `av/mmu.c` and the disc asset of item 7); 44 at `e1b321d0f`, `9e84d2ec2` and `559a35fb6`; 48 at `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35` and `d1e0b7ac4` (`CARDFormat.c` compiles under
   GCC; 51 at `77db8c473`, `5c6638905`, `232f2dc3d` and `fc5340282` (55 at `77554535f`, where `dvd.c`'s
   `bss->DummyCommandBlock` sat under a macro of the same name, M-073, fixed in `0bafe3fc7`; 552 at `046ddbe03`, 558 at `54e34b508`, 972 at
   `871ba8e22`, 11,270 at `143202a`). Since `66b895148` the SDK, MSL and MetroTRK sources compile
   too (3,863 of 3,865 files are clean on both targets at `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c` and `e6adb411a` (unchanged: the same numbers) and at `0d2b25352` (unchanged: the same two failures; `collapsed` is 384 of 385 and `tu_split` 41 of 41, one unit moved from one to the other) and at `9466f1375` (unchanged: the same two failures and the same unit counts) and at `f0e1b64db` (unchanged: the same two failures; the r800 hoists of `pilotpoint`, `story_mode` and `replay_mode` move units, `collapsed` is 383 of 384, `tu_split` 42 of 42 and `tu_whole` 25 of 25, against 380 of 381, 45 of 45 and 25 of 25) and at `a3ffdbce3` (unchanged: the same two failures; the `emb_memcard` change of the follow-up moves one unit, `collapsed` is 380 of 381, `tu_split` 45 of 45 and `tu_whole` 25 of 25, against 379 of 380, 46 of 46 and 25 of 25) and at `5c8f06724` (the same two failures; two files more after the r790 hoists, `collapsed` is 379 of 380, `tu_split` 46 of 46 and `tu_whole` 25 of 25, against 377 of 378, 47 of 47 and 26 of 26) and 3,861 of 3,863 at `393435981` (unchanged: the same two failures; the r780 hoists after three recuts move units, `collapsed` is 377 of 378, `tu_split` 47 of 47 and `tu_whole` 26 of 26, against 374 of 375, 49 of 49 and 27 of 27) and `746026a3a` (a docs-only commit: unchanged, the same two failures and the same unit counts) and `e58bb25f4` (unchanged: the same two failures and the same unit counts; the three recut units move functions between objects, not between unit kinds) and `b0bbc69ae` and `5e648b9c5` (unchanged: the same two failures and the same unit counts) and `e1540c47c` (unchanged: the same two failures; the 66 config-only hoists of round r760 merge sources into units, so `collapsed` is 374 of 375, `tu_split` 49 of 49 and `tu_whole` 27 of 27, against 308 of 309, 79 of 79 and 63 of 63) and `6412a170a` (unchanged: the same two failures; `cloth.c` and `bg_common.c` are recut at `fn_1_102FD0`, so `collapsed` is 308 of 309 and `tu_split` 79 of 79, against 305 of 306 and 82 of 82) and `3dd44ca44` (unchanged: only two views of `sound.c` and `sound_regional.c` are fixed) and `5d8b6a715` (two files more, both clean: `title` goes to 63 files and `movie_module` to 145; `collapsed` 305, `tu_split` 82, `unit` 31) and `08f383034` (3,859 of 3,861, unchanged: `mpv_umc.c` is hoisted, one `tu_split` unit becomes `collapsed`) and `76e9d1059` (one file fewer: `bg_for.c` is merged into `phys.c`), `763f0b294` (six files fewer: the r710 hoists of `spline_d`, `sfd_mpv`, `mwsfdlib` and `cloth` merge sources into units), `c0e413359` (3,866 of 3,868, unchanged: `spline_e` is hoisted without a source fewer), `d4d8ded7b` (3,866 of 3,868: nine files fewer, the r690 hoist of `screen_effect_b.c` merges sources into units), `65a1dc000` (3,875 of 3,877: eight files fewer, the decomp's hoists merge sources into units), `13070f56e` and `4de44cdf8` (one file fewer: `load.c` and `motasglist_b.c` recut); 3,884 of 3,886 at `d67699c1c` (13 fewer files: the decomp's hoists merge sources into units); 3,897 of 3,899 at `506c4d874`, `00ee9ce56` and `a2b798a98`; 3,898 of 3,900 at `40e18c3d2`; 3,896 of 3,898 at `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` and `d8277858c`; 3,883 at `e1b321d0f`, `9e84d2ec2` and `559a35fb6`; 3,882 at `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35` and `d1e0b7ac4`, 3,881 before). The 16 that are not are SDK code the port
   replaces (the CARD and DVD libraries, `VI.c`, `av/mmu.c`) and the data unit of item 7.
5. **Inline assembly: 6 errors, all in `dol/av/mmu.c`** (178 in 17 files at `046ddbe03`, 306 in 26 at
   `871ba8e22`), whose page-table code the port replaces (`os_mmu.c`).
6. **Platform constructs in `src/`**: 799 MWCC intrinsic calls in 124 files (all covered by
   `src/compat/mwcc_intrinsics.h`: with it, `probe_build.py --compat` reports no undeclared
   intrinsic in game code), 386 paired-single uses in 7 files, 22 hardware-register literals in 11 files.
   `__declspec(section)` (14,186) and `#pragma` (24,350) are placement and optimizer settings:
   ignored by clang. The Gekko locked cache (`LC_BASE`) is a port buffer outside MWCC since
   `e6fcd3cc5` (M-023); other fixed addresses the game dereferences show at run time (M-030).
7. **Data units are clean but one** (3,428/3,429): it includes an extracted asset `.inc`. The two
   that defined as `u32` globals their headers declare `uptr` are fixed (M-012).
8. **Seen only with `--compat`** (undeclared calls as errors): MWCC varargs builtins (request
   M-004) and game functions called without a prototype (request M-005), whose implicit `int`
   truncates returned pointers on LP64. Both are fixed for game code at `02a6d0302`; what remains
   at `a1779196a` (45 calls in 14 files, and 64 calls to SDK-internal `__CARD*`/`__OS*` functions that the
   probe files as intrinsics) is in the CARD and DVD sources the port replaces.
9. **Found by reading, not by the probe**: `CARDGetResultCode` retyped `sptr` (M-001, fixed);
   local CARD prototypes (M-003, fixed); arena functions declared with `u32` (M-006), local thread
   prototypes (M-007), REL entry points read from the loaded image (M-008), the frame buffer
   passed as `u32` (M-009), the GX FIFO writes (M-010), FIFO writes through the hardware address
   `GX_FIFO_BASE` in 11 game files (M-011: `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` keep the retail
   stores under MWCC and go through `GX_WRITE_*` elsewhere) and data units that contradicted
   retyped headers (M-012): all fixed at `4f39d395e` and still at `6416ee51c`. The car data table
   the game maps through the MMU at virtual 0x23800000 is read through `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), which the port implements; the direct read and the VM
   prototypes (M-013) are fixed in `e0b5ac7bf`. The car descriptors keep their retail layout on
   every target since `c1b08c4b8` (M-014): word 0 is a `u32`, and the custom machine's name, a
   host pointer, is stored as `FZGX_MMU_HANDLE(p)`, which the port maps back (`os_mmu.c`).
10. **Pointers mixing 64-bit and 32-bit pointees: none** (60 in 26 files at `e0b5ac7bf`, fixed in
    `c1b08c4b8` and `1165c6cf3`). A `uptr *` walking `u32` data (or the reverse) reads and writes
    8-byte words over 4-byte ones on LP64; function pointers counted too (`sasnd_core.c` passed
    `void (uptr)` callbacks as `ARQCallback`). Local prototypes hide more of them from the probe:
    found by writing the platform layers, requests M-022 (SI/PAD callbacks), M-025 (ARQ), M-026
    (AX/MIX/AXFX), M-028 (GX calls).
11. **Full compile with devkitA64 GCC: 3,863 of 3,865 files** at `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3` and `5c8f06724` (the same two failures), 3,861 of 3,863 at `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44` and `5d8b6a715` (the same two failures), 3,859 of 3,861 at `08f383034` and `76e9d1059` (the same two failures), 3,860 of 3,862 at `763f0b294` (the same two failures as before), 3,866 of 3,868 at `c0e413359` and `d4d8ded7b`, 3,875 of 3,877 at `65a1dc000`, 3,885 at `13070f56e` and `4de44cdf8`, 3,884 of 3,886 at `d67699c1c`, 3,897 of 3,899 at `506c4d874`, `00ee9ce56` and `a2b798a98` (3,898 of 3,900 at `40e18c3d2`, 3,896 of 3,898 at `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` and `d8277858c` (2 fail; 20 at `e1b321d0f`, `9e84d2ec2` and `559a35fb6`, 70 at `046ddbe03`, 138 at
    `e0b5ac7bf`): `av/mmu.c`, replaced by the port (the CARD and DVD libraries and `VI.c`, replaced too, compile since `cae9ebf79`), and
    `dol/data/lbl_80095EC0.c`, whose bytes are a disc asset (item 7). That buffer is a 640x480 CMPR
    image `game_main.c` draws: the port defines it and copies its bytes from the user's own
    `main.dol` at start, for the version the code is built from (GFZE01); it never builds disc data
    into the executable.
12. **Link level** ([link_910cb4e8a.md](reports/link_910cb4e8a.md)), over the 3,896 objects and the port's own:
    - The port's objects define 263 symbols of 58 decomp sources (the SDK it replaces, left out of
      the link) and newlib 44 symbols of 24 sources (the MSL runtime and fdlibm).
    - The undefined references of the whole object set (linker-script register blocks and
      low-memory words, the start-up tables; none left from a source that does not compile) all
      belong to objects the game never reaches: the game links (`make game-nro`). Its archive
      holds 3,817 objects, 79 sources being left out (57 replaced by the port, 22 more by newlib),
      and the link takes what the game's main and its fifteen module entry points reach, with no
      undefined symbol and no duplicate.
    - 61 retail data objects are defined more than once under layout-scaffolding names
      (`fzgx_obj_*`, `*__fzgx_offset_*`; 62 at `1bb31d8da`, 63 at `7b0ea8dd5`, 117 at `6cff9afe3`, 489 at `8e3151434`), see item 19.
13. **Declarations that contradict a definition in another file** ([abi_016f811a4.md](reports/abi_016f811a4.md), [abi_ba799e318.md](reports/abi_ba799e318.md), [abi_572c1dec7.md](reports/abi_572c1dec7.md), [abi_d7054f7dd.md](reports/abi_d7054f7dd.md), [abi_d6e47122c.md](reports/abi_d6e47122c.md), [abi_537217cfe.md](reports/abi_537217cfe.md), [abi_2cd8f17bc.md](reports/abi_2cd8f17bc.md), [abi_69f61a34d.md](reports/abi_69f61a34d.md), [abi_e918c15a7.md](reports/abi_e918c15a7.md), [abi_818ad51fc.md](reports/abi_818ad51fc.md), [abi_42d454bf0.md](reports/abi_42d454bf0.md), [abi_fbc5b3c4b.md](reports/abi_fbc5b3c4b.md), [abi_0f9133b65.md](reports/abi_0f9133b65.md), [abi_85cdaeea0.md](reports/abi_85cdaeea0.md), [abi_047814407.md](reports/abi_047814407.md), [abi_b1272836e.md](reports/abi_b1272836e.md), [abi_db735dc8e.md](reports/abi_db735dc8e.md), [abi_a980f8503.md](reports/abi_a980f8503.md), [abi_2a82aac14.md](reports/abi_2a82aac14.md), [abi_9e803249d.md](reports/abi_9e803249d.md), [abi_22d7b12f8.md](reports/abi_22d7b12f8.md), [abi_fdd1b514c.md](reports/abi_fdd1b514c.md), [abi_919588c0a.md](reports/abi_919588c0a.md), [abi_3443539d8.md](reports/abi_3443539d8.md), [abi_a945a2e00.md](reports/abi_a945a2e00.md), [abi_fdc843ae4.md](reports/abi_fdc843ae4.md), [abi_55c51fd49.md](reports/abi_55c51fd49.md), [abi_e774068e2.md](reports/abi_e774068e2.md), [abi_1e7d3acd8.md](reports/abi_1e7d3acd8.md), [abi_4a92599a1.md](reports/abi_4a92599a1.md), [abi_48de627c9.md](reports/abi_48de627c9.md), [abi_4e6283bd7.md](reports/abi_4e6283bd7.md), [abi_c3485e8a0.md](reports/abi_c3485e8a0.md), [abi_a731bc4e0.md](reports/abi_a731bc4e0.md), [abi_e86c72736.md](reports/abi_e86c72736.md), [abi_8f532c4e3.md](reports/abi_8f532c4e3.md), [abi_dfc444cd2.md](reports/abi_dfc444cd2.md), [abi_c6584438c.md](reports/abi_c6584438c.md), [abi_23b315e8b.md](reports/abi_23b315e8b.md), [abi_9ca80445e.md](reports/abi_9ca80445e.md), [abi_b34ee6931.md](reports/abi_b34ee6931.md), [abi_4dc02337c.md](reports/abi_4dc02337c.md), [abi_cd3251674.md](reports/abi_cd3251674.md), [abi_9d0c8d954.md](reports/abi_9d0c8d954.md), [abi_db0e9e879.md](reports/abi_db0e9e879.md), [abi_e72c1fb03.md](reports/abi_e72c1fb03.md), [abi_8556d5ac3.md](reports/abi_8556d5ac3.md), [abi_d9a66023c.md](reports/abi_d9a66023c.md), [abi_e6adb411a.md](reports/abi_e6adb411a.md), [abi_0d2b25352.md](reports/abi_0d2b25352.md), [abi_9466f1375.md](reports/abi_9466f1375.md), [abi_f0e1b64db.md](reports/abi_f0e1b64db.md), [abi_a3ffdbce3.md](reports/abi_a3ffdbce3.md), [abi_5c8f06724.md](reports/abi_5c8f06724.md), [abi_393435981.md](reports/abi_393435981.md), [abi_746026a3a.md](reports/abi_746026a3a.md), [abi_e58bb25f4.md](reports/abi_e58bb25f4.md), [abi_b0bbc69ae.md](reports/abi_b0bbc69ae.md), [abi_5e648b9c5.md](reports/abi_5e648b9c5.md), [abi_e1540c47c.md](reports/abi_e1540c47c.md), [abi_6412a170a.md](reports/abi_6412a170a.md), [abi_3dd44ca44.md](reports/abi_3dd44ca44.md), [abi_5d8b6a715.md](reports/abi_5d8b6a715.md), [abi_08f383034.md](reports/abi_08f383034.md), [abi_76e9d1059.md](reports/abi_76e9d1059.md), [abi_763f0b294.md](reports/abi_763f0b294.md), [abi_c0e413359.md](reports/abi_c0e413359.md), [abi_d4d8ded7b.md](reports/abi_d4d8ded7b.md), [abi_65a1dc000.md](reports/abi_65a1dc000.md), [abi_13070f56e.md](reports/abi_13070f56e.md), [abi_4de44cdf8.md](reports/abi_4de44cdf8.md), [abi_d67699c1c.md](reports/abi_d67699c1c.md), [abi_506c4d874.md](reports/abi_506c4d874.md), [abi_00ee9ce56.md](reports/abi_00ee9ce56.md), [abi_a2b798a98.md](reports/abi_a2b798a98.md), [abi_40e18c3d2.md](reports/abi_40e18c3d2.md), [abi_73231ba33.md](reports/abi_73231ba33.md), [abi_01793b53c.md](reports/abi_01793b53c.md), [abi_99894478d.md](reports/abi_99894478d.md), [abi_035186203.md](reports/abi_035186203.md), [abi_3281670bc.md](reports/abi_3281670bc.md), [abi_84c9b081b.md](reports/abi_84c9b081b.md), [abi_af37513ec.md](reports/abi_af37513ec.md), [abi_ccc9f1f22.md](reports/abi_ccc9f1f22.md), [abi_95b107f49.md](reports/abi_95b107f49.md), [abi_757efa3df.md](reports/abi_757efa3df.md), [abi_910cb4e8a.md](reports/abi_910cb4e8a.md), [abi_6c553de75.md](reports/abi_6c553de75.md), [abi_5aa8e4b5d.md](reports/abi_5aa8e4b5d.md), [abi_b0a3ccf25.md](reports/abi_b0a3ccf25.md), [abi_6c850dd13.md](reports/abi_6c850dd13.md), [abi_08ba58524.md](reports/abi_08ba58524.md), [abi_b68b64521.md](reports/abi_b68b64521.md), [abi_a3d98353b.md](reports/abi_a3d98353b.md), [abi_69e8ccefa.md](reports/abi_69e8ccefa.md), [abi_488a48720.md](reports/abi_488a48720.md), [abi_da5c2835a.md](reports/abi_da5c2835a.md), [abi_53a593ddf.md](reports/abi_53a593ddf.md), [abi_5c60fe8ff.md](reports/abi_5c60fe8ff.md), [abi_3365aa20e.md](reports/abi_3365aa20e.md), [abi_905dbc081.md](reports/abi_905dbc081.md), [abi_3415d496f.md](reports/abi_3415d496f.md), [abi_4905c63f9.md](reports/abi_4905c63f9.md), [abi_61a6c7b99.md](reports/abi_61a6c7b99.md), [abi_fe769c765.md](reports/abi_fe769c765.md), [abi_58be4b92e.md](reports/abi_58be4b92e.md), [abi_55c8f78e8.md](reports/abi_55c8f78e8.md), [abi_6525142af.md](reports/abi_6525142af.md), [abi_fc6b07e59.md](reports/abi_fc6b07e59.md), [abi_429c8c5ca.md](reports/abi_429c8c5ca.md),
    `make abi-check`): GCC's link-time type merging over the game archive, with a scan of the
    sources for values used from `void` functions, finds 880 of them at `016f811a4` (460 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and 881 at `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c` and `537217cfe` (460 `data`, 398 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`; the `lbl_1_rodata_D8C8` row left `data` for `benign` at `537217cfe`) and at `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c` and `e6adb411a` (unchanged: the same numbers) and at `0d2b25352` (unchanged: the same 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `9466f1375` (unchanged: the same 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `f0e1b64db` (unchanged: the same 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `a3ffdbce3` (unchanged: the same 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `5c8f06724` (one fewer: 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`; the hoist of `ranking_b.c` removes the `lbl_1_rodata_D920` row, and the `lbl_1_rodata_4540` row now names `lbl_1_rodata_42C0.c:223` for its definition) and 882 at `393435981` (unchanged: the same 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `746026a3a` (a docs-only commit: unchanged, the same 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) and at `e58bb25f4` (three fewer: 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`; the recut of `MWSST_StartSj.c` removes the `lbl_12_data_E90` row, and the rows of the other moved functions change file or line) and 885 at `b0bbc69ae` (unchanged: the same 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`; only the line number of one `car.c` row moves) and at `5e648b9c5` (unchanged: the same 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`; only the line number of one `ghost.c` row moves) and at `e1540c47c` (unchanged: 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`; only the line numbers of `adx_sje.c` and of the `sel_static_disp.c` rows move) and at `6412a170a` (unchanged: 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`), 885 at `3dd44ca44` (unchanged: only the line numbers of `sound.c` move) and at `5d8b6a715` (one `data` row fewer: the `movie_module` rodata unit is recut from `lbl_12_rodata_4E8` to `lbl_12_rodata_668`; 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`, 671 symbols), 886 at `08f383034` (five rows fewer: one `struct_by_value`, three `void_return` and one `data`, the declaration alignment of round r720; the checker reads text without preprocessing `#ifdef __MWERKS__`, and the decomp's side says none of these rows reaches the host), 891 at `76e9d1059` (one `unparsed` row fewer, `bg_for.c` merged into `phys.c`), 892 at `763f0b294` (six `data` rows and one `benign` row fewer: the r710 hoists put the data of `spline_d`, `sfd_mpv`, `mwsfdlib` and `cloth` into their units and `mwsfdsvr.c` declares `lbl_12_bss_1B9DC` as the 4-byte object), 899 at `c0e413359` (one `data` row fewer: `lbl_1_rodata_7470` of `spline_d.c`, recut into `spline_e.c`), 900 at `d4d8ded7b` (three `data` rows fewer: `lbl_1_rodata_3278`, `3330` and `3344`, the r690 hoist and the retail split of `6D600`/`6D78C`), 903 at `65a1dc000` (three `data` rows fewer: the r680 hoists and the `fn_1_12A290` marker removed by a `ArchiveTable` union), 906 at `13070f56e` (one `data` row fewer: `lbl_1_rodata_8694` only changes line; round r670 recuts `archive`/`custom_memcard` and `screen_effect`), 907 at `4de44cdf8` and `d67699c1c` (23 `data` rows and one `benign` row fewer: the r650 hoists put data objects into their units and `load.c` defines its objects under the retail names), 931 at `506c4d874` (the `arg_count` row gone: `mwsfdcre.c` declares `fn_12_3AA58` with its real signature, `u32 (MwsPlayer *)`), 932 at `00ee9ce56` (two `data` rows and one `benign` row fewer, one `arg_count` row new: `fn_12_3AA58`, declared in `mwsfdcre.c` with another argument count than `mwsfdsvr.c` defines; the hoists put the data objects into their units), 934 at `a2b798a98` (one `data` row fewer, the movie_module collapses having moved their declarations), 935 at `40e18c3d2` (one `data` row fewer: `lbl_1_data_3EFB0`, whose `bg_cas.h` declaration is gone), 936 at `73231ba33`, `01793b53c` and `99894478d` (unchanged) and at `035186203` (5 `benign` rows and one `unparsed` row fewer than at `3281670bc`), 942 at `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a` and `6c553de75` (one `benign` row fewer), 943 at `5aa8e4b5d` and `b0a3ccf25` (10 fewer, one `data` row more), 953 at `6c850dd13` (one `data` row fewer), 954 at `08ba58524` and `b68b64521` (12 `data` rows fewer than at `a3d98353b`), 966 at `a3d98353b` (4 `data` rows fewer, one `benign` and one `struct_by_value` row more), 968 at `69e8ccefa` (unchanged) and `488a48720` (4 `data` rows fewer), 972 at `da5c2835a` and `53a593ddf` (one `benign` row more), 971 at `5c60fe8ff` (8 `data` rows and one `benign` row fewer than at `3365aa20e`: the decomp's r180/r185 retyping), 979 at `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` and `d8277858c` (one `data` row more), 978 at `e1b321d0f`, `9e84d2ec2` and `559a35fb6` (27 `data` rows fewer: the generated pointer tables sized with `sizeof(void *)`), 1,005 at `f1c1cb694` and `6c391e907` (one more `data` row fixed), 1,006 at `e8d07ad91`, `c7820da5b`, `d47b60687` and `7f25e6747` (one `data` row less), 1,007 at `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0` and `b2cb0efe9` (the M-102/M-103 round), 1,010 at `6ebe4d985` (the order-table split views), 1,011 at `38c84bf68` and `f53c4ff39` (the shared-block, Rob and movie round), 1,013 at `ee114bb51` (the decomp's allocation and view sweep), 1,014 at `e3fab6214` (the `overflow` row fixed), 1,016 at `142df4454` and `662269b34` (the decomp's view and byte-order round; one new `overflow` row, `lbl_3_rodata_44`, M-096), 1,027 at `1d35b8665` (one `benign` row less), 1,028 at `9605b0b26` and `decb1a785` (the 4 `pointer` rows fixed), 1,032 at `837667198` (4 of the `pointer` kind: the SJ memory and ring-buffer entry points the data unit still declares with `u32`, M-092), 1,031 at `f6a18f4dd`, `32f4b7e82`, `7804d27d0` and `fdcf4abf5` (the sweep of the M-081 to M-085 shapes and `coli_work.h`), 1,033 at `85c52caa3` and `f74079116` (`lbl_1_data_2CC30` declared as defined), 1,034 at `269e77d6b`, `0c60fd91a` and `a54c17c07` (M-081's byte-order round), 1,042 at `9821e4f78` and `c5ec3810f` (150 declarations aligned with their definitions by the decomp's
    `lp64_audit.py` P-decl check), 1,047 at `a259a586d` (`fn_800702E4` now declared as defined), 1,048 at `b4b194c0b`, `b4f661d35`, `d1e0b7ac4`, `77db8c473` and `5c6638905` (1,055 at `232f2dc3d`; 1,058 at `fc5340282`; 1,071 at `77554535f`; 1,076 at `ae4996421`, none of the `pointer` kind; 1,083 at `0c150c85a`, 6 of the `pointer` kind: the Sofdec player functions defined in `mwsfdsl.c`, `mwsfdply.c`, `mwsfdset.c` and `sfd_con.c` now take `MwsPlayer`-typed pointers that `movie_module/_prolog.c` and `mwsfdcre.c` still declare with another pointer type; 1,085 at `f04f46a66` and `4fa80e16e`, with one `pointer` line, `fn_12_47C8`, fixed at `0c150c85a`; 1,084 at `bf3ac65fb`; 1,088 at `a7f9ff445`; 1,090 at `da0b4b0af`, `3cf2aebad`, `1bb31d8da`, `60c6e5b85`, `c5c21abf9` and `b57f8d4d6`; 1,093 at `7b0ea8dd5` and `1306f8689`; 1,115 at `6cff9afe3`; 1,126 at `1108ee231` and `c0ed0790e`; 1,123 at `233ecb4dc`, `2a6b85d69` and `71b216520`; 1,122 at `9c81825b4`, 1,123 at `ee372625b`, 1,238 at `cce01cffc`,
    of which 59 from the scan; GCC alone: 1,179 at `cce01cffc` and `e40aa622b`, 1,352 at `0c06854e3`,
    `a8529f28e` and `ddd53323b`, 1,354 at `8e3151434`, 1,355 at `e713847de`, 1,350 at `1ffbd8eb0`,
    1,352 at `555aac3ae` and `6a161fc74`, 1,366 at `b7653b012`, 1,724 at `b58578e00`, 2,476 at
    `6416ee51c`):
    - No declaration is larger than its definition any more (`overflow`, M-047, item 23: 180 at
      `0c06854e3`, 7 at `e40aa622b`, 0 since `b80cc72c9`).
    - 6 values are still used from functions defined `void` (`void_return`, M-049, item 25: 105 at
      `cce01cffc`), none on the path the game takes today. No other dangerous kind is left.
    - An object that holds a function pointer is judged by its storage (`uptr` is benign).
    - M-036 and M-037 are fixed: no structure by value against pointer, no pointer stored in a
      4-byte object, no f32/f64 or float/integer swap, no unprototyped call.
    - What remains is data declared with another type (605; 809 at `ddd53323b`), widths and
      signedness (481) and lines to read by hand (23).
    MWCC passed structures by value through a pointer and left registers in place, so the retail
    build did not care. A pointer stored in a 4-byte object overwrites the next one, whichever the
    link puts there: such a bug moves or hides when the layout changes.
14. **SDK structures copied with their PowerPC layout** (M-038, found on Ryujinx, fixed in
    `09f9e3d1a`): files that declared their own `DVDFileInfo` (or a `u8 pad[0x34]; u32 length;`
    stand-in), `DVDCommandBlock`, `OSThread`, `OSAlarm` or `ARQRequest` sized for PowerPC now use
    the SDK types. On AArch64 the real `DVDFileInfo` is 0x58 bytes with `length` at 0x4C: the game
    read a length of 0, and `DVDOpen` wrote past the caller's smaller object. Neither the probe nor
    `abi-check` sees this: each file is consistent, and GCC does not compare the contents of
    differently named structures.
15. **Byte order in the game's own decoding** (M-039, found on Ryujinx, fixed in `60666078c`): the
    sample module's `_prolog` (`rel/sample/_prolog.c`) built the name of `enemy_line/line__.bin` and
    decrypted that file in host byte order. It read a string literal as a word, stored a halfword
    natively, XORed big-endian disc words with a host-order key and read the decoded REL header
    natively. On a little-endian host the name came out as `hxSry_lien/line__.bi..`. It now goes
    through `include/fzgx_endian.h` (big-endian loads and stores outside MWCC). No compiler or type
    check can see such code.
16. **One object, several views of different sizes** (M-040, found on Ryujinx, fixed in
    `9ea40de64`): `memcard.c` defined its two card records as `fn_1_AAB98_Entry[2]` but read them
    through five other structure views and fixed `0xA0` strides. On PowerPC each record is 0xA0 bytes
    in every view. On AArch64 the definition is 0xB0 per record with `unk_24` at 0x30, while the
    views were 0xA0 or 0xA8 per record with `unk_24` at 0x28. They now share one type from
    `include/rel/main_rel/memcard_card.h`. `abi-check` compares declarations across files, not casts
    inside one, so it could not see this.
17. **The address of a dead local** (M-041, found on Ryujinx, fixed in `245e49a7d`): three LZSS
    decoders (`live_camera.c`, `som.c`, `rel/sample/_prolog.c`) ended with `return &size;` and their
    callers read the value after the return. MWCC on PowerPC let the read find the dead stack slot
    intact. GCC returns NULL for such an address, and where it inlines the call it compiles the read
    as a load from 0. The game is built with `-w`, so the `-Wreturn-local-addr` warning was not shown.
    The same commit made `replay.c`'s byte view of a `ReplayEntry *` `may_alias`: under GCC's
    type-based aliasing the caller's pointer stayed NULL. Many files still read typed objects through
    byte views (`memcard.c` has dozens), so the port compiles game code with
    `-fno-strict-aliasing` (`src/tools/compile_game.py`), as the decomp recommends in
    `docs/PORTABLE_TYPES.md`. MWCC never used type-based aliasing.
18. **A loader object that grew** (M-042, found on Ryujinx, fixed in `c43b274fa`): `load.c`'s
    `fn_1_45730` fills a `LoadFile`, which holds an `AvFile` and is 0x88 bytes on AArch64 since M-038.
    About twenty callers passed a stack buffer of 0x58 to 0x60 bytes, or a private type, and the
    loader wrote past it. They now declare one `LoadFile` from `include/rel/main_rel/loadfile.h`.
19. **One retail object, several storages** (M-043, decomp scope R2, in progress): for matching, a
    function split out of its retail translation unit defines its own copy of each object it
    touches (`fzgx_obj_lbl_…`, `lbl_…__fzgx_offset_N`). The matching build binds every copy to the
    retail address; linked as C, each copy is separate storage. `link_game.py` counts them
    ([link_e1b321d0f.md](reports/link_e1b321d0f.md), "Retail objects defined more than once"). There were
    489 at `8e3151434`, among them main_rel's load table `lbl_1_bss_384D8` with eleven copies: the
    archive loader filled one and the reader read another. By that count there are 80 at `ee372625b` and 111 at `cce01cffc` and `e40aa622b` (118 from `ddd53323b` to `0c06854e3`); the sound state `lbl_1_bss_6EAD0` is no longer among them.
    `a9e87bf76` made `load.c`'s state one typed object per retail object, and `b0c619d57`'s codemod
    turned the pointer-free copies into aliases of their owner outside MWCC.
    From `ee372625b` the tool also sees copies named `<function>__lbl_*` (no `fzgx` marker) and counts the
    retail definition as one more storage: 254 split objects (bss 142, data 99, rodata 13). The first
    the game meets is main_rel's mode state (M-050): `fn_1_ECC` reads its own copy of the pending
    mode, which stays 0 from `.bss`, and loads `fze.advertise.rel`, which the USA disc lacks.
    `bcd0c2a9d` made the mode state one object and aliased more copies: 123 from `9c81825b4` to `233ecb4dc`, 119 at `c0ed0790e` and `1108ee231` after the LP64 audit lots (`cc31fb752`). The title's `_prolog` writes its
    state the same way M-050's mode state was written, through one view of `lbl_8_bss_0` over
    several retail objects: its task pools landed in another object, and the title's task runner
    read 0 (M-056, fixed in `007868f0d`; 117 split objects at `6cff9afe3`). The X/P lots of the LP64 audit
    (`fca87d122`) gave owners to ranges that relied on link adjacency: 63 at `1306f8689` and `7b0ea8dd5`, 62 at `b57f8d4d6`, `c5c21abf9`, `60c6e5b85` and `1bb31d8da`, 61 at `3cf2aebad`, `da0b4b0af`, `a7f9ff445`, `bf3ac65fb`, `4fa80e16e` and `f04f46a66`, 60 at `0c150c85a`, `ae4996421`, `77554535f`, `fc5340282` and `232f2dc3d`, 56 at `5c6638905` and `77db8c473`, 55 at `d1e0b7ac4`, `b4f661d35`, `b4b194c0b` and `a259a586d`, 34 at `e1b321d0f`, `9e84d2ec2`, `559a35fb6`, `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a` and `a54c17c07` (the screen fade channels and other copies merged), 41 at `9821e4f78` and `c5ec3810f` (the decomp's `scaffold_audit.py` aliased the copies game code reads). The motion loader `fn_1_9D420` reads its five motion names from such
    a copy, zero-filled outside MWCC, and calls `strlen` on NULL (M-079, fixed in `c557e0a1d`). The burner keeps the stage work block in
    its own copy of `lbl_1_data_2A7E0`, so the stage callbacks read a NULL `unk_3C` (M-083, fixed in `aeff80a22`); `fn_1_9A508` reads the
    stage index from another, static copy that nothing writes (M-085, fixed in `7b845f16d`). A pool string copy sized by
    the gap to the next copy can lose its terminator: `fn_1_7ACDC`'s course map name format is cut
    after `"%sst%02d"` (M-076, fixed in `8e58e3a8f`), and the burner's `"%s%s"` (M-081, fixed in `58f0c8c18`). Pools
    initialised as big-endian `u32` words but read through a byte view come out with every four
    bytes reversed on a little-endian host: the burner's file name formats and stage indexes (34
    such pools in seven files, M-081, fixed in `58f0c8c18` and `47e0a0943` with the same class
    across the tree). Retail data typed as `u16` arrays but read as `s32` has the same fault: the
    burner's filter types (M-082, fixed in `94466d3da`). The archive loader `fn_1_12A350` finds its strings at
    offsets from `lbl_1_data_40600`, a 4-byte object once linked as C, so it misses the `.lz` suffix
    and hands compressed archives to `ARCInitHandle` (M-071, fixed in `4e2d65d09`). The name entry's NG-word filter read two
    such copies of its word tables, zero-filled, through NULL pointers (M-063, fixed in `8685196ad`).
20. **Disc data read natively** (M-044, found on Ryujinx, fixed in `50f0155f9`): the first asset
    parser the game reaches, `fn_1_47AD4` (`bitmap.c`), read the texture count of
    `bmp_e/bmp_com.tpl.lz` natively. The count is 19, read as 0x13000000, which gave an arena
    request of 0x60000000 bytes, and the function kept the bank's pointers in 32-bit words. By owner
    decision (2026-12-01), game code reads disc data big-endian through the decomp's
    `include/fzgx_endian.h`, and the port converts no file. Each parser the game reaches gets a
    request. No compiler or type check can find these: they show one at a time, as the game reaches
    each format. The REL header that main_rel's own module loader reads before `OSLink` is one
    more (M-052): its bss size, 0x556 on the disc, read as 0x56050000, became the size of a heap
    block resize. `make heapcheck-nro` reported it at the resize itself. A structure that describes
    disc data must not hold pointers: `Fn1A5AA0Section`'s function-pointer field moved the next
    header field from 0x48 to 0x50 on AArch64, and the big-endian read then fetched the wrong word.
    The AV library's model loader is the next one (M-059): `fn_80078DA8` (`avdisp_tail.c`) relocates
    a `.gma` file in place from its native header, and the first menu model file (`init/sel.gma`)
    sent it 2.5 GiB away. The words it relocates are MMU handles (`FZGX_MMU_HANDLE`, 32 bits),
    not addresses: every reader must translate them with `FZGX_MMU_ADDR`, and the selection screen's
    `fn_1_133E04` dereferenced one directly (M-061).
21. **A value built in a register, read back byte-reversed** (M-045, found on Ryujinx, fixed in
    `fc7a0bfba`): two LZSS loaders (`live_camera.c`'s `fn_1_12B88`, `som.c`'s `fn_1_1304C`)
    assembled the header high byte first in a register, stored it and read it back with `__lwbrx`.
    On PowerPC that yields the file's little-endian value; on a little-endian host it yielded the
    byte-reversed one. For `game/cardata.lz` the compressed end became 0x12170008 instead of 0x171A,
    the decoder wrote hundreds of megabytes past its output, and Ryujinx's picture froze with the log
    silent.
22. **Structures cleared with their PowerPC size** (M-046, fixed in `1bf8c8bf2`): `adx_tlk.c` clears an ADXT handle with
    `memset(…, 0, 192)`, its PowerPC size; on AArch64 the handle is 0x118 bytes. Like the padded
    SDK structures of M-038, a literal size in a `memset` or `memcpy` is invisible to every check.
    So is a literal size given to an allocator (M-054): the task-node pool is allocated as 0x173C
    bytes in the title, sel and winning modules and needs 0x2420 on AArch64. `make heapcheck-nro`
    named it: the corrupted cell header, and the 0x173C block from `title.c:230` just below it.
    A declaration without a prototype (`extern s32 f();`) hides the same kind of mismatch from GCC's
    LTO merging: `sound.c` passed the sound engine's work buffer to `fn_80068BFC`, which takes it as
    `u32` (M-055). The other callers kept the PowerPC sizes as literals: main_rel's
    `game.c` allocates its three pools as 0x215C, 0x161C and 0x80C bytes, and its 20-node pool
    (0xE68 bytes on AArch64) overwrote the next heap cell right after the memory card load; the
    option, pilotpoint, replay, car_colchg, interview, profile and movie modules do the same
    (M-066, fixed in `88e28cf48`). The motion loader `fn_1_9D420` allocates its two tables of five
    pointers as 0x14 bytes (M-077, fixed in `28aea28b3`). The four track-query records of each machine are allocated as
    0xC0 bytes in `car.c` and cleared with the 0xC8-byte `sizeof` of their type on AArch64 (M-068, fixed in `3440709ff`, where the decomp's
    `lp64_audit.py` and `ppcoffset_fix.py` also rewrote 99 raw offsets and sizes). The race's 30 shadow
    maps are allocated as `count * 0x4c` in `car.c` and set up as `ShadowMap`, 0x60 bytes on AArch64
    (M-074, fixed in `d12d8d9a8`).
23. **Objects declared larger than they are defined** (M-047, found on Ryujinx, fixed in
    `b80cc72c9`): `sasnd.h` declares
    the sound engine's track table `SndTrack[16]`, 0x580 bytes on AArch64, and its data unit defines
    `u8[1344]`, the PowerPC 0x540. Initialising the 16 tracks writes 0x40 bytes past it, onto the
    heap's state in the port's link: the heap switches to a context that does not exist and
    `HeapArray` becomes 0xFFFF0000FFFF0000. The crash moved with each trace build because each
    build lays the objects out differently. It looked like a race, and it is not one.
    `abi_check.py` now compiles a `sizeof` probe for every data declaration against the defining
    object's size, and listed 180 such declarations at `0c06854e3` ([abi_0c06854e3.md](reports/abi_0c06854e3.md),
    `overflow`). `1bf8c8bf2` fixed 173 of them; 7 are left at `e40aa622b`, and the heap's state is no
    longer overwritten.
24. **Interface tables whose reserved words stay 32-bit** (M-048, found on Ryujinx, fixed in
    `bb961e5a9`): CRI's stream
    joints and the movie player call through tables that start with three reserved words. The
    readers declare them pointer-sized (`void *reserved[3]`), the data units `u32`. On AArch64
    every function after them sits one slot off for the reader: ADXT create asks the ring
    buffer for its data count (`get_count`, two arguments) and calls `get_chunk` (four
    arguments), which stores its result through a NULL fourth argument. The reader reaches the
    table through an object's pointer, not by its name, so `make abi-check` cannot see it.
25. **Values used from functions defined `void`** (M-049, found on Ryujinx, fixed in `7e43d7b89`,
    6 left): MWCC's void wrappers
    that end in a call left the callee's r3 for a caller that declares a return value. The display's
    allocation wrapper `fn_80071794` also passed its size to the hook only through r3; on AArch64
    the hook got the hook's own address as a size, and the caller got 0. GCC's LTO merging is silent
    when only the return type differs, so `abi_check.py` scans the sources for such uses: 105 of
    86 functions at `cce01cffc`, most of them working only while GCC makes the last call a tail call.
26. **Code that walks structures by PowerPC byte offsets** (M-051, found on Ryujinx, fixed in
    `89f1afd68`): `heap.c`'s
    block resize `fn_80009CD4` reads and writes the heap's cells and descriptors as `u32` words at
    their PowerPC offsets (header 32 bytes, `next` at +4, 12 bytes per descriptor), while the rest of
    the file uses the typed `Cell` and `HeapDesc` (0x30 and 0x18 bytes on AArch64). The links it
    writes are pointers cut to 32 bits; the first one read back faulted at 0x326000. Like the
    literal sizes of item 22, no type check sees such offsets: they show one at a time. The title's
    name entry is another (M-060): `fn_8_EFA4` reads its menu entries at `+ 0x14` per entry and its
    pointers at +4 to +16, while the same file types the table as `MenuEntry`. Its exit,
    `fn_8_FF9C`, reads the name-entry object's task handles at +4 and +24 past two `uptr` fields
    (M-064). The memory card task runner calls its state handlers from a table of pointers indexed
    with `state << 2` (M-065, fixed in `f89145bab`). The machine reset `fn_1_22F90` writes the
    whole body by PowerPC offsets and reads its four pointer slots at `+ 0x488` in 4-byte steps,
    where `CarBody` has them at 0x490 in 8-byte steps (M-067, fixed in `f566a7f6f`). The CPU
    set-up `fn_1_C489C` reads the CPU block pointer at 0x484, where `CarBody` has it at 0x488
    (M-069, fixed in `766bb2826`).
27. **Local views of a data table** (M-053, found on Ryujinx): `title.c`'s `fn_8_B7C` reads the
    submode table `lbl_8_data_318` through a structure of its own, cast from the table's address,
    with PowerPC widths (16 bytes per entry, two function pointers in `u32`). The table's type has
    32-byte entries on AArch64, so the reader called a name string as a function. A cast hides the
    view from GCC's type merging; only the run finds it. A table of object addresses does the same
    for stores (M-057): main_rel's arena split writes each work area's address through a `u32 *`
    taken from such a table, into objects every file declares `u32`, and the file loader later read
    into the low half of the address. The title's name entry had two such views of its option
    table: `fn_8_EFA4` by byte offsets (M-060) and `fn_8_DD64` through a local structure of 32
    bytes on AArch64 for entries of 40 (M-062). Objects get such views too: the burner object's init
    read its owner pointer as a `u32` at 0x48 (M-072), and the driver model object has three views
    that agree on PowerPC only, so on AArch64 `fn_1_A7B5C` stores floats at 0x10C-0x11F where
    `FnA7E60Object` keeps the model and texture pointers (M-075, fixed in `7cbae3891`). The motion
    loader walks the course's 0x58-byte `ColiSub54` records through its own 0x50-byte view (M-080, fixed in `7afb3aad6`).
    The CPU line builder reads `ColiWork.probes` at its PowerPC offset, 0x6C bytes early, because
    `ColiContact` holds a pointer (M-086, fixed in `d040f90af`). The course's CPU zone table stays in
    disc byte order, so its -1.0 terminator is never found and the line builder loops (M-087, fixed in `0ef676d61`). `enemy_ctrl.c` steps
    through the machines with a 0x628-byte `Machine` view where `CarBody` is 0x640 bytes, and writes
    through the `ai` pointers it misreads (M-088, fixed in `16fb26b4d`). The ADX stream server then
    gets a CVFS handle with `0x3D800` in its high half and 0 in its low half (M-089, fixed in `241f10025`:
    `adx_sje.c` wrote the buffer size at the PowerPC offset of `read_size`), and the AV logo's
    fade-out came out red, its alpha ramp in the red channel (M-090, fixed in `4a94ff096`). The two
    CVFS device vtables are typed with `u32` words for their last slots, so `cvFsOpen` calls a slot
    that lies past them (M-091, fixed in `8d6547fee`). At the attract demo's race start,
    `fn_1_2E268` reads 28 racer pointers of `lbl_1_bss_3C30.unk_2C` that one bulk write of 4-byte
    floats has overwritten (M-092, fixed in `bb9bc9725`: `game.c` walked the `CarBody` array through a 0x628-byte
    `Racer`). The wheel suspension step then passes the low half of `CarBody.unk_498` as a pointer (M-093,
    fixed in `986bfc935`), and `fn_1_FB87C` hands texture-object handles to `GXInitTexObjLOD` (M-094,
    fixed in `986bfc935`). Before the race's first frame, `fn_1_864E8` then faults reading the camera
    target's machine flags (M-095, fixed in `d9b23c85f`: the other units indexed the machine array at a 0x620 stride).
    `bg_san.c` `fn_1_D8FC4` then stores the stage's spot-light pointers as 4-byte words, and
    `cloth.c` `fn_1_1030D4` dereferences their low half (M-096, fixed in `4a834e917`).
    Several callers of the order-table allocator `fn_1_548AC` then pass PowerPC node sizes (12 bytes for
    a 24-byte node), so a node's context overwrites the next node's `next` (M-097, fixed in `4791cfaf3`).
    The race task's wheel collision query then faults at 0 inside `coli.c` `fn_1_17098` (M-098, not seen
    at `f53c4ff39` once `OrdTblWork` and `ColiWork` stopped overlapping in the shared work block). A
    watch thread then found a source of corruption: `_prolog.c` hands the order table the low half of
    an 8-byte arena pointer through a `u32` view of `lbl_1_bss_C`, so its nodes land in unmapped low
    memory (M-099). `bg_for.c` `fn_1_DCBF4`, another stage's light hook, keeps M-096's `s32` light
    pointer, so `cloth.c` `fn_1_1030D4` still faults at `0x900000` on some runs (M-100). With M-099
    and M-100 fixed (`38c84bf68`), something writes a 16-byte record over the order table's first
    head every frame, and the draw walk then calls it (M-101, not seen at
    `6ebe4d985` once `background.c`'s table split used `OrdTblWork`'s members). Three runs there
    still fault in three places before the race's first frame (M-102). One of them is a stack
    overwrite: `live_camera.c` `fn_1_EE44` gives `fn_8006F4E0` a single `s16` where it writes three (M-103). Both are fixed at
    `b2cb0efe9`, where all three runs fault in the same place: `background.c` keeps a stage object's
    MMU handle in `lbl_1_data_2A7E0.unk_7C` and reads through it (M-104). That is fixed at `ae1ef0fb0`; there M-101 comes back in two runs of
    three (one of them first read as a `burner.c` `fn_1_98F28` fault: the record had also
    overwritten `entries[1].next`, which the walk followed after that callback), and the third
    faults in `ARStartDMA` with `som.c`'s NULL buffer as destination: heap 2 could not give
    `fn_1_1304C` its two 32 KB stream buffers, and a `4feb4aad7` run shows heap 2 overwritten too
    (M-105). A boot fault at `0xFF`
    that some relinks showed is `lg.c`'s force-feedback block, 0x1508 bytes on the host in a
    0x11F8-byte slot: its init writes 0x310 bytes past `lbl_80199670` at every boot (M-106, fixed
    in `eaa11d5f2`: the entries take the host size, 0x1558). At `2b2c2ac3f` and `4feb4aad7` all six
    runs fault in the order-table walk on M-101's record, and M-105 is not seen. That record is a
    `LoadEntry`: `objput.c` hands the loaders a 100-byte file handle, `lbl_1_bss_6C7DC`, while the
    host `LoadFile` is 0x80 bytes, and `fn_1_45730` writes its entry at +0x70, over the order table
    that follows (M-101, fixed in `6f79bd094`). At `809795972` the race task runs: two runs
    of three fault in M-098's wheel collision query, the third on heap 2's shortage (M-105). At `8c17437c0` both are fixed (M-098's `TrackQuery`
    cursor swap went through a `u32 *`, swapping the halves of a pointer), and the race runs into
    three new faults (M-107). At `1083daa2f` two of them are gone; the load queue's NULL
    `LoadWork.block` (M-107 #1) remains, an effect view and `car.c` `fn_1_892FC` fault next
    (M-108), and heap 2's corruption shows again at a repeatable place (M-105). At `3124ae2e0` a run goes
    on for the first time: 197 s, frame 10,200, the title screen with its logo and "press start"
    over a 3D scene that stays black but for a few points (68 draws, 105 textures a frame); another
    run hangs in the port's frame queue, and one faults on two MMU handles read as a pointer
    (M-109). At `7f25e6747` (M-109 fixed, GCMF headers read big-endian) the title's 3D scene renders: the
    logo over the track, then a machine (up to 128 draws and 235 textures a frame); two runs of three
    run the 150 s without a fault, the third faults in the burner draw task on a NULL pool pointer
    (M-110). At `d47b60687` (M-110 and M-107 #1 fixed: a car event record kept half of a `CarBody` pointer)
    neither shows again; the title screen's 3D scene comes up, with frames of up to 210,333 vertices and 2,995
    states that the port's per-frame GPU buffers cannot hold, and two runs of three fault in the
    sound engine on a big-endian sound-bank offset read natively (M-111). At `c7820da5b` (M-111 fixed)
    every run faults earlier, before frame 600, in the sound-engine tick: a voice slot in use has a
    NULL AX voice (M-112). At `e8d07ad91` (M-112 fixed) every run faults one call deeper in the same
    tick: an active voice with a NULL note header `hdr` (M-113). At `6c391e907` (M-113 fixed: the
    engine's voice updates take the interrupt lock) no run faults for the first time; from frame 374
    the title screen's lightning scene (up to 212,161 vertices, 3,018 states and 60 copies) is
    skipped by the port's per-frame GPU buffers (976 and 986 frames in two runs). With those buffers
    enlarged (32 MiB of vertices, 16 MiB of uniforms, 4 MiB of commands a slot) the scene is drawn,
    and every run then faults at its first sound command after it: `fn_8005CBF4` hands a NULL AX
    voice to `AXSetVoiceState` (M-114, M-112's window on another path). At `f1c1cb694` (M-114 fixed)
    no run faults: the title's lightning scene is drawn, at about 1.4 frames a second on Ryujinx
    (frames 374 to 600 take some 156 s), the game thread busy in the port's CPU vertex decoding.
    At `559a35fb6` (GCMF radii read big-endian in the effect culling) the title scene is unchanged: frame
    600 still has 916 to 923 draws and 129,441 to 129,663 vertices, and no run faults. The first
    console run (port `dff69d0`, decomp `f1c1cb694`) stops 0.9 s after `entering main`: `_prolog.c`'s
    `fn_1_814` writes into the string literal `"ja.gmo"`, which GCC puts in read-only `.rodata`
    (M-115); Ryujinx does not enforce that protection. At `9e84d2ec2` (M-115 fixed: the name is built in a
    writable copy) the store goes to `.data` and the second console run reaches frame 304 (title),
    then faults on a `LoadFile *` that `avload.c` `fn_80071484` keeps in an `s32` (M-116): Ryujinx
    loads the executable below 4 GiB, where a pointer into `.bss` cut to 32 bits still works. At
    `e1b321d0f` (M-116 fixed: the handle is a `void *`) the ELF keeps it in 64-bit registers, the three
    Ryujinx runs end without a fault and one reaches frame 900 (1,177 draws) for the first time.
    The burner's model filter
    `fn_1_9CF78` walks the loaded `.gma` entries, 8-byte pairs of handles, as 16-byte `{s32, char *}`
    records (M-082, fixed in `94466d3da`), and its list of groups, `lbl_1_data_2CC30`, ends with a
    4-byte `u32` where it reads an 8-byte pointer (M-084, fixed in `260554a83`).
28. **Unsigned indexes that go below zero** (M-058, found on Ryujinx): `ghost.c`'s `fn_1_F2740`
    reads a 30-word time table at `(a - 1) * 6 + b` with `u32` operands, and its caller passes
    `a == 0`. PowerPC adds the wrapped index to a 32-bit address and reads the 24 bytes before the
    table (the end of the previous retail table); AArch64 zero-extends it and reads 16 GiB away.
    The same expression is harmless in a 32-bit build, so neither the probe nor the type checks
    see it, and keeping retail's values also needs the two tables kept adjacent (item 19).

## Consequence for the Switch port

1. The game links into the NRO (`make game-nro`) and, on Ryujinx with the USA disc, starts: the
   launcher mounts the disc, starts audio and the renderer and enters the game's `main`, which
   gets past its set-up (M-030 to M-032), keeps its 64-bit arena (M-033 to M-035, `94a17a97d`),
   runs `OSInit`, `DVDInit`, `VIInit`, `VIConfigure`, the whole of `GXInit`, the display set-up of
   `fn_80071D30` (M-036, M-037), switches GX FIFOs (`fn_8006FD1C`), reads `fze.str` and the sample
   module `fze.sample.rel` (M-038), whose `_prolog` decrypts `enemy_line/line__.bin` (M-039). It
   then links module 1 (`main_rel`), runs its `_prolog` and loads and decodes its first font
   (M-040, M-041).
2. It gets further with M-045 fixed: it maps the car table (`mmu: 0x23800000-0x23806000`), creates
   the sound threads and stops in the sound start-up (`fn_1_9FFD8`, `sound.c`). There the sound
   engine's track table, defined at its PowerPC size, overwrites the heap's state (M-047).
3. R1 (TU collapse) is down to 48 common sites, all in SDK code the port replaces.
4. Game code is compiled with `-fcommon` (MWCC's tentative definitions) and
   `-fno-strict-aliasing` (MWCC never used type-based aliasing; item 17). The port supplies
   `src/compat/` (intrinsics, the decomp's `fzgx_platform_*` hooks, the CodeWarrior runtime).
5. Platform layer: GX → deko3d, OS/DVD/CARD/PAD/AR/AX → libnx, all written, with GX's sync and PE
   functions and the rest of the SDK's OS (`os_sdk.c`). The memory card is written
   (`src/platform/card/`, see [ARCHITECTURE.md](ARCHITECTURE.md)).
