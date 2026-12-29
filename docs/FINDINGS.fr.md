> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `016f811a4`, 2026-12-29)

Chiffres bruts : [probe_016f811a4.md](reports/probe_016f811a4.md), avec src/compat :
[probe_compat_016f811a4.md](reports/probe_compat_016f811a4.md) (runs précédents : [probe_ba799e318.md](reports/probe_ba799e318.md), [probe_compat_ba799e318.md](reports/probe_compat_ba799e318.md), [probe_572c1dec7.md](reports/probe_572c1dec7.md), [probe_compat_572c1dec7.md](reports/probe_compat_572c1dec7.md), [probe_d7054f7dd.md](reports/probe_d7054f7dd.md), [probe_compat_d7054f7dd.md](reports/probe_compat_d7054f7dd.md), [probe_d6e47122c.md](reports/probe_d6e47122c.md), [probe_compat_d6e47122c.md](reports/probe_compat_d6e47122c.md), [probe_537217cfe.md](reports/probe_537217cfe.md), [probe_compat_537217cfe.md](reports/probe_compat_537217cfe.md), [probe_2cd8f17bc.md](reports/probe_2cd8f17bc.md), [probe_compat_2cd8f17bc.md](reports/probe_compat_2cd8f17bc.md), [probe_69f61a34d.md](reports/probe_69f61a34d.md), [probe_compat_69f61a34d.md](reports/probe_compat_69f61a34d.md), [probe_e918c15a7.md](reports/probe_e918c15a7.md), [probe_compat_e918c15a7.md](reports/probe_compat_e918c15a7.md), [probe_818ad51fc.md](reports/probe_818ad51fc.md), [probe_compat_818ad51fc.md](reports/probe_compat_818ad51fc.md), [probe_42d454bf0.md](reports/probe_42d454bf0.md), [probe_compat_42d454bf0.md](reports/probe_compat_42d454bf0.md), [probe_fbc5b3c4b.md](reports/probe_fbc5b3c4b.md), [probe_compat_fbc5b3c4b.md](reports/probe_compat_fbc5b3c4b.md), [probe_0f9133b65.md](reports/probe_0f9133b65.md), [probe_compat_0f9133b65.md](reports/probe_compat_0f9133b65.md), [probe_85cdaeea0.md](reports/probe_85cdaeea0.md), [probe_compat_85cdaeea0.md](reports/probe_compat_85cdaeea0.md), [probe_047814407.md](reports/probe_047814407.md), [probe_compat_047814407.md](reports/probe_compat_047814407.md), [probe_b1272836e.md](reports/probe_b1272836e.md), [probe_compat_b1272836e.md](reports/probe_compat_b1272836e.md), [probe_db735dc8e.md](reports/probe_db735dc8e.md), [probe_compat_db735dc8e.md](reports/probe_compat_db735dc8e.md), [probe_a980f8503.md](reports/probe_a980f8503.md), [probe_compat_a980f8503.md](reports/probe_compat_a980f8503.md), [probe_2a82aac14.md](reports/probe_2a82aac14.md), [probe_compat_2a82aac14.md](reports/probe_compat_2a82aac14.md), [probe_9e803249d.md](reports/probe_9e803249d.md), [probe_compat_9e803249d.md](reports/probe_compat_9e803249d.md), [probe_22d7b12f8.md](reports/probe_22d7b12f8.md), [probe_compat_22d7b12f8.md](reports/probe_compat_22d7b12f8.md), [probe_fdd1b514c.md](reports/probe_fdd1b514c.md), [probe_compat_fdd1b514c.md](reports/probe_compat_fdd1b514c.md), [probe_919588c0a.md](reports/probe_919588c0a.md), [probe_compat_919588c0a.md](reports/probe_compat_919588c0a.md), [probe_3443539d8.md](reports/probe_3443539d8.md), [probe_compat_3443539d8.md](reports/probe_compat_3443539d8.md), [probe_a945a2e00.md](reports/probe_a945a2e00.md), [probe_compat_a945a2e00.md](reports/probe_compat_a945a2e00.md), [probe_fdc843ae4.md](reports/probe_fdc843ae4.md), [probe_compat_fdc843ae4.md](reports/probe_compat_fdc843ae4.md), [probe_55c51fd49.md](reports/probe_55c51fd49.md), [probe_compat_55c51fd49.md](reports/probe_compat_55c51fd49.md), [probe_e774068e2.md](reports/probe_e774068e2.md), [probe_compat_e774068e2.md](reports/probe_compat_e774068e2.md), [probe_1e7d3acd8.md](reports/probe_1e7d3acd8.md), [probe_compat_1e7d3acd8.md](reports/probe_compat_1e7d3acd8.md), [probe_4a92599a1.md](reports/probe_4a92599a1.md), [probe_compat_4a92599a1.md](reports/probe_compat_4a92599a1.md), [probe_48de627c9.md](reports/probe_48de627c9.md), [probe_compat_48de627c9.md](reports/probe_compat_48de627c9.md), [probe_4e6283bd7.md](reports/probe_4e6283bd7.md), [probe_compat_4e6283bd7.md](reports/probe_compat_4e6283bd7.md), [probe_c3485e8a0.md](reports/probe_c3485e8a0.md), [probe_compat_c3485e8a0.md](reports/probe_compat_c3485e8a0.md), [probe_a731bc4e0.md](reports/probe_a731bc4e0.md), [probe_compat_a731bc4e0.md](reports/probe_compat_a731bc4e0.md), [probe_e86c72736.md](reports/probe_e86c72736.md), [probe_compat_e86c72736.md](reports/probe_compat_e86c72736.md), [probe_8f532c4e3.md](reports/probe_8f532c4e3.md), [probe_compat_8f532c4e3.md](reports/probe_compat_8f532c4e3.md), [probe_dfc444cd2.md](reports/probe_dfc444cd2.md), [probe_compat_dfc444cd2.md](reports/probe_compat_dfc444cd2.md), [probe_c6584438c.md](reports/probe_c6584438c.md), [probe_compat_c6584438c.md](reports/probe_compat_c6584438c.md), [probe_23b315e8b.md](reports/probe_23b315e8b.md), [probe_compat_23b315e8b.md](reports/probe_compat_23b315e8b.md), [probe_9ca80445e.md](reports/probe_9ca80445e.md), [probe_compat_9ca80445e.md](reports/probe_compat_9ca80445e.md), [probe_b34ee6931.md](reports/probe_b34ee6931.md), [probe_compat_b34ee6931.md](reports/probe_compat_b34ee6931.md), [probe_4dc02337c.md](reports/probe_4dc02337c.md), [probe_compat_4dc02337c.md](reports/probe_compat_4dc02337c.md), [probe_cd3251674.md](reports/probe_cd3251674.md), [probe_compat_cd3251674.md](reports/probe_compat_cd3251674.md), [probe_9d0c8d954.md](reports/probe_9d0c8d954.md), [probe_compat_9d0c8d954.md](reports/probe_compat_9d0c8d954.md), [probe_db0e9e879.md](reports/probe_db0e9e879.md), [probe_compat_db0e9e879.md](reports/probe_compat_db0e9e879.md), [probe_e72c1fb03.md](reports/probe_e72c1fb03.md), [probe_compat_e72c1fb03.md](reports/probe_compat_e72c1fb03.md), [probe_8556d5ac3.md](reports/probe_8556d5ac3.md), [probe_compat_8556d5ac3.md](reports/probe_compat_8556d5ac3.md), [probe_d9a66023c.md](reports/probe_d9a66023c.md), [probe_compat_d9a66023c.md](reports/probe_compat_d9a66023c.md), [probe_e6adb411a.md](reports/probe_e6adb411a.md), [probe_compat_e6adb411a.md](reports/probe_compat_e6adb411a.md), [probe_0d2b25352.md](reports/probe_0d2b25352.md), [probe_compat_0d2b25352.md](reports/probe_compat_0d2b25352.md), [probe_9466f1375.md](reports/probe_9466f1375.md), [probe_compat_9466f1375.md](reports/probe_compat_9466f1375.md), [probe_f0e1b64db.md](reports/probe_f0e1b64db.md), [probe_compat_f0e1b64db.md](reports/probe_compat_f0e1b64db.md), [probe_a3ffdbce3.md](reports/probe_a3ffdbce3.md), [probe_compat_a3ffdbce3.md](reports/probe_compat_a3ffdbce3.md), [probe_5c8f06724.md](reports/probe_5c8f06724.md), [probe_compat_5c8f06724.md](reports/probe_compat_5c8f06724.md), [probe_393435981.md](reports/probe_393435981.md), [probe_compat_393435981.md](reports/probe_compat_393435981.md), [probe_746026a3a.md](reports/probe_746026a3a.md), [probe_compat_746026a3a.md](reports/probe_compat_746026a3a.md), [probe_e58bb25f4.md](reports/probe_e58bb25f4.md), [probe_compat_e58bb25f4.md](reports/probe_compat_e58bb25f4.md), [probe_b0bbc69ae.md](reports/probe_b0bbc69ae.md), [probe_compat_b0bbc69ae.md](reports/probe_compat_b0bbc69ae.md), [probe_5e648b9c5.md](reports/probe_5e648b9c5.md), [probe_compat_5e648b9c5.md](reports/probe_compat_5e648b9c5.md), [probe_e1540c47c.md](reports/probe_e1540c47c.md), [probe_compat_e1540c47c.md](reports/probe_compat_e1540c47c.md), [probe_6412a170a.md](reports/probe_6412a170a.md), [probe_compat_6412a170a.md](reports/probe_compat_6412a170a.md), [probe_3dd44ca44.md](reports/probe_3dd44ca44.md), [probe_compat_3dd44ca44.md](reports/probe_compat_3dd44ca44.md), [probe_5d8b6a715.md](reports/probe_5d8b6a715.md), [probe_compat_5d8b6a715.md](reports/probe_compat_5d8b6a715.md), [probe_08f383034.md](reports/probe_08f383034.md), [probe_compat_08f383034.md](reports/probe_compat_08f383034.md), [probe_76e9d1059.md](reports/probe_76e9d1059.md), [probe_compat_76e9d1059.md](reports/probe_compat_76e9d1059.md), [probe_763f0b294.md](reports/probe_763f0b294.md), [probe_compat_763f0b294.md](reports/probe_compat_763f0b294.md), [probe_c0e413359.md](reports/probe_c0e413359.md), [probe_compat_c0e413359.md](reports/probe_compat_c0e413359.md), [probe_d4d8ded7b.md](reports/probe_d4d8ded7b.md), [probe_compat_d4d8ded7b.md](reports/probe_compat_d4d8ded7b.md), [probe_65a1dc000.md](reports/probe_65a1dc000.md), [probe_compat_65a1dc000.md](reports/probe_compat_65a1dc000.md), [probe_13070f56e.md](reports/probe_13070f56e.md), [probe_compat_13070f56e.md](reports/probe_compat_13070f56e.md), [probe_4de44cdf8.md](reports/probe_4de44cdf8.md), [probe_compat_4de44cdf8.md](reports/probe_compat_4de44cdf8.md), [probe_d67699c1c.md](reports/probe_d67699c1c.md), [probe_compat_d67699c1c.md](reports/probe_compat_d67699c1c.md), [probe_506c4d874.md](reports/probe_506c4d874.md), [probe_compat_506c4d874.md](reports/probe_compat_506c4d874.md), [probe_00ee9ce56.md](reports/probe_00ee9ce56.md), [probe_compat_00ee9ce56.md](reports/probe_compat_00ee9ce56.md), [probe_a2b798a98.md](reports/probe_a2b798a98.md), [probe_compat_a2b798a98.md](reports/probe_compat_a2b798a98.md), [probe_40e18c3d2.md](reports/probe_40e18c3d2.md), [probe_compat_40e18c3d2.md](reports/probe_compat_40e18c3d2.md), [probe_73231ba33.md](reports/probe_73231ba33.md), [probe_compat_73231ba33.md](reports/probe_compat_73231ba33.md), [probe_01793b53c.md](reports/probe_01793b53c.md), [probe_compat_01793b53c.md](reports/probe_compat_01793b53c.md), [probe_99894478d.md](reports/probe_99894478d.md), [probe_compat_99894478d.md](reports/probe_compat_99894478d.md), [probe_035186203.md](reports/probe_035186203.md), [probe_3281670bc.md](reports/probe_3281670bc.md), [probe_84c9b081b.md](reports/probe_84c9b081b.md), [probe_af37513ec.md](reports/probe_af37513ec.md), [probe_ccc9f1f22.md](reports/probe_ccc9f1f22.md), [probe_95b107f49.md](reports/probe_95b107f49.md), [probe_757efa3df.md](reports/probe_757efa3df.md), [probe_910cb4e8a.md](reports/probe_910cb4e8a.md), [probe_08ba58524.md](reports/probe_08ba58524.md), [probe_b68b64521.md](reports/probe_b68b64521.md), [probe_a3d98353b.md](reports/probe_a3d98353b.md), [probe_69e8ccefa.md](reports/probe_69e8ccefa.md), [probe_488a48720.md](reports/probe_488a48720.md), [probe_da5c2835a.md](reports/probe_da5c2835a.md), [probe_53a593ddf.md](reports/probe_53a593ddf.md), [probe_5c60fe8ff.md](reports/probe_5c60fe8ff.md), [probe_3365aa20e.md](reports/probe_3365aa20e.md), [probe_905dbc081.md](reports/probe_905dbc081.md), [probe_3415d496f.md](reports/probe_3415d496f.md), [probe_4905c63f9.md](reports/probe_4905c63f9.md), [probe_61a6c7b99.md](reports/probe_61a6c7b99.md), [probe_fe769c765.md](reports/probe_fe769c765.md), [probe_58be4b92e.md](reports/probe_58be4b92e.md), [probe_55c8f78e8.md](reports/probe_55c8f78e8.md), [probe_6525142af.md](reports/probe_6525142af.md), [probe_fc6b07e59.md](reports/probe_fc6b07e59.md), [probe_429c8c5ca.md](reports/probe_429c8c5ca.md), [probe_d8277858c.md](reports/probe_d8277858c.md), [probe_e1b321d0f.md](reports/probe_e1b321d0f.md), [probe_9e84d2ec2.md](reports/probe_9e84d2ec2.md), [probe_559a35fb6.md](reports/probe_559a35fb6.md), [probe_f1c1cb694.md](reports/probe_f1c1cb694.md), [probe_6c391e907.md](reports/probe_6c391e907.md), [probe_e8d07ad91.md](reports/probe_e8d07ad91.md), [probe_c7820da5b.md](reports/probe_c7820da5b.md), [probe_d47b60687.md](reports/probe_d47b60687.md), [probe_7f25e6747.md](reports/probe_7f25e6747.md), [probe_3124ae2e0.md](reports/probe_3124ae2e0.md), [probe_1083daa2f.md](reports/probe_1083daa2f.md), [probe_8c17437c0.md](reports/probe_8c17437c0.md), [probe_809795972.md](reports/probe_809795972.md), [probe_4feb4aad7.md](reports/probe_4feb4aad7.md), [probe_2b2c2ac3f.md](reports/probe_2b2c2ac3f.md), [probe_ae1ef0fb0.md](reports/probe_ae1ef0fb0.md), [probe_b2cb0efe9.md](reports/probe_b2cb0efe9.md), [probe_6ebe4d985.md](reports/probe_6ebe4d985.md), [probe_38c84bf68.md](reports/probe_38c84bf68.md), [probe_f53c4ff39.md](reports/probe_f53c4ff39.md), [probe_ee114bb51.md](reports/probe_ee114bb51.md), [probe_e3fab6214.md](reports/probe_e3fab6214.md), [probe_142df4454.md](reports/probe_142df4454.md), [probe_662269b34.md](reports/probe_662269b34.md), [probe_1d35b8665.md](reports/probe_1d35b8665.md), [probe_9605b0b26.md](reports/probe_9605b0b26.md), [probe_decb1a785.md](reports/probe_decb1a785.md), [probe_837667198.md](reports/probe_837667198.md),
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
Analyse au niveau de l'édition de liens : [link_016f811a4.md](reports/link_016f811a4.md), [link_ba799e318.md](reports/link_ba799e318.md), [link_572c1dec7.md](reports/link_572c1dec7.md), [link_d7054f7dd.md](reports/link_d7054f7dd.md), [link_d6e47122c.md](reports/link_d6e47122c.md), [link_537217cfe.md](reports/link_537217cfe.md), [link_2cd8f17bc.md](reports/link_2cd8f17bc.md), [link_69f61a34d.md](reports/link_69f61a34d.md), [link_e918c15a7.md](reports/link_e918c15a7.md), [link_818ad51fc.md](reports/link_818ad51fc.md), [link_42d454bf0.md](reports/link_42d454bf0.md), [link_fbc5b3c4b.md](reports/link_fbc5b3c4b.md), [link_0f9133b65.md](reports/link_0f9133b65.md), [link_85cdaeea0.md](reports/link_85cdaeea0.md), [link_047814407.md](reports/link_047814407.md), [link_b1272836e.md](reports/link_b1272836e.md), [link_db735dc8e.md](reports/link_db735dc8e.md), [link_a980f8503.md](reports/link_a980f8503.md), [link_2a82aac14.md](reports/link_2a82aac14.md), [link_9e803249d.md](reports/link_9e803249d.md), [link_22d7b12f8.md](reports/link_22d7b12f8.md), [link_fdd1b514c.md](reports/link_fdd1b514c.md), [link_919588c0a.md](reports/link_919588c0a.md), [link_3443539d8.md](reports/link_3443539d8.md), [link_a945a2e00.md](reports/link_a945a2e00.md), [link_fdc843ae4.md](reports/link_fdc843ae4.md), [link_55c51fd49.md](reports/link_55c51fd49.md), [link_e774068e2.md](reports/link_e774068e2.md), [link_1e7d3acd8.md](reports/link_1e7d3acd8.md), [link_4a92599a1.md](reports/link_4a92599a1.md), [link_48de627c9.md](reports/link_48de627c9.md), [link_4e6283bd7.md](reports/link_4e6283bd7.md), [link_c3485e8a0.md](reports/link_c3485e8a0.md), [link_a731bc4e0.md](reports/link_a731bc4e0.md), [link_e86c72736.md](reports/link_e86c72736.md), [link_8f532c4e3.md](reports/link_8f532c4e3.md), [link_dfc444cd2.md](reports/link_dfc444cd2.md), [link_c6584438c.md](reports/link_c6584438c.md), [link_23b315e8b.md](reports/link_23b315e8b.md), [link_9ca80445e.md](reports/link_9ca80445e.md), [link_b34ee6931.md](reports/link_b34ee6931.md), [link_4dc02337c.md](reports/link_4dc02337c.md), [link_cd3251674.md](reports/link_cd3251674.md), [link_9d0c8d954.md](reports/link_9d0c8d954.md), [link_db0e9e879.md](reports/link_db0e9e879.md), [link_e72c1fb03.md](reports/link_e72c1fb03.md), [link_8556d5ac3.md](reports/link_8556d5ac3.md), [link_d9a66023c.md](reports/link_d9a66023c.md), [link_e6adb411a.md](reports/link_e6adb411a.md), [link_0d2b25352.md](reports/link_0d2b25352.md), [link_9466f1375.md](reports/link_9466f1375.md), [link_f0e1b64db.md](reports/link_f0e1b64db.md), [link_a3ffdbce3.md](reports/link_a3ffdbce3.md), [link_5c8f06724.md](reports/link_5c8f06724.md), [link_393435981.md](reports/link_393435981.md), [link_746026a3a.md](reports/link_746026a3a.md), [link_e58bb25f4.md](reports/link_e58bb25f4.md), [link_b0bbc69ae.md](reports/link_b0bbc69ae.md), [link_5e648b9c5.md](reports/link_5e648b9c5.md), [link_e1540c47c.md](reports/link_e1540c47c.md), [link_6412a170a.md](reports/link_6412a170a.md), [link_3dd44ca44.md](reports/link_3dd44ca44.md), [link_5d8b6a715.md](reports/link_5d8b6a715.md), [link_08f383034.md](reports/link_08f383034.md), [link_76e9d1059.md](reports/link_76e9d1059.md), [link_763f0b294.md](reports/link_763f0b294.md), [link_c0e413359.md](reports/link_c0e413359.md), [link_d4d8ded7b.md](reports/link_d4d8ded7b.md), [link_65a1dc000.md](reports/link_65a1dc000.md), [link_13070f56e.md](reports/link_13070f56e.md), [link_4de44cdf8.md](reports/link_4de44cdf8.md), [link_d67699c1c.md](reports/link_d67699c1c.md), [link_506c4d874.md](reports/link_506c4d874.md), [link_00ee9ce56.md](reports/link_00ee9ce56.md), [link_a2b798a98.md](reports/link_a2b798a98.md), [link_40e18c3d2.md](reports/link_40e18c3d2.md), [link_73231ba33.md](reports/link_73231ba33.md), [link_01793b53c.md](reports/link_01793b53c.md), [link_99894478d.md](reports/link_99894478d.md), [link_035186203.md](reports/link_035186203.md), [link_3281670bc.md](reports/link_3281670bc.md), [link_84c9b081b.md](reports/link_84c9b081b.md), [link_af37513ec.md](reports/link_af37513ec.md), [link_ccc9f1f22.md](reports/link_ccc9f1f22.md), [link_95b107f49.md](reports/link_95b107f49.md) (précédentes : [link_757efa3df.md](reports/link_757efa3df.md), [link_910cb4e8a.md](reports/link_910cb4e8a.md), [link_6c553de75.md](reports/link_6c553de75.md), [link_5aa8e4b5d.md](reports/link_5aa8e4b5d.md), [link_b0a3ccf25.md](reports/link_b0a3ccf25.md), [link_6c850dd13.md](reports/link_6c850dd13.md), [link_08ba58524.md](reports/link_08ba58524.md), [link_b68b64521.md](reports/link_b68b64521.md), [link_a3d98353b.md](reports/link_a3d98353b.md), [link_69e8ccefa.md](reports/link_69e8ccefa.md), [link_488a48720.md](reports/link_488a48720.md), [link_da5c2835a.md](reports/link_da5c2835a.md), [link_53a593ddf.md](reports/link_53a593ddf.md), [link_5c60fe8ff.md](reports/link_5c60fe8ff.md), [link_3365aa20e.md](reports/link_3365aa20e.md), [link_905dbc081.md](reports/link_905dbc081.md), [link_3415d496f.md](reports/link_3415d496f.md), [link_4905c63f9.md](reports/link_4905c63f9.md), [link_61a6c7b99.md](reports/link_61a6c7b99.md), [link_fe769c765.md](reports/link_fe769c765.md), [link_58be4b92e.md](reports/link_58be4b92e.md), [link_55c8f78e8.md](reports/link_55c8f78e8.md), [link_6525142af.md](reports/link_6525142af.md), [link_fc6b07e59.md](reports/link_fc6b07e59.md), [link_429c8c5ca.md](reports/link_429c8c5ca.md),
[link_d8277858c.md](reports/link_d8277858c.md), [link_e1b321d0f.md](reports/link_e1b321d0f.md), [link_9e84d2ec2.md](reports/link_9e84d2ec2.md), [link_559a35fb6.md](reports/link_559a35fb6.md), [link_f1c1cb694.md](reports/link_f1c1cb694.md), [link_6c391e907.md](reports/link_6c391e907.md), [link_e8d07ad91.md](reports/link_e8d07ad91.md), [link_c7820da5b.md](reports/link_c7820da5b.md), [link_d47b60687.md](reports/link_d47b60687.md), [link_7f25e6747.md](reports/link_7f25e6747.md), [link_3124ae2e0.md](reports/link_3124ae2e0.md), [link_1083daa2f.md](reports/link_1083daa2f.md), [link_8c17437c0.md](reports/link_8c17437c0.md), [link_809795972.md](reports/link_809795972.md), [link_4feb4aad7.md](reports/link_4feb4aad7.md), [link_2b2c2ac3f.md](reports/link_2b2c2ac3f.md), [link_ae1ef0fb0.md](reports/link_ae1ef0fb0.md), [link_b2cb0efe9.md](reports/link_b2cb0efe9.md), [link_6ebe4d985.md](reports/link_6ebe4d985.md), [link_38c84bf68.md](reports/link_38c84bf68.md), [link_f53c4ff39.md](reports/link_f53c4ff39.md), [link_ee114bb51.md](reports/link_ee114bb51.md), [link_e3fab6214.md](reports/link_e3fab6214.md), [link_142df4454.md](reports/link_142df4454.md), [link_662269b34.md](reports/link_662269b34.md), [link_1d35b8665.md](reports/link_1d35b8665.md), [link_9605b0b26.md](reports/link_9605b0b26.md), [link_decb1a785.md](reports/link_decb1a785.md), [link_837667198.md](reports/link_837667198.md),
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
[link_871ba8e22.md](reports/link_871ba8e22.md), [link_62b2be4de.md](reports/link_62b2be4de.md), [link_e0b5ac7bf.md](reports/link_e0b5ac7bf.md)).
Demandes par fichier à la décomp : [DECOMP_REQUESTS.fr.md](DECOMP_REQUESTS.fr.md).
Régénérer avec `make probe` (ou `python3 src/probe_build.py` puis `--requests`).

