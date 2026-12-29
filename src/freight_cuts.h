// Written by tools/freight_tracks.py --cuts from the places' files (data/pettibone_yard_1950.json and the others, each one's
// "cars"): do not edit. Where cars stand on the side tracks: from (ax, az) towards (bx, bz), world metres (x east, z south);
// the cars a cut is drawn from; between nmin and nmax of them (nmax 0: those cars, always). src/sim.cpp, freight_stand_side.
static const SideCut SIDE_CUTS[] = {
    {-14319.65f, -32873.27f, -14320.91f, -32833.29f, "b0b1b2b3b4b5a0a1r0r1g0g1h0f0t0b6b7b8", 5, 11},      // pettibone_yard_1950, class_4
    {-14312.01f, -32871.03f, -14313.27f, -32831.05f, "h0h1h2h3h4h0h1g0g2h2h3", 4, 10},      // pettibone_yard_1950, class_5
    {-14307.91f, -32851.89f, -14309.18f, -32811.91f, "b0b3b5b7r0r1r2a0a2b9b1", 3, 8},      // pettibone_yard_1950, class_6
    {-14302.09f, -32874.72f, -14303.35f, -32834.74f, "t0t1t2t3g0g1g2f0f1f2b2b4", 3, 8},      // pettibone_yard_1950, class_7
    {-14291.64f, -32933.42f, -14292.90f, -32893.44f, "b1b2b4b6b8a1a3g1h2h4r0b0b5", 4, 9},      // pettibone_yard_1950, class_8
    {-14287.44f, -32933.29f, -14288.70f, -32893.31f, "h0h2h4g0g2g3h1h3f1", 2, 7},      // pettibone_yard_1950, class_9
    {-14283.15f, -32933.15f, -14284.40f, -32893.17f, "f0f1f2g0g1b3b7t1", 1, 6},      // pettibone_yard_1950, class_10
    {-14223.07f, -32925.26f, -14224.32f, -32885.28f, "b2g1f0h3b6", 1, 2},      // pettibone_yard_1950, back_lead
    {-14368.70f, -32373.41f, -14370.06f, -32333.43f, "c0c0c0c0", 2, 3},      // pettibone_yard_1950, caboose_track
    {-6010.75f, -120.06f, -6001.49f, -81.14f, "b0b0a0r0h2g2f1b0b1b3h2b0t0g2b5", 4, 9},      // oakton_interchange_1950, interchange_lead
    {-5983.84f, -25.55f, -5993.09f, -64.46f, "b0b2b4h0g0t1b7f1", 1, 4},      // oakton_interchange_1950, interchange_2
    {-11850.05f, -76739.91f, -11848.31f, -76699.95f, "b1b1a2r1g3f0b1b3b5h3b1t1b7", 3, 8},      // racine_interchange_1950, interchange_north
    {-11855.37f, -76313.75f, -11854.90f, -76273.75f, "h0h1h3h4h2", 1, 3},      // racine_interchange_1950, luedke_coal
    {-11853.62f, -76099.11f, -11853.38f, -76059.12f, "h1g0h3g1", 0, 2},      // racine_interchange_1950, waylite_block
    {-7946.95f, -8660.58f, -7965.04f, -8696.25f, "f0f1g0g1b3f2b5g2", 1, 3},      // northfield_team_yard_1950, team_4
    {-7981.07f, -8647.21f, -7990.43f, -8686.10f, "b2g0f1b6", 0, 2},      // northfield_team_yard_1950, team_3
    {-8166.91f, -9268.66f, -8181.43f, -9305.93f, "h0h2f0f1h3b4", 1, 3},      // northfield_team_yard_1950, northfield_siding
    {-13982.00f, -62912.58f, -13982.21f, -62872.58f, "a0b0a2a1b5a3", 0, 0},      // nash_sidings_1950, nash_west
    {-13953.72f, -62864.91f, -13953.56f, -62824.91f, "a1a0b1a3a2b8a0", 0, 0},      // nash_sidings_1950, nash_east_1
    {-13948.20f, -62739.67f, -13948.36f, -62779.67f, "b0a2a1b3", 0, 0},      // nash_sidings_1950, nash_east_2
    {-6572.81f, -2489.07f, -6583.10f, -2527.70f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_35162_dempster_st_team_track
    {-6749.72f, -3237.44f, -6760.01f, -3276.08f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_35991_public_service_co
    {-7375.13f, -5883.03f, -7384.33f, -5921.95f, "t0t1t2t3", 0, 1},      // freight_spurs_1950, spur_38632_kutten_oil_co_kutten_bros_co
    {-14354.12f, -34304.31f, -14354.04f, -34264.32f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_70070_16th_st_team_track
    {-14352.31f, -34459.29f, -14352.22f, -34419.30f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_70165_north_shore_lumber_supply_co
    {-14332.28f, -36168.18f, -14332.74f, -36128.19f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_71818_9th_st_team_track
    {-14302.03f, -38749.00f, -14302.50f, -38709.01f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_74484_grand_ave_lumber_supply_co
    {-14273.32f, -38897.68f, -14273.13f, -38937.67f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_74762_grand_ave_team_track_1
    {-14144.06f, -59553.01f, -14143.76f, -59593.01f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_95445_snap_on_tool_co
    {-14146.59f, -60604.26f, -14150.09f, -60564.41f, "f0f1b3f2b5", 0, 1},      // freight_spurs_1950, spur_96310_gordon_lumber_co
    {-13965.46f, -64799.80f, -13965.83f, -64839.79f, "h0h1h2h3h4", 0, 1},      // freight_spurs_1950, spur_100617_washington_rd_fuel_lbr_kenos
    {-13542.89f, -67713.62f, -13532.28f, -67752.18f, "t0t1t2t3", 0, 1},      // freight_spurs_1950, spur_103627_team_track_lockwood_oil_mcne
    {-12832.51f, -70247.84f, -12843.50f, -70209.38f, "b0b1b3b5b7r0", 0, 1},      // freight_spurs_1950, spur_106120_berryville_team_track_peacoc
    {-14355.62f, -31043.51f, -14355.98f, -31003.51f, "b0b1b3h0g0b5f0b7t0", 2, 6},      // great_lakes_tracks_1950, gl_interchange_2
    {-14327.59f, -37276.20f, -14326.94f, -37236.23f, "h0h1h3g0h2t1", 0, 2},      // edison_court_yard_1950, ec_ladder
    {-14320.12f, -37282.12f, -14320.59f, -37242.12f, "b0b1b3t0f1b5", 0, 2},      // edison_court_yard_1950, ec_yard_2
    {-14289.87f, -37869.80f, -14289.41f, -37909.80f, "b0b1b3b5b7r0", 1, 2},      // edison_court_yard_1950, ec_team_east
    {-14274.60f, -48203.30f, -14271.25f, -48163.44f, "f0f1b3f2b5", 1, 2},      // zion_tracks_1950, zion_lumber
    {0, 0, 0, 0, "", 0, 0}
};
static const int NSIDE_CUTS = 38;
