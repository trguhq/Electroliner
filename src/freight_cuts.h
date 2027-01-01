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
    {-11853.74f, -76739.86f, -11853.44f, -76699.87f, "b1b1a2r1g3f0b1b3b5h3b1t1b7", 3, 8},      // racine_interchange_1950, interchange_north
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
    {-20210.92f, -112668.94f, -20170.92f, -112668.93f, "b0b1b2b3b5b6g0g1h0h1r0t0", 4, 12},      // valley_1951, Milwaukee Road, yard lead and fourth through track
    {-20412.80f, -112720.19f, -20375.99f, -112735.86f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 2, 6},      // valley_1951, Milwaukee Road, team track 1
    {-20452.91f, -112703.12f, -20416.11f, -112718.78f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 1, 2},      // valley_1951, Milwaukee Road, team track 1
    {-20439.73f, -112703.43f, -20402.80f, -112718.79f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 3, 10},      // valley_1951, Milwaukee Road, team track 2
    {-20334.66f, -112739.43f, -20298.12f, -112754.84f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 1, 2},      // valley_1951, Milwaukee Road, team track 3
    {-20421.57f, -112695.48f, -20384.72f, -112711.02f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 3, 9},      // valley_1951, Milwaukee Road, team track 4
    {-20351.71f, -112719.60f, -20314.99f, -112735.45f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 1, 4},      // valley_1951, Milwaukee Road, team track 5
    {-20348.59f, -112713.85f, -20311.76f, -112729.46f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 1, 4},      // valley_1951, Milwaukee Road, team track 6
    {-20380.65f, -112695.18f, -20343.77f, -112710.67f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 2, 7},      // valley_1951, Milwaukee Road, team track 7
    {-20373.08f, -112691.59f, -20336.18f, -112707.04f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 2, 6},      // valley_1951, Milwaukee Road, team track 8
    {-20352.99f, -112690.85f, -20316.39f, -112706.98f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 1, 2},      // valley_1951, Milwaukee Road, team track 9
    {-20360.18f, -112678.73f, -20323.10f, -112693.69f, "b0b1b2b3b4b5b6b7b8b9r0r1a0", 2, 5},      // valley_1951, Milwaukee Road, team track 10
    {-19932.18f, -112707.80f, -19972.18f, -112707.80f, "b0b1b2b3b4b5b6b7b8b9a0a1", 8, 23},      // valley_1951, Milwaukee Road, house lead and first house track
    {-19931.32f, -112704.01f, -19971.32f, -112704.01f, "b0b1b2b3b4b5b6b7b8b9a0a1", 6, 17},      // valley_1951, Milwaukee Road, second house track
    {-19931.51f, -112700.01f, -19971.51f, -112700.01f, "b0b1b2b3b4b5b6b7b8b9a0a1", 6, 19},      // valley_1951, Milwaukee Road, third house track
    {-19931.74f, -112695.60f, -19971.74f, -112695.60f, "b0b1b2b3b4b5b6b7b8b9a0a1", 5, 15},      // valley_1951, Milwaukee Road, fourth house track
    {-19931.97f, -112691.81f, -19971.97f, -112691.81f, "b0b1b2b3b4b5b6b7b8b9a0a1", 5, 16},      // valley_1951, Milwaukee Road, fifth house track
    {-20020.09f, -112682.24f, -19980.09f, -112682.24f, "b0b1b2b3b5b6g0g1h0h1r0t0", 1, 4},      // valley_1951, Milwaukee Road, first through track
    {-20194.58f, -112674.20f, -20154.58f, -112674.21f, "b0b1b2b3b5b6g0g1h0h1r0t0", 4, 13},      // valley_1951, Milwaukee Road, third through track
    {-20048.10f, -112664.97f, -20008.11f, -112665.37f, "b0b1b2b3b5b6g0g1h0h1r0t0", 1, 2},      // valley_1951, Milwaukee Road, fifth through track
    {-20252.76f, -112661.19f, -20212.76f, -112661.18f, "b0b1b2b3b5b6g0g1h0h1r0t0", 3, 8},      // valley_1951, Milwaukee Road, sixth through track
    {-20287.47f, -112657.40f, -20327.47f, -112657.40f, "b0b1b2b3b5b6g0g1h0h1r0t0", 3, 9},      // valley_1951, Milwaukee Road, seventh through track
    {-20217.57f, -112653.17f, -20177.57f, -112653.15f, "b0b1b2b3b5b6g0g1h0h1r0t0", 3, 8},      // valley_1951, Milwaukee Road, eighth through track
    {-20351.97f, -112653.25f, -20311.97f, -112653.21f, "b0b1b2b3b5b6g0g1h0h1r0t0", 1, 2},      // valley_1951, Milwaukee Road, eighth through track
    {-20611.36f, -112629.03f, -20571.62f, -112624.97f, "g0g1g2f0f1h2b4", 2, 5},      // valley_1951, Milwaukee Road, south lead and quay track
    {-20641.21f, -112658.32f, -20601.31f, -112655.56f, "b0b1b2b3b5b6g0g1h0h1r0t0", 5, 14},      // valley_1951, Milwaukee Road, ninth through track
    {-20144.73f, -112641.21f, -20104.73f, -112641.20f, "b0b1b2b3b5b6g0g1h0h1r0t0", 1, 2},      // valley_1951, Milwaukee Road, tenth through track
    {-20636.93f, -112648.71f, -20597.02f, -112645.99f, "b0b1b2b3b5b6g0g1h0h1r0t0", 1, 4},      // valley_1951, Milwaukee Road, tenth through track
    {-20632.96f, -112641.83f, -20593.24f, -112637.21f, "g0g1g2f0f1h2b4", 2, 6},      // valley_1951, Milwaukee Road, short track by the lumber yard
    {-19896.78f, -112254.54f, -19889.61f, -112293.75f, "b0b2b4b7g0g2h0h1h2r1t1", 4, 11},      // valley_1951, Milwaukee Road, Reed Street yard, east lead and sixth track
    {-20250.75f, -111989.13f, -20210.85f, -111991.93f, "b0b2b4b7g0g2h0h1h2r1t1", 3, 9},      // valley_1951, Milwaukee Road, Reed Street yard, east lead and sixth track
    {-19968.33f, -112240.10f, -19968.67f, -112280.10f, "b0b2b4b7g0g2h0h1h2r1t1", 3, 8},      // valley_1951, Milwaukee Road, Reed Street yard, west lead and first track
    {-20150.80f, -112008.25f, -20111.97f, -112017.68f, "b0b2b4b7g0g2h0h1h2r1t1", 1, 4},      // valley_1951, Milwaukee Road, Reed Street yard, west lead and first track
    {-19950.10f, -112357.31f, -19950.10f, -112397.31f, "b0b2b4b7g0g2h0h1h2r1t1", 3, 9},      // valley_1951, Milwaukee Road, Reed Street yard, second track
    {-19933.38f, -112264.11f, -19933.39f, -112304.11f, "b0b2b4b7g0g2h0h1h2r1t1", 5, 15},      // valley_1951, Milwaukee Road, Reed Street yard, third track
    {-19917.80f, -112291.39f, -19917.74f, -112331.39f, "b0b2b4b7g0g2h0h1h2r1t1", 2, 7},      // valley_1951, Milwaukee Road, Reed Street yard, fourth track
    {-19900.08f, -112291.42f, -19899.38f, -112331.41f, "b0b2b4b7g0g2h0h1h2r1t1", 3, 9},      // valley_1951, Milwaukee Road, Reed Street yard, fifth track
    {-20173.60f, -107974.49f, -20151.47f, -108007.81f, "b0b1b3g1h0b5b8r0g0b2", 4, 8},      // chase_yard_1950, chase_south_1
    {-20175.39f, -107957.68f, -20153.27f, -107991.00f, "h0h1h2h0h3g0b4b7h1h2g2", 6, 10},      // chase_yard_1950, chase_south_2
    {-20170.81f, -107954.64f, -20148.69f, -107987.96f, "b1b2a0b6b8b0r1a1b3b5g1t0", 7, 11},      // chase_yard_1950, chase_south_3
    {-20166.90f, -107952.04f, -20144.77f, -107985.36f, "b7b3h0g2b1b9r2b2h4g0", 4, 9},      // chase_yard_1950, chase_south_4
    {-20074.28f, -108081.40f, -20052.17f, -108114.73f, "g0g1g2h2f0", 2, 5},      // chase_yard_1950, chase_body_5
    {-20038.15f, -108128.23f, -20016.03f, -108161.56f, "b2b0h1b5b3a2b8g1r0", 5, 9},      // chase_yard_1950, chase_body_7
    {-20060.43f, -108087.80f, -20038.30f, -108121.12f, "h2h0h1h3h4h0g1h2h1", 7, 11},      // chase_yard_1950, chase_body_8
    {-19903.50f, -108317.30f, -19881.37f, -108350.63f, "b3b6a0b1f1", 2, 5},      // chase_yard_1950, chase_body_8b
    {-20073.46f, -108054.44f, -20051.33f, -108087.77f, "b0b4b2g2r1b7t1b1a3b9", 7, 11},      // chase_yard_1950, chase_body_9
    {-19947.90f, -108243.56f, -19925.77f, -108276.88f, "b5b8h1b3b6g0b2", 4, 8},      // chase_yard_1950, chase_body_9
    {-20121.18f, -107975.70f, -20099.05f, -108009.02f, "b6b1b0r2b3b7a1g1b4t2", 6, 10},      // chase_yard_1950, chase_body_10
    {-20019.41f, -108128.99f, -19997.28f, -108162.31f, "h1h3g0h0b2h2h4", 4, 8},      // chase_yard_1950, chase_body_10
    {-20118.01f, -107973.60f, -20095.89f, -108006.92f, "b9r0r1r2b8b0r1b5r0", 7, 11},      // chase_yard_1950, chase_body_11
    {-19976.96f, -108186.04f, -19954.84f, -108219.36f, "b2b4b1a0t0b6g2b3", 5, 9},      // chase_yard_1950, chase_body_11
    {-19963.98f, -108254.23f, -19941.85f, -108287.55f, "b1g1b3h0b5", 3, 6},      // chase_yard_1950, chase_mid_3
    {-19962.64f, -108262.94f, -19940.51f, -108296.26f, "g0g2g1f0f2h3", 3, 6},      // chase_yard_1950, chase_mid_2
    {-19963.50f, -108268.32f, -19941.37f, -108301.65f, "b0b7a2b2", 2, 4},      // chase_yard_1950, chase_mid_1
    {-20038.64f, -108168.17f, -20016.52f, -108201.49f, "b3b2h1b6b0g1", 4, 8},      // chase_yard_1950, chase_west_6
    {-20048.92f, -108159.38f, -20026.79f, -108192.71f, "h0h2g0b1h1h3", 4, 8},      // chase_yard_1950, chase_west_5
    {-20080.76f, -108118.11f, -20058.64f, -108151.43f, "r0b9r1b8b4r2b5b1", 6, 10},      // chase_yard_1950, chase_west_4
    {-20102.10f, -108092.66f, -20079.98f, -108125.99f, "b8b0b2g2b3a1b6b7", 5, 9},      // chase_yard_1950, chase_west_3
    {-20054.84f, -108170.53f, -20032.72f, -108203.85f, "t0t1t3b5", 2, 4},      // chase_yard_1950, chase_west_2
    {-20088.34f, -108126.75f, -20066.22f, -108160.07f, "b4b1r0b2b9h0", 4, 8},      // chase_yard_1950, chase_west_1
    {-20159.43f, -108165.01f, -20134.51f, -108196.30f, "h0h1g0h2g1", 3, 5},      // chase_yard_1950, chase_engine_1
    {-20000.86f, -108296.77f, -19970.89f, -108323.26f, "h0h1h2h3", 1, 3},      // chase_yard_1950, chase_coal
    {-20171.09f, -108092.97f, -20186.50f, -108111.00f, "h1g0", 0, 1},      // chase_yard_1950, chase_open_6
    {-20153.80f, -108120.44f, -20181.50f, -108121.41f, "g1h3h0", 1, 1},      // chase_yard_1950, chase_open_8
    {0, 0, 0, 0, "", 0, 0}
};
static const int NSIDE_CUTS = 102;
