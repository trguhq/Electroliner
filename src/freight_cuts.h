// Written by tools/freight_tracks.py --cuts from the places' files (data/pettibone_yard_1950.json and the others, each one's
// "cars"): do not edit. Where cars stand on the side tracks: from (ax, az) towards (bx, bz), world metres (x east, z south);
// the cars a cut is drawn from; between nmin and nmax of them (nmax 0: those cars, always). src/sim.cpp, freight_stand_side.
static const SideCut SIDE_CUTS[] = {
    {-14320.02f, -32873.13f, -14321.32f, -32833.15f, "b0b1b2b3b4b5a0a1r0r1g0g1h0f0t0b6b7b8", 5, 11},      // pettibone_yard_1950, class_4
    {-14312.38f, -32870.89f, -14313.69f, -32830.91f, "h0h1h2h3h4h0h1g0g2h2h3", 4, 10},      // pettibone_yard_1950, class_5
    {-14308.30f, -32851.74f, -14309.61f, -32811.76f, "b0b3b5b7r0r1r2a0a2b9b1", 3, 8},      // pettibone_yard_1950, class_6
    {-14302.46f, -32874.56f, -14303.76f, -32834.58f, "t0t1t2t3g0g1g2f0f1f2b2b4", 3, 8},      // pettibone_yard_1950, class_7
    {-14291.94f, -32933.24f, -14293.25f, -32893.26f, "b1b2b4b6b8a1a3g1h2h4r0b0b5", 4, 9},      // pettibone_yard_1950, class_8
    {-14287.75f, -32933.11f, -14289.05f, -32893.13f, "h0h2h4g0g2g3h1h3f1", 2, 7},      // pettibone_yard_1950, class_9
    {-14283.45f, -32932.98f, -14284.75f, -32893.00f, "f0f1f2g0g1b3b7t1", 1, 6},      // pettibone_yard_1950, class_10
    {-14223.37f, -32925.01f, -14224.67f, -32885.03f, "b2g1f0h3b6", 1, 2},      // pettibone_yard_1950, back_lead
    {-14367.29f, -32373.11f, -14368.60f, -32333.13f, "c0c0c0c0", 2, 3},      // pettibone_yard_1950, caboose_track
    {-6010.75f, -120.09f, -6001.49f, -81.17f, "b0b0a0r0h2g2f1b0b1b3h2b0t0g2b5", 4, 9},      // oakton_interchange_1950, interchange_lead
    {-5983.83f, -25.55f, -5993.09f, -64.46f, "b0b2b4h0g0t1b7f1", 1, 4},      // oakton_interchange_1950, interchange_2
    {-11840.98f, -76741.22f, -11841.20f, -76701.22f, "b1b1a2r1g3f0b1b3b5h3b1t1b7", 3, 8},      // racine_interchange_1950, interchange_north
    {-11846.94f, -76314.73f, -11846.94f, -76274.73f, "h0h1h3h4h2", 1, 3},      // racine_interchange_1950, luedke_coal
    {-11846.88f, -76099.72f, -11846.61f, -76059.73f, "h1g0h3g1", 0, 2},      // racine_interchange_1950, waylite_block
    {-7955.99f, -8692.78f, -7973.10f, -8728.94f, "f0f1g0g1b3f2b5g2", 1, 3},      // northfield_team_yard_1950, team_4
    {-7988.27f, -8674.11f, -7998.33f, -8712.83f, "b2g0f1b6", 0, 2},      // northfield_team_yard_1950, team_3
    {-8178.85f, -9264.84f, -8191.64f, -9302.74f, "h0h2f0f1h3b4", 1, 3},      // northfield_team_yard_1950, northfield_siding
    {-13984.61f, -62912.89f, -13984.67f, -62872.89f, "a0b0a2a1b5a3", 0, 0},      // nash_sidings_1950, nash_west
    {-13957.18f, -62865.01f, -13957.25f, -62825.01f, "a1a0b1a3a2b8a0", 0, 0},      // nash_sidings_1950, nash_east_1
    {-13952.38f, -62739.84f, -13952.31f, -62779.84f, "b0a2a1b3", 0, 0},      // nash_sidings_1950, nash_east_2
    {-6572.81f, -2489.07f, -6583.10f, -2527.70f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_35162_dempster_st_team_track
    {-6749.72f, -3237.44f, -6760.01f, -3276.08f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_35991_public_service_co
    {-7352.70f, -5788.14f, -7362.99f, -5826.77f, "t0t1t2t3", 0, 1},      // freight_spurs_1950, spur_38632_kutten_oil_co_kutten_bros_co
    {-14354.12f, -34304.31f, -14354.04f, -34264.32f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_70070_16th_st_team_track
    {-14352.31f, -34459.29f, -14352.22f, -34419.30f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_70165_north_shore_lumber_supply_co
    {-14332.28f, -36168.18f, -14332.74f, -36128.19f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_71818_9th_st_team_track
    {-14302.03f, -38749.00f, -14302.50f, -38709.01f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_74484_grand_ave_lumber_supply_co
    {-14273.32f, -38897.68f, -14273.13f, -38937.67f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_74762_grand_ave_team_track_1
    {-14147.86f, -59552.57f, -14147.58f, -59592.57f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_95445_snap_on_tool_co
    {-14150.34f, -60603.44f, -14153.72f, -60563.59f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_96310_gordon_lumber_co
    {-13965.46f, -64799.80f, -13965.83f, -64839.79f, "h0h1h2h3h4", 0, 1},      // freight_spurs_1950, spur_100617_washington_rd_fuel_lbr_kenos
    {-13546.32f, -67714.77f, -13535.89f, -67753.38f, "t0t1t2t3", 0, 1},      // freight_spurs_1950, spur_103627_team_track_lockwood_oil_mcne
    {-12832.51f, -70247.84f, -12843.50f, -70209.38f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_106120_berryville_team_track_peacoc
    {0, 0, 0, 0, "", 0, 0}
};
static const int NSIDE_CUTS = 33;