## Méthode et limites

- Chaque fichier C que compile le build matching (3 898 : sources d'unités, unités de données et
  les 158 fichiers TU ; unités asm et sources `PORT_REPLACED` exclues) passe dans
  `clang -fsyntax-only -std=gnu11 -ffreestanding -nostdinc` avec les chemins d'include et les defines de la décomp, pour
  `powerpc-none-eabi` (ILP32 big-endian, le modèle de données de la GameCube) et
  `aarch64-none-elf` (LP64 little-endian, la Switch).
- La différence entre les deux cibles est ce que casse le seul changement de modèle de données ;
  les erreurs communes aux deux relèvent du dialecte CodeWarrior et de la cohérence des sources.
- Les fichiers `tu_split` sont compilés entiers alors que le build matching les compile encore en
  plusieurs unités générées : leurs erreurs mesurent la distance à R1 (une TU = une unité).
- Syntaxe seulement : mnémoniques asm, endianness et problèmes d'édition de liens ne sont pas vus.
  L'endianness n'apparaît qu'à l'exécution, quand les données du disque sont lues.
- Depuis `f7b3333`, le probe classe `cast to 'T *' from smaller integer type` en `ptr_int_cast`
  (c'était `other`) : les comptes de casts de 143202a ne sont pas comparables.
- Depuis ce run (`e0b5ac7bf`, second probe), clang signale aussi les types pointeur incompatibles
  (`-Wincompatible-pointer-types`), et le probe classe en `ptr_width` ceux dont les deux types,
  tableaux et fonctions ramenés à des pointeurs, ne diffèrent que par `long` contre `int`. PPC32
  donne les mêmes messages, mais les deux largeurs y font 32 bits : seuls les sites AArch64 sont
  des demandes.
- `make compile-game` (`src/tools/compile_game.py`) compile chacun de ces fichiers en objet avec le
  GCC de devkitA64 et les options du port, qui voit ce dont clang ne fait qu'avertir. `make
  link-game` (`src/tools/link_game.py`) lit les symboles globaux de ces objets, lie tous les
  modules dans un seul exécutable comme le fait le port, et attribue chaque référence non définie
  à l'aide des `units.json`, `symbols.txt` et `ldscript.tpl` de la décomp.

## Constats

1. **Les types portables fonctionnent.** Sur `port/portable-types`, `u32`/`s32` sont `int` hors
   MWCC et les adresses vont dans `uptr`/`sptr`. Les 15 échecs `CHECK_SIZE`/`CHECK_OFFSET` et les
   51 assertions de taille négative propres à AArch64 à `143202a` ont disparu, et la dernière aussi
   (`strtold.c`, corrigée dans `bb97a147a`).
2. **Erreurs propres à AArch64 : aucune.** Les deux cibles signalent maintenant les mêmes erreurs.
   Les 21 dernières étaient des tables de portée fichier initialisées avec `(u32)&symbole`
   (demande M-002, corrigée dans `4939c80ae` ; 22 à `29f94a5a2`).
3. **Casts entier → pointeur : aucun** à `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3`, `5c8f06724`, `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44`, `5d8b6a715`, `08f383034`, `76e9d1059`, `763f0b294`, `c0e413359`, `d4d8ded7b`, `65a1dc000`, `13070f56e`, `4de44cdf8`, `d67699c1c`, `506c4d874`, `00ee9ce56`, `a2b798a98`, `40e18c3d2`, `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca`, `d8277858c`, `e1b321d0f`, `9e84d2ec2`, `559a35fb6`, `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35`, `d1e0b7ac4`, `77db8c473`, `5c6638905`, `232f2dc3d`, `fc5340282`, `77554535f`, `ae4996421`, `0c150c85a`, `f04f46a66`, `4fa80e16e`, `bf3ac65fb`, `a7f9ff445`, `da0b4b0af`, `3cf2aebad`, `1bb31d8da`, `60c6e5b85`, `c5c21abf9` et `b57f8d4d6` (`bc41f9325`). Il y en avait 5 à `7b0ea8dd5`, `1306f8689` et `6cff9afe3`, tous dans `ranking.c` (demande automatique P-5d5332 ; aucun à `1108ee231`). Les 50 derniers, dans 10 fichiers à
   `b7653b012` (24 dans `game.c`, 13 dans `coli.c`), sont corrigés dans `09f9e3d1a`. Il y en avait
   75 dans 25 fichiers à `b58578e00` et aucun à `6416ee51c` : la première passe de M-036
   (`8b84a42c5`) avait accordé des appels à leur définition en castant en pointeurs (et
   inversement) des entiers 32 bits qui tiennent des adresses, et sa troisième passe (`16c9cc500`) a
   donné à la plupart de ces entiers la largeur d'un pointeur. Les 16 que `c1b08c4b8` avait ramenés
   (des tables typées `u32 *` dont les mots contiennent des adresses) sont corrigés dans `1165c6cf3`
   (M-019) : chaque table est faite d'emplacements de la largeur d'un pointeur, ou de mots fixes de
   32 bits écrits par `FZGX_MMU_HANDLE` et lus par `FZGX_MMU_ADDR`. Décomptes précédents : 27 à
   `200ed9bb9` (tous dans `OSLink.c`, que le port remplace et que le probe ne compile plus), 110 à
   `d23526cd5`, 237 à `cfd21e501`, 343 à `4f39d395e`, 453 à `5515fbcce`, 587 à `cc36288dc`, 841 à
   `3b7f98a9a`, 881 à `02a6d0302`, 985 à `29f94a5a2`, 1 467 à `f7b3333`.
4. **Erreurs communes aux deux cibles : 15 sites distincts** à `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3`, `5c8f06724`, `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44`, `5d8b6a715`, `08f383034`, `76e9d1059`, `763f0b294`, `c0e413359`, `d4d8ded7b`, `65a1dc000`, `13070f56e`, `4de44cdf8`, `d67699c1c`, `506c4d874`, `00ee9ce56`, `a2b798a98`, `40e18c3d2`, `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` et `d8277858c` (les bibliothèques DVD et CARD et `VI.c` compilent désormais avec GCC : il reste `av/mmu.c` et l'asset disque du point 7) ; 44 à `e1b321d0f`, `9e84d2ec2` et `559a35fb6` ; 48 à `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35` et `d1e0b7ac4` (`CARDFormat.c` compile
   sous GCC ; 51 à `77db8c473`, `5c6638905`, `232f2dc3d` et `fc5340282` (55 à `77554535f`, où les
   `bss->DummyCommandBlock` de `dvd.c` étaient sous une macro du même nom, M-073, corrigée dans
   `0bafe3fc7` ; 552 à `046ddbe03`, 558 à `54e34b508`, 972 à
   `871ba8e22`, 11 270 à `143202a`). Depuis `66b895148`, les sources SDK, MSL et MetroTRK
   compilent aussi (3 863 fichiers sur 3 865 sont propres sur les deux cibles à `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c` et `e6adb411a` (inchangé : les mêmes chiffres) et à `0d2b25352` (inchangé : les deux mêmes échecs ; `collapsed` 384 sur 385 et `tu_split` 41 sur 41, une unité passée de l'un à l'autre) et à `9466f1375` (inchangé : les deux mêmes échecs et les mêmes comptes d'unités) et à `f0e1b64db` (inchangé : les deux mêmes échecs ; les remontées de r800 de `pilotpoint`, `story_mode` et `replay_mode` déplacent des unités, `collapsed` passe à 383 sur 384, `tu_split` à 42 sur 42 et `tu_whole` à 25 sur 25, contre 380 sur 381, 45 sur 45 et 25 sur 25) et à `a3ffdbce3` (inchangé : les deux mêmes échecs ; le changement de `emb_memcard` du suivi déplace une unité, `collapsed` passe à 380 sur 381, `tu_split` à 45 sur 45 et `tu_whole` à 25 sur 25, contre 379 sur 380, 46 sur 46 et 25 sur 25) et à `5c8f06724` (les deux mêmes échecs ; deux fichiers de plus après les remontées de r790, `collapsed` passe à 379 sur 380, `tu_split` à 46 sur 46 et `tu_whole` à 25 sur 25, contre 377 sur 378, 47 sur 47 et 26 sur 26) et 3 861 sur 3 863 à `393435981` (inchangé : les deux mêmes échecs ; les remontées de r780 après trois recoupes déplacent des unités, `collapsed` passe à 377 sur 378, `tu_split` à 47 sur 47 et `tu_whole` à 26 sur 26, contre 374 sur 375, 49 sur 49 et 27 sur 27) et `746026a3a` (un commit de docs seulement : inchangé, les mêmes deux échecs et les mêmes nombres d'unités) et `e58bb25f4` (inchangé : les mêmes deux échecs et les mêmes nombres d'unités ; les trois unités recoupées déplacent des fonctions entre objets, pas entre types d'unité) et `b0bbc69ae` et `5e648b9c5` (inchangé : les mêmes deux échecs et les mêmes nombres d'unités) et `e1540c47c` (inchangé : les mêmes deux échecs ; les 66 hoists de configuration seule de la ronde r760 fusionnent des sources en unités, donc `collapsed` vaut 374 sur 375, `tu_split` 49 sur 49 et `tu_whole` 27 sur 27, contre 308 sur 309, 79 sur 79 et 63 sur 63) et `6412a170a` (inchangé : les mêmes deux échecs ; `cloth.c` et `bg_common.c` sont recoupés à `fn_1_102FD0`, donc `collapsed` 308 sur 309 et `tu_split` 79 sur 79, contre 305 sur 306 et 82 sur 82) et `3dd44ca44` (inchangé : seules deux vues de `sound.c` et `sound_regional.c` sont corrigées) et `5d8b6a715` (deux fichiers de plus, propres : `title` passe à 63 fichiers et `movie_module` à 145 ; `collapsed` 305, `tu_split` 82, `unit` 31) et `08f383034` (3 859 sur 3 861, inchangé : `mpv_umc.c` est remonté, une unité `tu_split` devient `collapsed`) et `76e9d1059` (un fichier de moins : `bg_for.c` est fusionné dans `phys.c`), `763f0b294` (six fichiers de moins : les hoists r710 de `spline_d`, `sfd_mpv`, `mwsfdlib` et `cloth` fusionnent des sources en unités), `c0e413359` (3 866 sur 3 868, inchangé : `spline_e` est hoisté sans source de moins), `d4d8ded7b` (3 866 sur 3 868 : neuf fichiers de moins, le hoist r690 de `screen_effect_b.c` fusionne des sources en unités), `65a1dc000` (3 875 sur 3 877 : huit fichiers de moins, les hoists de la décomp fusionnent des sources en unités), `13070f56e` et `4de44cdf8` (un fichier de moins : `load.c` et `motasglist_b.c` recoupés) ; 3 884 sur 3 886 à `d67699c1c` (13 fichiers de moins : les hoists de la décomp fusionnent des sources en unités) ; 3 897 sur 3 899 à `506c4d874`, `00ee9ce56` et `a2b798a98` ; 3 898 sur 3 900 à `40e18c3d2` ; 3 896 sur 3 898 à `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` et `d8277858c` ; 3 883 à `e1b321d0f`, `9e84d2ec2` et `559a35fb6` ; 3 882 à `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a`, `a54c17c07`, `9821e4f78`, `c5ec3810f`, `a259a586d`, `b4b194c0b`, `b4f661d35` et `d1e0b7ac4`, 3 881
   avant). Les 16 qui ne le
   sont pas sont du code SDK que le port remplace (les bibliothèques CARD et DVD, `VI.c`,
   `av/mmu.c`) et l'unité de données du point 7.
5. **Assembleur inline : 6 erreurs, toutes dans `dol/av/mmu.c`** (178 dans 17 fichiers à `046ddbe03`,
   306 dans 26 à `871ba8e22`), dont le port remplace le code de table des pages (`os_mmu.c`).
6. **Constructions plateforme dans `src/`** : 799 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée dans le code du jeu), 386 usages paired-single dans 7 fichiers, 22 littéraux de
   registres matériels dans 11 fichiers. `__declspec(section)` (14 186) et `#pragma` (24 350)
   règlent le placement et l'optimiseur : ignorés par clang. Le locked cache du Gekko (`LC_BASE`)
   est un buffer du port hors MWCC depuis `e6fcd3cc5` (M-023) ; d'autres adresses fixes que le jeu
   déréférence apparaissent à l'exécution (M-030).
7. **Les unités de données sont propres sauf une** (3 428/3 429) : elle inclut un `.inc` d'asset
   extrait. Les deux qui définissaient en `u32` des globales que leurs en-têtes déclarent `uptr`
   sont corrigées (M-012).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   (demande M-004) et fonctions du jeu appelées sans prototype (demande M-005), dont l'`int`
   implicite tronque les pointeurs renvoyés en LP64. Les deux sont corrigées pour le code du jeu à
   `02a6d0302` ; ce qui reste à `a1779196a` (45 appels dans 14 fichiers, et 64 appels à des fonctions
   internes du SDK `__CARD*`/`__OS*` que le probe classe en intrinsics) est dans les sources CARD
   et DVD que le port remplace.
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` retypée en `sptr` (M-001,
   corrigée) ; prototypes CARD locaux (M-003, corrigée) ; fonctions d'arène déclarées en `u32`
   (M-006), prototypes de threads locaux (M-007), points d'entrée REL lus dans l'image chargée
   (M-008), frame buffer passé en `u32` (M-009), écritures dans la FIFO GX (M-010), écritures
   FIFO via l'adresse matérielle `GX_FIFO_BASE` dans 11 fichiers du jeu (M-011 :
   `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` gardent les stores retail sous MWCC et passent par
   `GX_WRITE_*` ailleurs) et unités de données qui contredisaient des en-têtes retypés (M-012) :
   toutes corrigées à `4f39d395e` et toujours à `6416ee51c`. La table des voitures que le jeu
   mappe par la MMU à l'adresse virtuelle 0x23800000 se lit par `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), que le port implémente ; la lecture directe et les
   prototypes VM (M-013) sont corrigés dans `e0b5ac7bf`. Les descripteurs de voiture gardent leur
   disposition retail sur toutes les cibles depuis `c1b08c4b8` (M-014) : le mot 0 est un `u32`, et
   le nom de la machine personnalisée, un pointeur hôte, est stocké sous la forme
   `FZGX_MMU_HANDLE(p)`, que le port retraduit (`os_mmu.c`).
10. **Pointeurs qui mélangent cibles de 64 et de 32 bits : aucun** (60 dans 26 fichiers à
    `e0b5ac7bf`, corrigés dans `c1b08c4b8` et `1165c6cf3`). Un `uptr *` qui parcourt des données
    `u32` (ou l'inverse) lit et écrit des mots de 8 octets sur des mots de 4 en LP64 ; les pointeurs
    de fonction comptaient aussi (`sasnd_core.c` passait des callbacks `void (uptr)` comme
    `ARQCallback`). Des prototypes locaux en cachent d'autres au probe : trouvés en écrivant les
    couches plateforme, demandes M-022 (callbacks SI/PAD), M-025 (ARQ), M-026 (AX/MIX/AXFX), M-028
    (appels GX).
11. **Compilation totale avec le GCC de devkitA64 : 3 863 fichiers sur 3 865** à `016f811a4`, `ba799e318`, `572c1dec7`, `d7054f7dd`, `d6e47122c`, `537217cfe`, `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c`, `e6adb411a`, `0d2b25352`, `9466f1375`, `f0e1b64db`, `a3ffdbce3` et `5c8f06724` (les deux mêmes échecs), 3 861 sur 3 863 à `393435981`, `746026a3a`, `e58bb25f4`, `b0bbc69ae`, `5e648b9c5`, `e1540c47c`, `6412a170a`, `3dd44ca44` et `5d8b6a715` (les deux mêmes échecs), 3 859 sur 3 861 à `08f383034` et `76e9d1059` (les deux mêmes échecs), 3 860 sur 3 862 à `763f0b294` (les deux mêmes échecs), 3 866 sur 3 868 à `c0e413359` et `d4d8ded7b`, 3 875 sur 3 877 à `65a1dc000`, 3 885 à `13070f56e` et `4de44cdf8`, 3 884 sur 3 886 à `d67699c1c`, 3 897 sur 3 899 à `506c4d874`, `00ee9ce56` et `a2b798a98` (3 898 sur 3 900 à `40e18c3d2`, 3 896 sur 3 898 à `73231ba33`, `01793b53c`, `99894478d`, `035186203`, `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a`, `6c553de75`, `5aa8e4b5d`, `b0a3ccf25`, `6c850dd13`, `08ba58524`, `b68b64521`, `a3d98353b`, `69e8ccefa`, `488a48720`, `da5c2835a`, `53a593ddf`, `5c60fe8ff`, `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` et `d8277858c` (2 échouent ; 20 à `e1b321d0f`, `9e84d2ec2` et `559a35fb6`, 70 à
    `046ddbe03`, 138 à `e0b5ac7bf`) : `av/mmu.c`, remplacé par le port (les bibliothèques CARD et DVD
    et `VI.c`, remplacées aussi, compilent depuis `cae9ebf79`), et `dol/data/lbl_80095EC0.c`, dont les octets sont un asset du disque
    (point 7). Ce buffer est une image CMPR 640x480 que dessine `game_main.c` : le port le définit
    et copie ses octets depuis le `main.dol` du disque de l'utilisateur au démarrage, pour la
    version dont le code est compilé (GFZE01) ; il n'intègre jamais de données du disque à
    l'exécutable.
12. **Édition de liens** ([link_910cb4e8a.md](reports/link_910cb4e8a.md)), sur les 3 896 objets et ceux du port :
    - Les objets du port définissent 263 symboles de 58 sources de la décomp (le SDK qu'il
      remplace, laissé hors de l'édition de liens) et newlib 44 symboles de 24 sources (le runtime
      MSL et fdlibm).
    - Les références non définies de l'ensemble des objets (blocs de registres et mots de
      mémoire basse du script d'édition de liens, tables de démarrage ; plus aucune d'une source qui
      ne compile pas) appartiennent toutes à des objets que le jeu n'atteint jamais : le jeu
      se lie (`make game-nro`). Son archive contient 3 817 objets, 79 sources étant écartées
      (57 remplacées par le port, 22 de plus par newlib), et l'édition de liens prend ce
      qu'atteignent le `main` du jeu et les points d'entrée de ses quinze modules, sans symbole
      non défini ni doublon.
    - 61 objets de données retail sont définis plusieurs fois sous des noms d'échafaudage de
      disposition (`fzgx_obj_*`, `*__fzgx_offset_*` ; 62 à `1bb31d8da`, 63 à `7b0ea8dd5`, 117 à `6cff9afe3`, 489 à `8e3151434`), voir le constat 19.
13. **Déclarations qui contredisent une définition d'un autre fichier** ([abi_016f811a4.md](reports/abi_016f811a4.md), [abi_ba799e318.md](reports/abi_ba799e318.md), [abi_572c1dec7.md](reports/abi_572c1dec7.md), [abi_d7054f7dd.md](reports/abi_d7054f7dd.md), [abi_d6e47122c.md](reports/abi_d6e47122c.md), [abi_537217cfe.md](reports/abi_537217cfe.md), [abi_2cd8f17bc.md](reports/abi_2cd8f17bc.md), [abi_69f61a34d.md](reports/abi_69f61a34d.md), [abi_e918c15a7.md](reports/abi_e918c15a7.md), [abi_818ad51fc.md](reports/abi_818ad51fc.md), [abi_42d454bf0.md](reports/abi_42d454bf0.md), [abi_fbc5b3c4b.md](reports/abi_fbc5b3c4b.md), [abi_0f9133b65.md](reports/abi_0f9133b65.md), [abi_85cdaeea0.md](reports/abi_85cdaeea0.md), [abi_047814407.md](reports/abi_047814407.md), [abi_b1272836e.md](reports/abi_b1272836e.md), [abi_db735dc8e.md](reports/abi_db735dc8e.md), [abi_a980f8503.md](reports/abi_a980f8503.md), [abi_2a82aac14.md](reports/abi_2a82aac14.md), [abi_9e803249d.md](reports/abi_9e803249d.md), [abi_22d7b12f8.md](reports/abi_22d7b12f8.md), [abi_fdd1b514c.md](reports/abi_fdd1b514c.md), [abi_919588c0a.md](reports/abi_919588c0a.md), [abi_3443539d8.md](reports/abi_3443539d8.md), [abi_a945a2e00.md](reports/abi_a945a2e00.md), [abi_fdc843ae4.md](reports/abi_fdc843ae4.md), [abi_55c51fd49.md](reports/abi_55c51fd49.md), [abi_e774068e2.md](reports/abi_e774068e2.md), [abi_1e7d3acd8.md](reports/abi_1e7d3acd8.md), [abi_4a92599a1.md](reports/abi_4a92599a1.md), [abi_48de627c9.md](reports/abi_48de627c9.md), [abi_4e6283bd7.md](reports/abi_4e6283bd7.md), [abi_c3485e8a0.md](reports/abi_c3485e8a0.md), [abi_a731bc4e0.md](reports/abi_a731bc4e0.md), [abi_e86c72736.md](reports/abi_e86c72736.md), [abi_8f532c4e3.md](reports/abi_8f532c4e3.md), [abi_dfc444cd2.md](reports/abi_dfc444cd2.md), [abi_c6584438c.md](reports/abi_c6584438c.md), [abi_23b315e8b.md](reports/abi_23b315e8b.md), [abi_9ca80445e.md](reports/abi_9ca80445e.md), [abi_b34ee6931.md](reports/abi_b34ee6931.md), [abi_4dc02337c.md](reports/abi_4dc02337c.md), [abi_cd3251674.md](reports/abi_cd3251674.md), [abi_9d0c8d954.md](reports/abi_9d0c8d954.md), [abi_db0e9e879.md](reports/abi_db0e9e879.md), [abi_e72c1fb03.md](reports/abi_e72c1fb03.md), [abi_8556d5ac3.md](reports/abi_8556d5ac3.md), [abi_d9a66023c.md](reports/abi_d9a66023c.md), [abi_e6adb411a.md](reports/abi_e6adb411a.md), [abi_0d2b25352.md](reports/abi_0d2b25352.md), [abi_9466f1375.md](reports/abi_9466f1375.md), [abi_f0e1b64db.md](reports/abi_f0e1b64db.md), [abi_a3ffdbce3.md](reports/abi_a3ffdbce3.md), [abi_5c8f06724.md](reports/abi_5c8f06724.md), [abi_393435981.md](reports/abi_393435981.md), [abi_746026a3a.md](reports/abi_746026a3a.md), [abi_e58bb25f4.md](reports/abi_e58bb25f4.md), [abi_b0bbc69ae.md](reports/abi_b0bbc69ae.md), [abi_5e648b9c5.md](reports/abi_5e648b9c5.md), [abi_e1540c47c.md](reports/abi_e1540c47c.md), [abi_6412a170a.md](reports/abi_6412a170a.md), [abi_3dd44ca44.md](reports/abi_3dd44ca44.md), [abi_5d8b6a715.md](reports/abi_5d8b6a715.md), [abi_08f383034.md](reports/abi_08f383034.md), [abi_76e9d1059.md](reports/abi_76e9d1059.md), [abi_763f0b294.md](reports/abi_763f0b294.md), [abi_c0e413359.md](reports/abi_c0e413359.md), [abi_d4d8ded7b.md](reports/abi_d4d8ded7b.md), [abi_65a1dc000.md](reports/abi_65a1dc000.md), [abi_13070f56e.md](reports/abi_13070f56e.md), [abi_4de44cdf8.md](reports/abi_4de44cdf8.md), [abi_d67699c1c.md](reports/abi_d67699c1c.md), [abi_506c4d874.md](reports/abi_506c4d874.md), [abi_00ee9ce56.md](reports/abi_00ee9ce56.md), [abi_a2b798a98.md](reports/abi_a2b798a98.md), [abi_40e18c3d2.md](reports/abi_40e18c3d2.md), [abi_73231ba33.md](reports/abi_73231ba33.md), [abi_01793b53c.md](reports/abi_01793b53c.md), [abi_99894478d.md](reports/abi_99894478d.md), [abi_035186203.md](reports/abi_035186203.md), [abi_3281670bc.md](reports/abi_3281670bc.md), [abi_84c9b081b.md](reports/abi_84c9b081b.md), [abi_af37513ec.md](reports/abi_af37513ec.md), [abi_ccc9f1f22.md](reports/abi_ccc9f1f22.md), [abi_95b107f49.md](reports/abi_95b107f49.md), [abi_757efa3df.md](reports/abi_757efa3df.md), [abi_910cb4e8a.md](reports/abi_910cb4e8a.md), [abi_6c553de75.md](reports/abi_6c553de75.md), [abi_5aa8e4b5d.md](reports/abi_5aa8e4b5d.md), [abi_b0a3ccf25.md](reports/abi_b0a3ccf25.md), [abi_6c850dd13.md](reports/abi_6c850dd13.md), [abi_08ba58524.md](reports/abi_08ba58524.md), [abi_b68b64521.md](reports/abi_b68b64521.md), [abi_a3d98353b.md](reports/abi_a3d98353b.md), [abi_69e8ccefa.md](reports/abi_69e8ccefa.md), [abi_488a48720.md](reports/abi_488a48720.md), [abi_da5c2835a.md](reports/abi_da5c2835a.md), [abi_53a593ddf.md](reports/abi_53a593ddf.md), [abi_5c60fe8ff.md](reports/abi_5c60fe8ff.md), [abi_3365aa20e.md](reports/abi_3365aa20e.md), [abi_905dbc081.md](reports/abi_905dbc081.md), [abi_3415d496f.md](reports/abi_3415d496f.md), [abi_4905c63f9.md](reports/abi_4905c63f9.md), [abi_61a6c7b99.md](reports/abi_61a6c7b99.md), [abi_fe769c765.md](reports/abi_fe769c765.md), [abi_58be4b92e.md](reports/abi_58be4b92e.md), [abi_55c8f78e8.md](reports/abi_55c8f78e8.md), [abi_6525142af.md](reports/abi_6525142af.md), [abi_fc6b07e59.md](reports/abi_fc6b07e59.md), [abi_429c8c5ca.md](reports/abi_429c8c5ca.md),
    `make abi-check`) : la fusion de types de GCC à l'édition de liens sur l'archive du jeu, avec un
    balayage des sources à la recherche de valeurs utilisées depuis des fonctions `void`, en trouve
    880 à `016f811a4` (460 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et 881 à `ba799e318`, à `572c1dec7`, à `d7054f7dd`, à `d6e47122c` et à `537217cfe` (460 `data`, 398 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; la ligne `lbl_1_rodata_D8C8` est passée de `data` à `benign` à `537217cfe`) et à `2cd8f17bc`, `69f61a34d`, `e918c15a7`, `818ad51fc`, `42d454bf0`, `fbc5b3c4b`, `0f9133b65`, `85cdaeea0`, `047814407`, `b1272836e`, `db735dc8e`, `a980f8503`, `2a82aac14`, `9e803249d`, `22d7b12f8`, `fdd1b514c`, `919588c0a`, `3443539d8`, `a945a2e00`, `fdc843ae4`, `55c51fd49`, `e774068e2`, `1e7d3acd8`, `4a92599a1`, `48de627c9`, `4e6283bd7`, `c3485e8a0`, `a731bc4e0`, `e86c72736`, `8f532c4e3`, `dfc444cd2`, `c6584438c`, `23b315e8b`, `9ca80445e`, `b34ee6931`, `4dc02337c`, `cd3251674`, `9d0c8d954`, `db0e9e879`, `e72c1fb03`, `8556d5ac3`, `d9a66023c` et `e6adb411a` (inchangé : les mêmes chiffres) et à `0d2b25352` (inchangé : les mêmes 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `9466f1375` (inchangé : les mêmes 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `f0e1b64db` (inchangé : les mêmes 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `a3ffdbce3` (inchangé : les mêmes 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `5c8f06724` (un de moins : 461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; la remontée de `ranking_b.c` retire la ligne de `lbl_1_rodata_D920`, et la ligne de `lbl_1_rodata_4540` nomme maintenant `lbl_1_rodata_42C0.c:223` pour sa définition) et 882 à `393435981` (inchangé : les mêmes 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `746026a3a` (un commit de docs seulement : inchangé, les mêmes 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`) et à `e58bb25f4` (trois de moins : 462 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; la recoupe de `MWSST_StartSj.c` retire la ligne de `lbl_12_data_E90`, et les lignes des autres fonctions déplacées changent de fichier ou de ligne) et 885 à `b0bbc69ae` (inchangé : les mêmes 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; seul le numéro de ligne d'une ligne de `car.c` bouge) et à `5e648b9c5` (inchangé : les mêmes 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; seul le numéro de ligne d'une ligne de `ghost.c` bouge) et à `e1540c47c` (inchangé : 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value` ; seuls les numéros de ligne de `adx_sje.c` et des lignes de `sel_static_disp.c` bougent) et à `6412a170a` (inchangé : 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`), 885 à `3dd44ca44` (inchangé : seuls les numéros de ligne de `sound.c` bougent) et à `5d8b6a715` (une ligne `data` de moins : l'unité de rodata de `movie_module` est recoupée de `lbl_12_rodata_4E8` à `lbl_12_rodata_668` ; 463 `data`, 398 `benign`, 20 `unparsed`, 3 `void_return`, 1 `struct_by_value`, 671 symboles), 886 à `08f383034` (cinq lignes de moins : une `struct_by_value`, trois `void_return` et une `data`, l'alignement des déclarations de la r720 ; le classifieur lit le texte sans préprocesser `#ifdef __MWERKS__`, et la décomp indique qu'aucune de ces lignes n'atteint l'hôte), 891 à `76e9d1059` (une ligne `unparsed` de moins, `bg_for.c` fusionné dans `phys.c`), 892 à `763f0b294` (six lignes `data` et une ligne `benign` de moins : les hoists r710 mettent les données de `spline_d`, `sfd_mpv`, `mwsfdlib` et `cloth` dans leurs unités et `mwsfdsvr.c` déclare `lbl_12_bss_1B9DC` comme l'objet de 4 octets), 899 à `c0e413359` (une ligne `data` de moins : `lbl_1_rodata_7470` de `spline_d.c`, recoupé en `spline_e.c`), 900 à `d4d8ded7b` (trois lignes `data` de moins : `lbl_1_rodata_3278`, `3330` et `3344`, le hoist r690 et la découpe aux objets retail de `6D600`/`6D78C`), 903 à `65a1dc000` (trois lignes `data` de moins : les hoists r680 et le marqueur `fn_1_12A290` retiré par une union de `ArchiveTable`), 906 à `13070f56e` (une ligne `data` de moins : `lbl_1_rodata_8694` ne change que de ligne ; le tour r670 recoupe `archive`/`custom_memcard` et `screen_effect`), 907 à `4de44cdf8` et `d67699c1c` (23 lignes `data` et une `benign` de moins : les hoists r650 mettent des objets de données dans leurs unités et `load.c` définit ses objets sous les noms retail), 931 à `506c4d874` (la ligne `arg_count` disparue : `mwsfdcre.c` déclare `fn_12_3AA58` avec sa vraie signature, `u32 (MwsPlayer *)`), 932 à `00ee9ce56` (deux lignes `data` et une `benign` de moins, une ligne `arg_count` nouvelle : `fn_12_3AA58`, déclarée dans `mwsfdcre.c` avec un autre nombre d'arguments que celui que définit `mwsfdsvr.c` ; les hoists ont mis les objets de données dans leurs unités), 934 à `a2b798a98` (une ligne `data` de moins, les collapses de movie_module ayant déplacé leurs déclarations), 935 à `40e18c3d2` (une ligne `data` de moins : `lbl_1_data_3EFB0`, dont la déclaration de `bg_cas.h` a disparu), 936 à `73231ba33`, `01793b53c` et `99894478d` (inchangé) et à `035186203` (5 lignes `benign` et une ligne `unparsed` de moins qu'à `3281670bc`), 942 à `3281670bc`, `84c9b081b`, `af37513ec`, `ccc9f1f22`, `95b107f49`, `757efa3df`, `910cb4e8a` et `6c553de75` (une ligne `benign` de moins), 943 à `5aa8e4b5d` et `b0a3ccf25` (10 de moins, une ligne `data` de plus), 953 à `6c850dd13` (une ligne `data` de moins), 954 à `08ba58524` et `b68b64521` (12 lignes `data` de moins qu'à `a3d98353b`), 966 à `a3d98353b` (4 lignes `data` de moins, une `benign` et une `struct_by_value` de plus), 968 à `69e8ccefa` (inchangé) et `488a48720` (4 lignes `data` de moins), 972 à `da5c2835a` et `53a593ddf` (une ligne `benign` de plus), 971 à `5c60fe8ff` (8 lignes `data` et une `benign` de moins qu'à `3365aa20e` : le retypage des rondes r180/r185 de la décomp), 979 à `3365aa20e`, `905dbc081`, `3415d496f`, `4905c63f9`, `61a6c7b99`, `fe769c765`, `58be4b92e`, `55c8f78e8`, `6525142af`, `fc6b07e59`, `429c8c5ca` et `d8277858c` (une ligne `data` de plus), 978 à `e1b321d0f`, `9e84d2ec2` et `559a35fb6` (27 lignes `data` de moins : les tables de pointeurs générées dimensionnées en `sizeof(void *)`), 1 005 à `f1c1cb694` et `6c391e907` (une ligne `data` de plus corrigée), 1 006 à `e8d07ad91`, `c7820da5b`, `d47b60687` et `7f25e6747` (une ligne `data` de moins), 1 007 à `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0` et `b2cb0efe9` (la passe M-102/M-103), 1 010 à `6ebe4d985` (les vues de coupe de la table d'ordre), 1 011 à `38c84bf68` et `f53c4ff39` (la passe bloc partagé, Rob et vidéo), 1 013 à `ee114bb51` (le balayage des allocations et des vues de la décomp), 1 014 à `e3fab6214` (la ligne `overflow` corrigée), 1 016 à `142df4454` et `662269b34` (la passe de vues et d'ordre des octets de la décomp ; une nouvelle ligne `overflow`, `lbl_3_rodata_44`, M-096), 1 027 à `1d35b8665` (une ligne `benign` de moins), 1 028 à `9605b0b26` et `decb1a785` (les 4 lignes `pointer` corrigées), 1 032 à `837667198` (4 du type `pointer` : les points d'entrée mémoire et tampon circulaire SJ que l'unité de données déclare encore en `u32`, M-092), 1 031 à `f6a18f4dd`, `32f4b7e82`, `7804d27d0` et `fdcf4abf5` (le balayage des formes M-081 à M-085 et `coli_work.h`), 1 033 à `85c52caa3` et `f74079116` (`lbl_1_data_2CC30` déclaré comme défini), 1 034 à `269e77d6b`, `0c60fd91a` et `a54c17c07` (la ronde d'ordre des octets de M-081), 1 042 à `9821e4f78` et `c5ec3810f` (150 déclarations alignées sur leurs définitions par la vérification P-decl de
    `lp64_audit.py` de la décomp), 1 047 à `a259a586d` (`fn_800702E4` maintenant déclarée comme définie), 1 048 à `b4b194c0b`, `b4f661d35`, `d1e0b7ac4`, `77db8c473` et `5c6638905` (1 055 à `232f2dc3d` ; 1 058 à `fc5340282` ; 1 071 à `77554535f` ; 1 076 à `ae4996421`, aucun de type `pointer` ; 1 083 à `0c150c85a`, dont 6 de type `pointer` : les fonctions du lecteur Sofdec que `mwsfdsl.c`, `mwsfdply.c`, `mwsfdset.c` et `sfd_con.c` définissent prennent désormais des pointeurs typés `MwsPlayer`, que `movie_module/_prolog.c` et `mwsfdcre.c` déclarent encore avec un autre type de pointeur ; 1 085 à `f04f46a66` et `4fa80e16e`, avec une ligne `pointer`, `fn_12_47C8`, corrigée à `0c150c85a` ; 1 084 à `bf3ac65fb` ; 1 088 à `a7f9ff445` ; 1 090 à `da0b4b0af`, `3cf2aebad`, `1bb31d8da`, `60c6e5b85`, `c5c21abf9` et `b57f8d4d6` ; 1 093 à `7b0ea8dd5` et `1306f8689` ; 1 115 à `6cff9afe3` ; 1 126 à `1108ee231` et `c0ed0790e` ; 1 123 à `233ecb4dc`, `2a6b85d69` et `71b216520` ; 1 122 à `9c81825b4`, 1 123 à `ee372625b`, 1 238 à `cce01cffc`, dont 59 du balayage ; GCC seul : 1 179 à `cce01cffc` et `e40aa622b`,
    1 352 à `0c06854e3`, `a8529f28e` et `ddd53323b`, 1 354 à `8e3151434`, 1 355 à `e713847de`,
    1 350 à `1ffbd8eb0`, 1 352 à `555aac3ae` et `6a161fc74`, 1 366 à `b7653b012`, 1 724 à
    `b58578e00`, 2 476 à `6416ee51c`) :
    - Plus aucune déclaration n'est plus grande que sa définition (`overflow`, M-047, constat 23 :
      180 à `0c06854e3`, 7 à `e40aa622b`, 0 depuis `b80cc72c9`).
    - 6 valeurs sont encore utilisées depuis des fonctions définies `void` (`void_return`, M-049,
      constat 25 : 105 à `cce01cffc`), aucune sur le chemin que le jeu prend aujourd'hui. Aucune autre
      sorte dangereuse ne reste.
    - Un objet qui contient un pointeur de fonction est jugé sur son stockage (`uptr` est sans
      effet).
    - M-036 et M-037 sont corrigées : plus de structure par valeur contre pointeur, plus de pointeur
      rangé dans un objet de 4 octets, plus d'échange f32/f64 ou flottant/entier, plus d'appel sans
      prototype.
    - Il reste des données déclarées avec un autre type (605 ; 809 à `ddd53323b`), des largeurs et
      signes (481) et des lignes à lire à la main (23).
    MWCC passait les structures par valeur via un pointeur et laissait les registres en place, donc
    le build retail ne s'en souciait pas. Un pointeur rangé dans un objet de 4 octets écrase le
    suivant, quel qu'il soit selon l'édition de liens : un tel bogue se déplace ou disparaît quand la
    disposition change.
14. **Structures du SDK recopiées avec leur disposition PowerPC** (M-038, trouvée sur Ryujinx,
    corrigée dans `09f9e3d1a`) : les fichiers qui déclaraient leur propre `DVDFileInfo` (ou un
    substitut `u8 pad[0x34]; u32 length;`), `DVDCommandBlock`, `OSThread`, `OSAlarm` ou `ARQRequest`
    à la taille PowerPC utilisent maintenant les types du SDK. Sur AArch64, le vrai `DVDFileInfo` fait
    0x58 octets avec `length` à 0x4C : le jeu lisait une longueur nulle, et `DVDOpen` écrivait
    au-delà de l'objet, plus petit, de l'appelant. Ni le probe ni `abi-check` ne le voient : chaque
    fichier est cohérent, et GCC ne compare pas le contenu de structures de noms différents.
15. **Ordre des octets dans le décodage propre au jeu** (M-039, trouvée sur Ryujinx, corrigée dans
    `60666078c`) : le `_prolog` du module d'exemple (`rel/sample/_prolog.c`) construisait le nom de
    `enemy_line/line__.bin` et déchiffrait ce fichier dans l'ordre d'octets de l'hôte. Il lisait un
    littéral de chaîne comme un mot, écrivait un demi-mot en ordre natif, combinait par XOR des mots
    big-endian du disque avec une clé dans l'ordre de l'hôte, et lisait l'en-tête du REL décodé en
    ordre natif. Sur un hôte little-endian, le nom devenait `hxSry_lien/line__.bi..`. Il passe
    maintenant par `include/fzgx_endian.h` (lectures et écritures big-endian hors MWCC). Aucun
    contrôle du compilateur ni des types ne peut voir ce genre de code.
16. **Un objet, plusieurs vues de tailles différentes** (M-040, trouvée sur Ryujinx, corrigée dans
    `9ea40de64`) : `memcard.c` définissait ses deux fiches de carte comme `fn_1_AAB98_Entry[2]`, mais
    les lisait à travers cinq autres vues de structure et des pas fixes de `0xA0`. Sur PowerPC, chaque
    fiche fait 0xA0 octets dans toutes les vues. Sur AArch64, la définition fait 0xB0 par fiche avec
    `unk_24` à 0x30, alors que les vues faisaient 0xA0 ou 0xA8 par fiche avec `unk_24` à 0x28. Elles
    partagent maintenant un seul type, dans `include/rel/main_rel/memcard_card.h`. `abi-check`
    compare les déclarations entre fichiers, pas les casts à l'intérieur d'un même fichier : il ne
    pouvait pas le voir.
17. **L'adresse d'une variable locale morte** (M-041, trouvée sur Ryujinx, corrigée dans
    `245e49a7d`) : trois décodeurs LZSS (`live_camera.c`, `som.c`, `rel/sample/_prolog.c`)
    finissaient par `return &size;`, et leurs appelants lisaient la valeur après le retour. Avec MWCC
    sur PowerPC, la lecture trouvait l'emplacement de pile mort encore intact. GCC renvoie NULL pour
    une telle adresse et, là où il insère l'appel en ligne, compile la lecture en lecture à
    l'adresse 0. Le jeu est compilé avec `-w`, donc l'avertissement `-Wreturn-local-addr`
    n'apparaissait pas. Le même commit a rendu `may_alias` la vue en octets d'un `ReplayEntry *`
    dans `replay.c` : avec l'aliasing basé sur les types de GCC, le pointeur de l'appelant restait
    NULL. Beaucoup de fichiers lisent encore des objets typés à travers des vues en octets
    (`memcard.c` en a des dizaines). Le port compile donc le code du jeu avec
    `-fno-strict-aliasing` (`src/tools/compile_game.py`), comme la décomp le recommande dans
    `docs/PORTABLE_TYPES.md`. MWCC n'a jamais utilisé l'aliasing basé sur les types.
18. **Un objet de chargement qui a grandi** (M-042, trouvée sur Ryujinx, corrigée dans
    `c43b274fa`) : `fn_1_45730`, dans `load.c`, remplit un `LoadFile`, qui contient un `AvFile` et
    fait 0x88 octets sur AArch64 depuis M-038. Une vingtaine d'appelants passaient un tampon de pile
    de 0x58 à 0x60 octets, ou un type privé, et le chargeur écrivait au-delà. Ils déclarent
    maintenant un `LoadFile` venu de `include/rel/main_rel/loadfile.h`.
19. **Un objet retail, plusieurs zones mémoire** (M-043, point R2 du périmètre de la décomp, en
    cours) : pour le matching, une fonction séparée de son unité de compilation retail définit sa
    propre copie de chaque objet qu'elle touche (`fzgx_obj_lbl_…`, `lbl_…__fzgx_offset_N`). Le build
    de matching lie chaque copie à l'adresse retail ; liée comme du C, chaque copie est une zone
    mémoire séparée. `link_game.py` les compte ([link_e1b321d0f.md](reports/link_e1b321d0f.md), « Retail
    objects defined more than once »). Il y en avait 489 à `8e3151434`, dont la table de chargement
    `lbl_1_bss_384D8` de main_rel, en onze copies : le chargeur d'archives en remplissait une et le
    lecteur en lisait une autre. Selon ce décompte, il en reste 80 à `ee372625b` et 111 à `cce01cffc` et `e40aa622b` (118 de `ddd53323b` à `0c06854e3`) ; l'état du son `lbl_1_bss_6EAD0` n'en fait plus partie. `a9e87bf76` a fait de l'état de
    `load.c` un seul objet typé par objet retail, et le codemod de `b0c619d57` a transformé hors MWCC
    les copies sans pointeur en alias de leur propriétaire.
    Depuis `ee372625b`, l'outil voit aussi les copies nommées `<fonction>__lbl_*` (sans marqueur `fzgx`)
    et compte la définition retail comme une zone de plus : 254 objets dédoublés (bss 142, data 99,
    rodata 13). Le premier que le jeu rencontre est l'état de mode de main_rel (M-050) : `fn_1_ECC`
    lit sa propre copie du mode demandé, qui reste à 0 depuis le `.bss`, et charge
    `fze.advertise.rel`, absent du disque USA. `bcd0c2a9d` a fait de l'état de mode un seul objet et
    a transformé d'autres copies en alias : 123 de `9c81825b4` à `233ecb4dc`, 119 à `c0ed0790e` et `1108ee231` après les lots de l'audit LP64 (`cc31fb752`). Le `_prolog` du titre écrit
    son état comme l'état de mode de M-050 l'était, par une seule vue de `lbl_8_bss_0` sur plusieurs
    objets retail : ses réserves de tâches ont atterri dans un autre objet, et l'exécuteur de tâches
    du titre a lu 0 (M-056, corrigée dans `007868f0d` ; 117 objets dédoublés à `6cff9afe3`). Les lots X/P de
    l'audit LP64 (`fca87d122`) ont donné un propriétaire aux plages qui comptaient sur l'adjacence à
    l'édition de liens : 63 à `1306f8689` et `7b0ea8dd5`, 62 à `b57f8d4d6`, `c5c21abf9`, `60c6e5b85` et `1bb31d8da`, 61 à `3cf2aebad`, `da0b4b0af`, `a7f9ff445`, `bf3ac65fb`, `4fa80e16e` et `f04f46a66`, 60 à `0c150c85a`, `ae4996421`, `77554535f`, `fc5340282` et `232f2dc3d`, 56 à `5c6638905` et `77db8c473`, 55 à `d1e0b7ac4`, `b4f661d35`, `b4b194c0b` et `a259a586d`, 34 à `e1b321d0f`, `9e84d2ec2`, `559a35fb6`, `f1c1cb694`, `6c391e907`, `e8d07ad91`, `c7820da5b`, `d47b60687`, `7f25e6747`, `3124ae2e0`, `1083daa2f`, `8c17437c0`, `809795972`, `4feb4aad7`, `2b2c2ac3f`, `ae1ef0fb0`, `b2cb0efe9`, `6ebe4d985`, `38c84bf68`, `f53c4ff39`, `ee114bb51`, `e3fab6214`, `142df4454`, `662269b34`, `1d35b8665`, `9605b0b26`, `decb1a785`, `837667198`, `f6a18f4dd`, `32f4b7e82`, `7804d27d0`, `fdcf4abf5`, `85c52caa3`, `f74079116`, `269e77d6b`, `0c60fd91a` et `a54c17c07` (les canaux de fondu de l'écran et d'autres copies fusionnés), 41 à `9821e4f78` et `c5ec3810f` (le `scaffold_audit.py` de la décomp a fait des copies lues par le code de jeu des alias de leurs propriétaires). Le chargeur de mouvements `fn_1_9D420` lit ses cinq noms de
    mouvements dans une telle copie, remplie de zéros hors MWCC, et appelle `strlen` sur NULL (M-079, corrigée dans `c557e0a1d`). Le burner garde le bloc de
    travail du décor dans sa propre copie de `lbl_1_data_2A7E0`, si bien que les callbacks du décor
    lisent un `unk_3C` NULL (M-083, corrigée dans `aeff80a22`) ; `fn_1_9A508` lit l'indice de décor
    dans une autre copie, statique, que rien n'écrit (M-085, corrigée dans `7b845f16d`). Une copie de chaîne de pool
    dimensionnée par l'écart jusqu'à la copie suivante peut perdre son terminateur : le format du nom
    de carte de piste de `fn_1_7ACDC` est coupé après `"%sst%02d"` (M-076, corrigée dans `8e58e3a8f`), et le `"%s%s"` du burner (M-081, corrigée dans `58f0c8c18`). Les pools
    initialisés en mots `u32` big-endian mais lus par une vue octets sortent avec chaque groupe de
    quatre octets inversé sur un hôte little-endian : les formats de noms de fichiers et les indices
    de décor du burner (34 pools de cette forme dans sept fichiers, M-081, corrigée dans `58f0c8c18`
    et `47e0a0943` avec la même classe dans tout l'arbre). Des données retail typées en tableaux
    `u16` mais lues comme `s32` ont le même défaut : les types des filtres du burner (M-082, corrigée dans `94466d3da`). Le chargeur d'archives `fn_1_12A350` cherche ses chaînes
    à des offsets de `lbl_1_data_40600`, un objet de 4 octets une fois lié en C : il manque le
    suffixe `.lz` et passe les archives compressées à `ARCInitHandle` (M-071, corrigée dans `4e2d65d09`). Le filtre des mots interdits de la
    saisie de nom lisait deux telles copies de ses tables de mots, remplies de zéros, par des
    pointeurs NULL (M-063, corrigée dans `8685196ad`).
20. **Données du disque lues en ordre natif** (M-044, trouvée sur Ryujinx, corrigée dans
    `50f0155f9`) : le premier analyseur d'asset que le jeu atteint, `fn_1_47AD4` (`bitmap.c`),
    lisait en ordre natif le nombre de textures de `bmp_e/bmp_com.tpl.lz`. Ce nombre vaut 19, lu
    0x13000000, ce qui donnait une demande de 0x60000000 octets à l'arène, et la fonction gardait
    les pointeurs de la banque dans des mots de 32 bits. Par décision du propriétaire (2026-12-01),
    le code du jeu lit les données du disque en big-endian avec `include/fzgx_endian.h` de la
    décomp, et le port ne convertit aucun fichier. Chaque analyseur que le jeu atteint fait l'objet
    d'une demande. Aucun contrôle du compilateur ni des types ne peut les trouver : ils apparaissent
    un par un, à mesure que le jeu atteint chaque format. L'en-tête REL que lit le chargeur de
    modules de main_rel avant `OSLink` en est un de plus (M-052) : sa taille de bss, 0x556 sur le
    disque, lue 0x56050000, est devenue la taille d'un redimensionnement de bloc du tas.
    `make heapcheck-nro` l'a signalé au redimensionnement même. Une structure qui décrit des données
    du disque ne doit pas contenir de pointeurs : le champ pointeur de fonction de `Fn1A5AA0Section`
    a déplacé le champ d'en-tête suivant de 0x48 à 0x50 sur AArch64, et la lecture big-endian a pris
    le mauvais mot. Le chargeur de modèles de la bibliothèque AV est le suivant (M-059) :
    `fn_80078DA8` (`avdisp_tail.c`) relocalise un fichier `.gma` sur place à partir de son en-tête lu
    en ordre natif, et le premier fichier de modèles du menu (`init/sel.gma`) l'a envoyé à 2,5 Gio.
    Les mots qu'il relocalise sont des handles MMU (`FZGX_MMU_HANDLE`, 32 bits), pas des adresses :
    chaque lecteur doit les traduire avec `FZGX_MMU_ADDR`, et `fn_1_133E04` de l'écran de sélection
    en a déréférencé un directement (M-061).
21. **Une valeur construite dans un registre, relue octets inversés** (M-045, trouvée sur Ryujinx,
    corrigée dans `fc7a0bfba`) : deux chargeurs LZSS (`fn_1_12B88` dans `live_camera.c`,
    `fn_1_1304C` dans `som.c`) assemblaient l'en-tête octet de poids fort en premier dans un
    registre, le rangeaient, puis le relisaient avec `__lwbrx`. Sur PowerPC, cela donne la valeur
    little-endian du fichier ; sur un hôte little-endian, cela donnait la valeur aux octets inversés.
    Pour `game/cardata.lz`, la fin des données compressées devenait 0x12170008 au lieu de 0x171A, le
    décodeur écrivait des centaines de mégaoctets au-delà de sa sortie, et l'image de Ryujinx se
    figeait avec un log muet.
22. **Des structures effacées avec leur taille PowerPC** (M-046, corrigée dans `1bf8c8bf2`) : `adx_tlk.c` efface un handle ADXT
    avec `memset(…, 0, 192)`, sa taille PowerPC ; sur AArch64, le handle fait 0x118 octets. Comme
    pour les structures du SDK rembourrées de M-038, une taille littérale dans un `memset` ou un
    `memcpy` échappe à tous les contrôles. Une taille littérale passée à un allocateur aussi (M-054) :
    la réserve de nœuds de tâches est allouée sur 0x173C octets dans les modules titre, sel et
    winning, et en demande 0x2420 sur AArch64. `make heapcheck-nro` l'a nommée : l'en-tête de
    cellule corrompu, et le bloc de 0x173C de `title.c:230` juste en dessous. Une déclaration sans
    prototype (`extern s32 f();`) cache le même genre d'écart à la fusion de types de GCC : `sound.c`
    passait le tampon de travail du moteur de son à `fn_80068BFC`, qui le reçoit en `u32` (M-055).
    Les autres appelants ont gardé les tailles PowerPC en dur : `game.c` de main_rel alloue ses
    trois réserves sur 0x215C, 0x161C et 0x80C octets, et sa réserve de 20 nœuds (0xE68 octets sur
    AArch64) a écrasé la cellule de tas suivante juste après le chargement de la carte mémoire ;
    les modules option, pilotpoint, replay, car_colchg, interview, profile et movie font de même
    (M-066, corrigée dans `88e28cf48`). Le chargeur de mouvements `fn_1_9D420` alloue ses deux
    tables de cinq pointeurs sur 0x14 octets (M-077, corrigée dans `28aea28b3`). Les quatre enregistrements de requête de piste de chaque
    machine sont alloués sur 0xC0 octets dans `car.c` et effacés avec le `sizeof` de leur type,
    0xC8 octets sur AArch64 (M-068, corrigée dans `3440709ff`, où `lp64_audit.py` et
    `ppcoffset_fix.py` de la décomp ont aussi réécrit 99 offsets et tailles en dur). Les 30 cartes
    d'ombre de la course sont allouées en `count * 0x4c` dans `car.c` et initialisées comme des
    `ShadowMap`, 0x60 octets sur AArch64 (M-074, corrigée dans `d12d8d9a8`).
23. **Des objets déclarés plus grands qu'ils ne sont définis** (M-047, trouvée sur Ryujinx,
    corrigée dans `b80cc72c9`) :
    `sasnd.h` déclare la table des pistes du moteur de son `SndTrack[16]`, soit 0x580 octets sur
    AArch64, et son unité de données définit `u8[1344]`, les 0x540 de PowerPC. L'initialisation des
    16 pistes écrit 0x40 octets au-delà, sur l'état du tas dans l'édition de liens du port : le tas
    bascule vers un contexte qui n'existe pas et `HeapArray` devient 0xFFFF0000FFFF0000. Le plantage
    bougeait à chaque build de trace parce que chaque build dispose les objets autrement. Cela
    ressemblait à une concurrence, et ce n'en est pas une. `abi_check.py` compile maintenant une
    sonde `sizeof` pour chaque déclaration de données, comparée à la taille de l'objet qui la
    définit, et en listait 180 à `0c06854e3` ([abi_0c06854e3.md](reports/abi_0c06854e3.md), `overflow`). `1bf8c8bf2` en a
    corrigé 173 ; il en reste 7 à `e40aa622b`, et l'état du tas n'est plus écrasé.
24. **Des tables d'interface dont les mots réservés restent sur 32 bits** (M-048, trouvée sur
    Ryujinx, corrigée dans `bb961e5a9`) : les stream joints de CRI et le lecteur vidéo appellent à travers des tables qui
    commencent par trois mots réservés. Les lecteurs les déclarent de la taille d'un pointeur
    (`void *reserved[3]`), les unités de données en `u32`. Sur AArch64, chaque fonction qui suit
    est décalée d'une case pour le lecteur : la création ADXT demande au tampon circulaire
    combien il contient de données (`get_count`, deux arguments) et appelle `get_chunk` (quatre
    arguments), qui écrit son résultat par un quatrième argument NULL. Le lecteur atteint la
    table par le pointeur d'un objet, pas par son nom, donc `make abi-check` ne peut pas la voir.
25. **Des valeurs utilisées depuis des fonctions définies `void`** (M-049, trouvée sur Ryujinx,
    corrigée dans `7e43d7b89`, 6 restent) :
    les enveloppes `void` de MWCC qui finissent par un appel laissaient le r3 de l'appelé à un
    appelant qui déclare une valeur de retour. L'enveloppe d'allocation de l'affichage,
    `fn_80071794`, ne passait en plus sa taille au crochet que par r3 ; sur AArch64, le crochet a
    reçu sa propre adresse comme taille, et l'appelant a reçu 0. La fusion de types de GCC ne dit
    rien quand seul le type de retour diffère, donc `abi_check.py` balaie les sources à la
    recherche de ces utilisations : 105 pour 86 fonctions à `cce01cffc`, dont la plupart ne marchent que
    tant que GCC fait du dernier appel un appel terminal.
26. **Du code qui parcourt des structures par offsets d'octets PowerPC** (M-051, trouvée sur
    Ryujinx, corrigée dans `89f1afd68`) : `fn_80009CD4`, le redimensionnement de bloc de `heap.c`, lit et écrit les cellules et
    les descripteurs du tas en mots `u32` à leurs offsets PowerPC (en-tête de 32 octets, `next` à
    +4, 12 octets par descripteur), alors que le reste du fichier utilise les types `Cell` et
    `HeapDesc` (0x30 et 0x18 octets sur AArch64). Les liens qu'elle écrit sont des pointeurs
    tronqués à 32 bits ; le premier relu a fauté à 0x326000. Comme les tailles littérales du
    constat 22, aucun contrôle de types ne voit ces offsets : ils apparaissent un par un. La saisie
    de nom du titre en est une autre (M-060) : `fn_8_EFA4` lit ses entrées de menu à `+ 0x14` par
    entrée et leurs pointeurs de +4 à +16, alors que le même fichier type la table en `MenuEntry`.
    Sa sortie, `fn_8_FF9C`, lit les handles de tâche de l'objet de saisie à +4 et +24, après deux
    champs `uptr` (M-064). L'exécuteur de tâches de la carte mémoire appelle ses handlers d'état
    depuis une table de pointeurs indexée par `state << 2` (M-065, corrigée dans `f89145bab`). La remise à zéro des
    machines `fn_1_22F90` écrit tout le corps par offsets PowerPC et lit ses quatre pointeurs à
    `+ 0x488` par pas de 4 octets, là où `CarBody` les place à 0x490 par pas de 8 (M-067, corrigée dans `f566a7f6f`). La mise en place CPU
    `fn_1_C489C` lit le pointeur du bloc CPU à 0x484, là où `CarBody` le place à 0x488 (M-069, corrigée dans `766bb2826`).
27. **Des vues locales d'une table de données** (M-053, trouvée sur Ryujinx) : `fn_8_B7C` de
    `title.c` lit la table des sous-modes `lbl_8_data_318` à travers sa propre structure, convertie à
    partir de l'adresse de la table, avec les largeurs PowerPC (16 octets par entrée, deux pointeurs
    de fonction dans des `u32`). Le type de la table a des entrées de 32 octets sur AArch64, donc le
    lecteur a appelé une chaîne de nom comme une fonction. Une conversion cache la vue à la fusion
    de types de GCC ; seule l'exécution la trouve. Une table d'adresses d'objets fait de même pour
    les écritures (M-057) : le découpage de l'arène de main_rel écrit l'adresse de chaque zone de
    travail par un `u32 *` pris dans une telle table, dans des objets que tous les fichiers déclarent
    `u32`, et le chargeur de fichiers a ensuite lu dans la moitié basse de l'adresse. La saisie de
    nom du titre avait deux telles vues de sa table d'options : `fn_8_EFA4` par offsets d'octets
    (M-060) et `fn_8_DD64` par une structure locale de 32 octets sur AArch64 pour des entrées de 40
    (M-062). Des objets ont aussi de telles vues : l'initialisation de l'objet burner lisait son
    pointeur propriétaire en `u32` à 0x48 (M-072), et l'objet modèle du pilote a trois vues qui ne
    concordent que sur PowerPC, si bien que sur AArch64 `fn_1_A7B5C` range des flottants de 0x10C à
    0x11F là où `FnA7E60Object` garde les pointeurs du modèle et des textures (M-075, corrigée dans
    `7cbae3891`). Le chargeur de mouvements parcourt les enregistrements `ColiSub54` de 0x58 octets de
    la piste par sa propre vue de 0x50 octets (M-080, corrigée dans `7afb3aad6`). Le constructeur
    de lignes des CPU lit `ColiWork.probes` à son offset PowerPC, 0x6C octets trop tôt, parce que
    `ColiContact` contient un pointeur (M-086, corrigée dans `d040f90af`). La table de zones des CPU
    de la piste reste dans l'ordre des octets du disque : son terminateur -1.0 n'est jamais trouvé
    et le constructeur de lignes boucle (M-087, corrigée dans `0ef676d61`). `enemy_ctrl.c` parcourt
    les machines par une vue `Machine` de 0x628 octets là où `CarBody` en fait 0x640, et écrit à
    travers les pointeurs `ai` qu'il lit de travers (M-088, corrigée dans `16fb26b4d`). Le serveur de
    flux ADX reçoit ensuite un handle CVFS avec `0x3D800` dans sa moitié haute et 0 dans sa moitié
    basse (M-089, corrigée dans `241f10025` : `adx_sje.c` écrivait la taille du tampon à l'offset PowerPC
    de `read_size`), et le fondu de sortie du logo AV sortait rouge, sa rampe d'alpha dans le canal
    rouge (M-090, corrigée dans `4a94ff096`). Les deux vtables de périphériques CVFS sont typées
    avec des mots `u32` pour leurs derniers emplacements : `cvFsOpen` appelle un emplacement situé
    au-delà (M-091, corrigée dans `8d6547fee`). Au départ de la course de la démo d'attraction,
    `fn_1_2E268` lit 28 pointeurs de pilote de `lbl_1_bss_3C30.unk_2C` qu'une écriture en bloc de
    flottants de 4 octets a écrasés (M-092, corrigée dans `bb9bc9725` : `game.c` parcourait le tableau de `CarBody` par un
    `Racer` de 0x628 octets). L'étape de suspension des roues passe ensuite la moitié basse de
    `CarBody.unk_498` comme pointeur (M-093, corrigée dans `986bfc935`), et `fn_1_FB87C` donne des handles
    d'objets texture à `GXInitTexObjLOD` (M-094, corrigée dans `986bfc935`). Avant la première frame de
    la course, `fn_1_864E8` fait ensuite une faute en lisant les drapeaux de la machine visée par la
    caméra (M-095, corrigée dans `d9b23c85f` : les autres unités indexaient le tableau des machines au
    pas de 0x620). `bg_san.c` `fn_1_D8FC4` range ensuite les pointeurs des projecteurs du décor en
    mots de 4 octets, et `cloth.c` `fn_1_1030D4` déréférence leur moitié basse (M-096, corrigée dans `4a834e917`).
    Plusieurs appelants de l'allocateur de la table d'ordre `fn_1_548AC` passent ensuite des tailles de
    nœud PowerPC (12 octets pour un nœud de 24), si bien que le contexte d'un nœud écrase le `next` du
    suivant (M-097, corrigée dans `4791cfaf3`).
    La requête de collision des roues de la tâche de course fait ensuite une faute à 0 dans `coli.c`
    `fn_1_17098` (M-098, non revue à
    `f53c4ff39` depuis qu'`OrdTblWork` et `ColiWork` ne se chevauchent plus dans le bloc de travail
    partagé). Un thread de surveillance a ensuite trouvé une source de corruption : `_prolog.c` donne
    à la table d'ordre la moitié basse d'un pointeur d'arène de 8 octets par une vue `u32` de
    `lbl_1_bss_C`, donc ses nœuds tombent dans la mémoire basse non mappée (M-099).
    `bg_for.c` `fn_1_DCBF4`, le hook de projecteurs d'un autre décor, garde le pointeur `s32` de
    M-096 : `cloth.c` `fn_1_1030D4` fait donc encore une faute à `0x900000` sur certains runs (M-100). M-099
    et M-100 corrigées (`38c84bf68`), quelque chose écrit à chaque frame un enregistrement de
    16 octets sur la première tête de la table d'ordre, que le parcours d'affichage appelle ensuite
    (M-101, non revue à
    `6ebe4d985` depuis que la coupe de table de `background.c` passe par les membres d'`OrdTblWork`).
    Trois runs y font encore une faute à trois endroits avant la première frame de la course (M-102).
    L'une d'elles est un écrasement de pile : `live_camera.c` `fn_1_EE44` donne à `fn_8006F4E0` un seul
    `s16` là où elle en écrit trois (M-103). Les deux sont corrigées à `b2cb0efe9`, où les trois
    runs font une faute au même endroit : `background.c` garde le handle MMU d'un objet du décor dans
    `lbl_1_data_2A7E0.unk_7C` et lit à travers lui (M-104). C'est corrigé à `ae1ef0fb0` ; là, M-101 revient sur deux runs sur
    trois (dont l'un d'abord lu comme une faute de `burner.c` `fn_1_98F28` : l'enregistrement avait
    aussi écrasé `entries[1].next`, que le parcours a suivi après ce callback), et le troisième fait
    une faute dans `ARStartDMA` avec le tampon NULL de `som.c` comme destination : le tas 2 n'a pas
    pu donner à `fn_1_1304C` ses deux tampons de flux de 32 Ko, et un run à `4feb4aad7` montre aussi
    le tas 2 écrasé (M-105). Une faute de boot à `0xFF`
    vue avec certaines éditions de liens est le bloc de retour de force de `lg.c`, 0x1508 octets sur
    l'hôte dans une case de 0x11F8 : son init écrit 0x310 octets après `lbl_80199670` à chaque boot
    (M-106, corrigée dans `eaa11d5f2` : les entrées prennent la taille hôte, 0x1558). À `2b2c2ac3f`
    et `4feb4aad7`, les six runs font une faute dans le parcours de la table d'ordre sur
    l'enregistrement de M-101, et M-105 n'est pas revue. Cet
    enregistrement est une `LoadEntry` : `objput.c` donne aux chargeurs un handle de fichier de
    100 octets, `lbl_1_bss_6C7DC`, alors que le `LoadFile` hôte fait 0x80 octets, et `fn_1_45730`
    écrit son entrée à +0x70, sur la table d'ordre qui suit (M-101, corrigée dans `6f79bd094`). À `809795972`, la tâche de
    course tourne : deux runs sur trois font une faute dans la requête de collision des roues de
    M-098, le troisième sur le manque du tas 2 (M-105). À `8c17437c0`, les deux sont corrigées (l'échange
    des curseurs de `TrackQuery` de M-098 passait par un `u32 *` et inversait les moitiés d'un
    pointeur), et la course tombe sur trois nouvelles fautes (M-107). À `1083daa2f`, deux d'entre elles ont disparu ; le
    `LoadWork.block` NULL de la file de chargement (M-107 #1) reste, une vue d'effet et `car.c`
    `fn_1_892FC` font les fautes suivantes (M-108), et la corruption du tas 2 revient à une place
    répétable (M-105). À `3124ae2e0`, un run continue pour la première fois : 197 s, frame
    10 200, l'écran titre avec son logo et « press start » sur une scène 3D qui reste noire à
    quelques points près (68 draws, 105 textures par frame) ; un autre run se bloque dans la file de
    frames du port, et un fait une faute sur deux handles MMU lus comme un pointeur (M-109). À `7f25e6747` (M-109 corrigée, en-têtes GCMF lus en big-endian), la scène 3D de l'écran
    titre s'affiche : le logo sur la piste, puis une machine (jusqu'à 128 draws et 235 textures par
    frame) ; deux runs sur trois tiennent les 150 s sans faute, le troisième fait une faute dans la
    tâche d'affichage du burner sur un pointeur de pool NULL (M-110). À `d47b60687` (M-110 et M-107 #1
    corrigées : un enregistrement d'événement de voiture gardait la moitié d'un pointeur `CarBody`),
    aucune ne revient ; la scène 3D de l'écran titre apparaît, avec des frames jusqu'à 210 333 vertices et
    2 995 états que les tampons GPU par frame du port ne peuvent pas contenir, et deux runs sur trois
    font une faute dans le moteur son sur un offset de banque sonore big-endian lu en natif (M-111).
    À `c7820da5b` (M-111 corrigée), chaque run fait une faute plus tôt, avant la frame 600, dans le même
    tick du moteur son : un emplacement de voix utilisé a une voix AX NULL (M-112). À `e8d07ad91`
    (M-112 corrigée), chaque run fait une faute un appel plus loin dans le même tick : une voix active
    dont l'en-tête de note `hdr` est NULL (M-113). À `6c391e907` (M-113 corrigée : les mises à jour
    des voix du moteur prennent le verrou d'interruptions), aucun run ne fait de faute pour la
    première fois ; à partir de la frame 374, la scène d'éclairs de l'écran titre (jusqu'à 212 161
    vertices, 3 018 états et 60 copies) est sautée par les tampons GPU par frame du port (976 et 986
    frames sur deux runs). Avec ces tampons agrandis (32 Mio de vertices, 16 Mio d'uniformes, 4 Mio de
    commandes par emplacement), la scène est dessinée, et chaque run fait ensuite une faute à sa
    première commande son : `fn_8005CBF4` passe une voix AX NULL à `AXSetVoiceState` (M-114, la
    fenêtre de M-112 sur un autre chemin). À `f1c1cb694` (M-114 corrigée), aucun run ne fait de
    faute : la scène d'éclairs du titre est dessinée, à environ 1,4 frame par seconde sur Ryujinx
    (les frames 374 à 600 prennent quelque 156 s), le fil de jeu occupé par le décodage des vertices
    sur le CPU dans le port. À `559a35fb6` (rayons GCMF lus en big-endian dans le culling des effets), la
    scène du titre est inchangée : la frame 600 compte toujours 916 à 923 draws et 129 441 à 129 663
    vertices, et aucun run ne fait de faute. Le premier run sur console (port `dff69d0`, décomp
    `f1c1cb694`) s'arrête 0,9 s après `entering main` : `fn_1_814` de `_prolog.c` écrit dans le littéral
    de chaîne `"ja.gmo"`, que GCC place dans la `.rodata` en lecture seule (M-115) ; Ryujinx ne fait pas
    respecter cette protection. À `9e84d2ec2` (M-115 corrigée : le nom est construit dans une copie
    modifiable), l'écriture va dans `.data` et le second run sur console atteint la frame 304 (titre),
    puis fait une faute sur un `LoadFile *` que `fn_80071484` d'`avload.c` garde dans un `s32` (M-116) :
    Ryujinx charge l'exécutable sous 4 Gio, où un pointeur vers la `.bss` coupé à 32 bits fonctionne
    encore. À `e1b321d0f` (M-116 corrigée : le handle est un `void *`), l'ELF le garde dans des registres
    64 bits, les trois runs Ryujinx se terminent sans faute et l'un atteint pour la première fois la
    frame 900 (1 177 draws).
    Le filtre de modèles du burner
    `fn_1_9CF78` parcourt les entrées du `.gma` chargé, des paires de handles de 8 octets, comme
    des enregistrements `{s32, char *}` de 16 octets (M-082, corrigée dans `94466d3da`), et sa liste de groupes, `lbl_1_data_2CC30`, se
    termine par un `u32` de 4 octets là où elle lit un pointeur de 8 octets (M-084, corrigée dans `260554a83`).
28. **Des index non signés qui passent sous zéro** (M-058, trouvée sur Ryujinx) : `fn_1_F2740` de
    `ghost.c` lit une table de temps de 30 mots à `(a - 1) * 6 + b` avec des opérandes `u32`, et son
    appelant passe `a == 0`. PowerPC ajoute l'index bouclé à une adresse 32 bits et lit les 24 octets
    avant la table (la fin de la table retail précédente) ; AArch64 l'étend par des zéros et lit à
    16 Gio de là. La même expression est sans danger dans une build 32 bits, donc ni le probe ni les
    contrôles de types ne la voient, et garder les valeurs retail demande aussi de garder les deux
    tables adjacentes (constat 19).

## Conséquence pour le port Switch

1. Le jeu se lie dans le NRO (`make game-nro`) et démarre sur Ryujinx avec le disque USA : le
   launcher monte le disque, lance l'audio et le renderer, et entre dans le `main` du jeu, qui passe
   sa mise en place (M-030 à M-032), garde son arène 64 bits (M-033 à M-035, `94a17a97d`),
   exécute `OSInit`, `DVDInit`, `VIInit`, `VIConfigure`, tout `GXInit`, la mise en place de
   l'affichage de `fn_80071D30` (M-036, M-037), change de FIFO GX (`fn_8006FD1C`), lit `fze.str`
   et le module d'exemple `fze.sample.rel` (M-038), dont le `_prolog` déchiffre
   `enemy_line/line__.bin` (M-039). Il lie ensuite le module 1 (`main_rel`), exécute son `_prolog`
   puis charge et décode sa première police (M-040, M-041).
2. Il va plus loin une fois M-045 corrigée : il mappe la table des véhicules
   (`mmu: 0x23800000-0x23806000`), crée les threads du son et s'arrête dans le démarrage du son
   (`fn_1_9FFD8`, `sound.c`). Là, la table des pistes du moteur de son, définie à sa taille PowerPC,
   écrase l'état du tas (M-047).
3. R1 (TU collapse) descend à 48 sites communs, tous dans du code SDK que le port remplace.
4. Le code du jeu est compilé avec `-fcommon` (les définitions provisoires de MWCC) et
   `-fno-strict-aliasing` (MWCC n'a jamais utilisé l'aliasing basé sur les types ; constat 17). Le port fournit
   `src/compat/` (intrinsics, hooks `fzgx_platform_*` de la décomp, runtime CodeWarrior).
5. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AR/AX → libnx, toutes écrites, avec les
   fonctions de synchronisation et de PE de GX et le reste de l'OS du SDK (`os_sdk.c`). La carte
   mémoire est écrite (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
