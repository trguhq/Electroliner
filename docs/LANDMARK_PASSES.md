# Which pass made each landmark

Made by `tools/landmark_passes.py` (see its notes): for each landmark, who wrote the code that draws it and who wrote
its record. A and B are the two authors' passes of work, told apart by each commit's attribution line.
"Made by" names every pass with a tenth or more of the model's lines. A guide to what to go over again.

384 landmarks: A 272, A+B 31, B 81.

## Modelled in their own code

| Landmark | Made by | Model | Its lines | Record's lines | File of the record |
|---|---|---|---|---|---|
| Broadway Armory (built as the Chicago Arena ice rink) | **A** | `src/armory.cpp` (its own model) | A 99%, B 1% | A 66%, B 34% | `data/prominent.json` |
| Belmont-Sheffield Trust and Savings Bank Building | **A** | `src/belmont.cpp` (its own model) | A 100% | A 73%, B 27% | `data/prominent.json` |
| Vic Theatre (Victoria Theatre) | **A** | `src/belmont.cpp` (its own model) | A 100% | A 71%, B 29% | `data/prominent.json` |
| Belle Shore Apartment Hotel | **A** | `src/bryn_mawr.cpp` (its own model) | A 100% | A 52%, B 48% | `data/prominent.json` |
| Bryn Mawr Apartment Hotel | **A** | `src/bryn_mawr.cpp` (its own model) | A 100% | A 63%, B 37% | `data/prominent.json` |
| First Baptist Church, Evanston | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/first_baptist_evanston.json` |
| First Presbyterian Church, Evanston | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/first_presbyterian_evanston.json` |
| Holy Family Church, North Chicago | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/holy_family_north_chicago.json` |
| Holy Trinity Church | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/holy_trinity_milwaukee.json` |
| St. Alphonsus Church | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_alphonsus.json` |
| St. James Church (Wabash Avenue) | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_james_church.json` |
| St. Joseph's Church (Orleans Street) | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_josephs_orleans_street.json` |
| St. Mary of the Lake Church | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_mary_of_the_lake.json` |
| St. Mary's Church, Evanston | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_marys_evanston.json` |
| St. Patrick's Catholic Church | **A** | `src/church.cpp` (a church, from its file) | A 100% | A 100% | `data/churches/st_patricks_milwaukee.json` |
| North Shore Line Edison Court station, Waukegan | **A** | `src/depot.cpp` (a station building) | A 96%, B 4% | A 98%, B 2% | `data/stations.json` |
| North Shore Line Kenosha station | **A** | `src/depot.cpp` (a station building) | A 96%, B 4% | A 43%, B 57% | `data/prominent_wis.json` |
| North Shore Line Milwaukee terminal (6th and Michigan) | **A** | `src/depot.cpp` (the terminal) | A 96%, B 4% | A 47%, B 53% | `data/prominent_wis.json` |
| North Shore Line North Chicago Junction station | **A** | `src/depot.cpp` (a station building) | A 96%, B 4% | A 98%, B 2% | `data/stations.json` |
| North Shore Line Racine station | **A** | `src/depot.cpp` (a station building) | A 96%, B 4% | A 31%, B 69% | `data/prominent_wis.json` |
| North Shore Line Zion station | **A** | `src/depot.cpp` (a station building) | A 96%, B 4% | A 98%, B 2% | `data/stations.json` |
| Edgewater Beach Hotel (1916 main building and 1924 tower building) | **A** | `src/edgewater_nash.cpp` (its own model) | A 98%, B 2% | A 67%, B 33% | `data/demolished.json` |
| Nash Motors (Nash-Kelvinator) main plant | **A** | `src/edgewater_nash.cpp` (its own model) | A 98%, B 2% | A 71%, B 29% | `data/prominent_wis.json` |
| Baha'i House of Worship, Wilmette | **A** | `src/evanston.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Calvary Cemetery gate | **A** | `src/evanston.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Calvary station house (closed 1931) | **A** | `src/evanston.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Dyche Stadium, Northwestern University | **A** | `src/evanston.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Hotel Orrington | **A** | `src/evanston.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Marshall Field Garden Apartments | **A** | `src/field_gardens.cpp` (its own model) | A 100% | A 55%, B 45% | `data/prominent.json` |
| Kenosha gas holders ("Gas Tanks") | **A** | `src/gasholder.cpp` (a gas holder) | A 100% | A 17%, B 83% | `data/prominent_wis.json` |
| Milwaukee Gas Light Co. West Side Works gas holders | **A** | `src/gasholder.cpp` (a gas holder) | A 100% | A 7%, B 93% | `data/prominent_wis.json` |
| Peoples Gas Willow Street Station gas holder | **A** | `src/gasholder.cpp` (a gas holder) | A 100% | A 5%, B 95% | `data/demolished.json` |
| Peoples Gas Willow Street Station, second gas holder | **A** | `src/gasholder.cpp` (a gas holder) | A 100% | A 5%, B 95% | `data/demolished.json` |
| North Shore Line Harrison Street shops | **A** | `src/harrison.cpp` (its own model) | A 99%, B 1% | A 72%, B 28% | `data/prominent_wis.json` |
| Howard Theatre | **A** | `src/howard_theatres.cpp` (its own model) | A 100% | A 78%, B 22% | `data/prominent.json` |
| Norshore Theatre | **A** | `src/howard_theatres.cpp` (its own model) | A 100% | A 75%, B 25% | `data/prominent.json` |
| "I AM" Temple | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/i_am_temple.json` |
| 333 North Michigan Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/333_north_michigan.json` |
| A&P Bakery | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/atlantic_pacific_bakery.json` |
| A. George Schulz Co. (paper boxes) | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/schulz_box_factory.json` |
| A. J. Lindemann & Hoverson Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lindemann_hoverson.json` |
| Allerton Hotel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/allerton_hotel.json` |
| Arcadia Gardens roller rink | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/arcadia_uptown.json` |
| Berger Bedding Company | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/berger_bedding.json` |
| Bismarck Hotel, Palace Theatre and Metropolitan Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/bismarck_hotel_block.json` |
| Black Cat Hosiery Mill | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/black_cat_mill.json` |
| Boston Store | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/boston_store.json` |
| Brooks Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/brooks_building.json` |
| Builders Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/builders_building.json` |
| Carlson Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/carlson_building.json` |
| Carson Pirie Scott & Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/carson_pirie_scott.json` |
| Carson Pirie Scott Men's Store | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/carson_mens_store.json` |
| Chas. A. Stevens Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/stevens_building.json` |
| Chase Yard Roundhouse | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/chase_yard_roundhouse.json` |
| Chicago Daily News Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/daily_news_building.json` |
| Chicago Hardware Foundry | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/chicago_hardware_foundry.json` |
| Chicago Main Post Office | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/chicago_main_post_office.json` |
| Chicago Police Headquarters | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/police_headquarters.json` |
| Chicago Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/chicago_theatre.json` |
| Church of God in Christ (Roberts Temple) | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/roberts_temple.json` |
| Clifton Substation, Commonwealth Edison | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/clifton_substation.json` |
| Coal Dock Bridge, Menomonee River | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/white_coal_bridge.json` |
| Coal Pocket, Canal Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/coal_pocket_canal_street.json` |
| Coca-Cola Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/coca_cola_building.json` |
| Comiskey Park | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/comiskey_park.json` |
| Cooper's, Inc. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/coopers_mill.json` |
| Corn Products Building (Trustees System Service Building) | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/trustees_system_service.json` |
| Courteen Seed Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/courteen_seed.json` |
| Crab Tree Farm | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/crab_tree_farm.json` |
| Cutler-Hammer, Inc. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/cutler_hammer.json` |
| Davis Street station, Chicago & North Western Railway | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/davis_street_station_cnw.json` |
| Deagan Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/deagan_building.json` |
| Dearborn Station | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/dearborn_station.json` |
| Dempster Street Station | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/dempster_street_station.json` |
| Engineering Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/engineering_building.json` |
| Eugene Dietzgen Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/dietzgen_works.json` |
| Evanston Hospital | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/evanston_hospital.json` |
| Exhibitors Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/exhibitors_building.json` |
| Fairbanks, Morse & Co. Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/fairbanks_morse_building.json` |
| Fansteel Metallurgical Corporation | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/fansteel.json` |
| Fansteel Metallurgical Corporation, older works | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/fansteel_old_works.json` |
| Finchley Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/finchley_building.json` |
| First Baptist Church, parish wing | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/first_baptist_evanston_wing.json` |
| First Presbyterian Church, parish house | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/first_presbyterian_evanston_house.json` |
| First Presbyterian Church, rear block | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/first_presbyterian_evanston_rear.json` |
| Fisher Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/fisher_building.json` |
| Fort Dearborn Hotel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/fort_dearborn_hotel.json` |
| Garage, Chicago Avenue at Keeney Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/garage_chicago_avenue_keeney.json` |
| Garland Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/garland_building.json` |
| General Mitchell Field | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mitchell_field_hangars.json` |
| George Ziegler Candy Company | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/ziegler_candy.json` |
| Gimbels | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/gimbels.json` |
| Goldblatt Bros. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/goldblatts_uptown.json` |
| Goldblatt's | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/goldblatts_state_street.json` |
| Grand Trunk Freight House | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/grand_trunk_freight_house.json` |
| Great Lakes Naval Training Center drill halls | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/great_lakes_drill_halls.json` |
| Heil Company, Oklahoma Avenue Plant | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/steel_works_oklahoma_avenue.json` |
| Heyworth Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/heyworth_building.json` |
| Hibbard, Spencer, Bartlett & Company | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/hibbard_spencer_bartlett.json` |
| Holeproof Hosiery Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/holeproof_hosiery.json` |
| Hotel Roosevelt | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/hotel_roosevelt.json` |
| House of Providence | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/house_of_providence.json` |
| Insurance Exchange Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/insurance_exchange_building.json` |
| James A. Mulligan School | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mulligan_school.json` |
| Kesner Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/kesner_building.json` |
| Kimball Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/kimball_building.json` |
| Kunzelmann-Esser Furniture Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/kunzelmann_esser.json` |
| Lake Bluff station, Chicago & North Western Railway | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lake_bluff_station_cnw.json` |
| Lake Forest Hospital | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lake_forest_hospital.json` |
| Lawson Y.M.C.A. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lawson_ymca.json` |
| Lehigh Valley Coal Shed | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lehigh_coal_shed.json` |
| Loft building, 1400 W. Greenleaf Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/greenleaf_loft_1400.json` |
| Loft building, 1500 block of South Wabash Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wabash_loft_1500_block.json` |
| Loft building, 2835 N. Sheffield Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/sheffield_loft_2835.json` |
| Loft building, N 5th Street at St. Paul Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/viaduct_loft_5th_st_paul.json` |
| Loft building, Wabash Avenue south of 17th Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wabash_loft_17th_street.json` |
| London Guarantee Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/london_guarantee.json` |
| Ludington Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/ludington_building.json` |
| Lyon & Healy | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lyon_healy_building.json` |
| Lytton Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lytton_building.json` |
| Main Street station, Chicago & North Western Railway | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/main_street_station_cnw.json` |
| Mallers Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mallers_building.json` |
| Mandel Brothers | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mandel_brothers.json` |
| Manhattan Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/manhattan_building.json` |
| Manz Corporation | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/manz_printing_works.json` |
| Marshall Field & Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/marshall_field.json` |
| Marshall Field & Co. Store for Men | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/marshall_field_store_for_men.json` |
| Marshall Field & Company, Evanston | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/marshall_field_evanston.json` |
| Marywood Academy | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/marywood_academy.json` |
| McCormick Seminary Gymnasium | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mccormick_gymnasium.json` |
| McCormick Theological Seminary | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mccormick_seminary.json` |
| Mecca Flats | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mecca_flats.json` |
| Medical and Dental Arts Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/medical_dental_arts.json` |
| Milprint, Inc. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/milprint.json` |
| Milwaukee Public Library and Museum | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/milwaukee_public_library.json` |
| Milwaukee Road Freight House No. 1 | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/milwaukee_road_freight_house_1.json` |
| Milwaukee Road Freight House No. 7 | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/milwaukee_road_freight_house_7.json` |
| Milwaukee Road Freight Houses | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/milwaukee_road_freight_houses.json` |
| Montgomery Ward Administration Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/ward_administration_building.json` |
| Montgomery Ward Mail Order House | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/ward_catalog_house.json` |
| New Masonic Temple and Oriental Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/new_masonic_temple.json` |
| New Michigan Hotel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lexington_hotel.json` |
| Nordberg Manufacturing Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/nordberg_manufacturing.json` |
| Old Colony Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/old_colony_building.json` |
| Old Dearborn Bank Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/old_dearborn_bank.json` |
| Palmer House | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/palmer_house.json` |
| Pennsylvania Railroad Freight Terminal | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/prr_freight_terminal.json` |
| Pfister & Vogel Bay View Tannery | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/pfister_vogel_bay_view.json` |
| Pfister & Vogel Tannery | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/pfister_vogel_virginia_street.json` |
| Plankinton Packing Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/plankinton_packing.json` |
| Portland Cement Association Research Laboratories | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/portland_cement_laboratories.json` |
| Public Service Company of Northern Illinois, Northbrook | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/public_service_northbrook.json` |
| R.R. Donnelley & Sons, The Lakeside Press | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/donnelley_lakeside_press.json` |
| Randolph-Wells Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/randolph_wells_building.json` |
| Royal Hotel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/royal_hotel.json` |
| Sears, Roebuck & Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/sears_state_street.json` |
| Sears, Roebuck and Company | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/sears_lawrence_avenue.json` |
| Second Baptist Church, Evanston | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/second_baptist_evanston.json` |
| Sheridan Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/sheridan_theatre.json` |
| Snap-on Tools Corporation | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/snap_on_tools.json` |
| Soo Line Freight House No. 2 | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/soo_line_freight_house.json` |
| Speed-O-Print Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/bell_howell_works.json` |
| St. Augustine's Home (Little Sisters of the Poor) | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_augustines_home.json` |
| St. Edward's Church and School | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_edward_racine.json` |
| St. Francis Hospital, Evanston | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_francis_hospital_evanston.json` |
| St. George Greek Orthodox Church | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_george_orthodox.json` |
| St. James Church, transept and chancel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_james_church_rear.json` |
| St. Luke's Hospital | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_lukes_hospital.json` |
| St. Mary's Mission Seminary | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/techny_seminary.json` |
| St. Stanislaus School | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/st_stanislaus_school.json` |
| State-Lake Building and Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/state_lake.json` |
| Steger Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/steger_building.json` |
| Taylor Children's Home | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/taylor_orphan_asylum.json` |
| The Commons, McCormick Seminary | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/mccormick_commons.json` |
| Thomas Jefferson Pumping Station | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/thomas_jefferson_pumping_station.json` |
| Travelling coal bridges, Canal Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/lehigh_coal_bridges.json` |
| Uptown Broadway Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/uptown_broadway_building.json` |
| Uptown Station | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/uptown_station.json` |
| Valencia Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/valencia_theatre.json` |
| Varsity Theatre | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/varsity_theatre.json` |
| Vaulted garages, Chicago Avenue | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/vaulted_garages_chicago_avenue.json` |
| Vautravers Building | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/vautravers_building.json` |
| Viaduct approach, Canal Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/viaduct_ramp_canal_street.json` |
| Vilter Manufacturing Co. | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/vilter_manufacturing.json` |
| W. M. Welch Manufacturing Company | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/welch_scientific.json` |
| Washburne Trade School | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/washburne_trade_school.json` |
| Wieboldt's | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wieboldts_lincoln_avenue.json` |
| William C. Goudy School | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/goudy_school.json` |
| Wilmette Freight House | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wilmette_freight_house.json` |
| Wilmette Village Hall | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wilmette_village_hall.json` |
| Works east of Commonwealth Avenue, North Chicago | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/commonwealth_avenue_east_works.json` |
| Works, 2200 block of South State Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/state_street_works_2200_block.json` |
| Works, Wabash Avenue at 40th Street | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/wabash_works_40th_street.json` |
| YMCA Hotel | **A** | `src/kit.cpp` (a kit building, from its file) | A 100% | A 100% | `data/kit/ymca_hotel.json` |
| Chicago Board of Trade Building | **A** | `src/lasalle_towers.cpp` (its own model) | A 96%, B 4% | A 58%, B 42% | `data/skyline.json` |
| Chicago Temple Building (First Methodist Episcopal Church) | **A** | `src/lasalle_towers.cpp` (its own model) | A 96%, B 4% | A 59%, B 41% | `data/skyline.json` |
| LaSalle-Wacker Building | **A** | `src/lasalle_towers.cpp` (its own model) | A 96%, B 4% | A 35%, B 65% | `data/skyline.json` |
| Carbide and Carbon Building | **A** | `src/loop_towers.cpp` (its own model) | A 100% | A 61%, B 39% | `data/skyline.json` |
| Pittsfield Building | **A** | `src/loop_towers.cpp` (its own model) | A 100% | A 60%, B 40% | `data/skyline.json` |
| Alumni Gymnasium, Loyola University | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 100% | `data/prominent.json` |
| Cudahy Memorial Library, Loyola University | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 100% | `data/prominent.json` |
| Cudahy Science Hall, Loyola University | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 61%, B 39% | `data/prominent.json` |
| Loyola Academy (Dumbach Hall), Loyola University | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 100% | `data/prominent.json` |
| Loyola Administration Building (Jesuit Residence) | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 100% | `data/prominent.json` |
| Mundelein College 'Skyscraper' | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 64%, B 36% | `data/prominent.json` |
| Mundelein College Library (the Wheeler house, Piper Hall) | **A** | `src/loyola.cpp` (a campus building, modelled) | A 100% | A 100% | `data/prominent.json` |
| Auditorium Building (Roosevelt College) | **A** | `src/mart.cpp` (its own model) | A 96%, B 4% | A 96%, B 4% | `data/grantpark.json` |
| Merchandise Mart | **A** | `src/mart.cpp` (its own model) | A 96%, B 4% | A 41%, B 59% | `data/prominent.json` |
| Palmolive Building | **A** | `src/michigan_towers.cpp` (its own model) | A 99%, B 1% | A 70%, B 30% | `data/skyline.json` |
| Tribune Tower | **A** | `src/michigan_towers.cpp` (its own model) | A 99%, B 1% | A 60%, B 40% | `data/skyline.json` |
| Great Lakes recruit camps | **A** | `src/navy_camps.cpp` (its own model) | A 98%, B 2% | A 100% | `data/prominent.json` |
| Oscar Mayer & Co. packing plant | **A** | `src/oscar_mayer.cpp` (its own model) | A 99%, B 1% | A 74%, B 26% | `data/demolished.json` |
| Pure Oil Building (built as Jewelers Building) | **A** | `src/river_towers.cpp` (its own model) | A 100% | A 67%, B 33% | `data/skyline.json` |
| Wrigley Building | **A** | `src/river_towers.cpp` (its own model) | A 100% | A 99%, B 1% | `data/skyline.json` |
| Pair-O-Chutes (Riverview Park) | **A** | `src/riverview.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Riverview Park | **A** | `src/riverview.cpp` (its own model) | A 100% | A 100% | `data/prominent.json` |
| Continental Companies Building (built as Straus Building) | **A** | `src/straus.cpp` (its own model) | A 98%, B 2% | A 49%, B 51% | `data/skyline.json` |
| Granada Theatre | **A** | `src/theatres.cpp` (its own model) | A 99%, B 1% | A 75%, B 25% | `data/demolished.json` |
| Uptown Theatre | **A** | `src/theatres.cpp` (its own model) | A 99%, B 1% | A 71%, B 29% | `data/prominent.json` |
| Aragon Ballroom | **A** | `src/uptown.cpp` (its own model) | A 99%, B 1% | A 53%, B 47% | `data/prominent.json` |
| Riviera Theatre | **A** | `src/uptown.cpp` (its own model) | A 99%, B 1% | A 70%, B 30% | `data/prominent.json` |
| Uptown National Bank Building (built as Sheridan Trust and Savings Bank) | **A** | `src/uptown.cpp` (its own model) | A 99%, B 1% | A 52%, B 48% | `data/prominent.json` |
| Cities Service oil tank, Briergate (northern) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/stations.json` |
| Cities Service oil tank, Briergate (southern) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/stations.json` |
| Evanston south standpipe | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/water_towers.json` |
| Fort Sheridan Water Tower | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/water_towers.json` |
| Highland Park Water Tower | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/water_towers.json` |
| Lockwood Oil tank, Kenosha (northern) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/stations.json` |
| Lockwood Oil tank, Kenosha (southern) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/stations.json` |
| Northfield water tower (Tower Road) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/water_towers.json` |
| Racine water works standpipe (Perry Avenue) | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 100% | `data/water_towers.json` |
| Town of Lake Water Tower and Municipal Building | **A** | `src/watertower.cpp` (a water tower) | A 100% | A 49%, B 51% | `data/prominent_wis.json` |
| Sheridan Plaza Hotel | **A** | `src/wilson.cpp` (its own model) | A 100% | A 61%, B 39% | `data/prominent.json` |
| Wilson Shops and Lower Wilson yard | **A** | `src/wilson.cpp` (its own model) | A 100% | A 78%, B 22% | `data/prominent.json` |
| Wrigley Field | **A** | `src/wrigley.cpp` (the ballpark) | A 99%, B 1% | A 26%, B 74% | `data/prominent.json` |
| Basilica of St. Josaphat | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent_wis.json` |
| Madonna della Strada Chapel, Loyola University | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | A 39%, B 61% | `data/prominent.json` |
| St. Ignatius Church | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent.json` |
| St. Ita's Church | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent.json` |
| St. Michael's Church (Old Town) | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent.json` |
| St. Peter's Catholic Church, Skokie (Niles Center) | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent.json` |
| St. Stanislaus Church | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent_wis.json` |
| St. Stephen Evangelical Lutheran Church | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent_wis.json` |
| St. Vincent de Paul Church | **A+B** | `src/church.cpp` (a church, modelled in full) | A 69%, B 31% | B 100% | `data/prominent.json` |
| Isabella Building | **B** | `src/dexter_isabella.cpp` (its own model) | B 100% | B 100% | `data/demolished.json` |
| Wirt Dexter Building | **B** | `src/dexter_isabella.cpp` (its own model) | B 100% | B 100% | `data/demolished.json` |
| Field Building | **B** | `src/field_onelasalle.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| One LaSalle Street Building | **B** | `src/field_onelasalle.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| American National Bank Building (built as Foreman State National Bank Building) | **B** | `src/foreman_bankers.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| Bankers Building | **B** | `src/foreman_bankers.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| Holy Name Cathedral | **B** | `src/holy_name.cpp` (its own model) | B 100% | B 100% | `data/prominent.json` |
| American Furniture Mart | **B** | `src/mather_furniture.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| Mather Tower (later Lincoln Tower) | **B** | `src/mather_furniture.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| McJunkin Building | **B** | `src/mcjunkin.cpp` (its own model) | B 100% | B 100% | `data/prominent.json` |
| Milwaukee City Hall | **B** | `src/milwaukee_towers1.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Wisconsin Telephone Company Building | **B** | `src/milwaukee_towers1.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Wisconsin Tower (Mariner Tower until 1939) | **B** | `src/milwaukee_towers1.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Church of the Gesu (Marquette University) | **B** | `src/milwaukee_towers2.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Hotel Schroeder | **B** | `src/milwaukee_towers2.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Milwaukee Gas Light Building (Wisconsin Gas Building since 1966) | **B** | `src/milwaukee_towers2.cpp` (its own model) | B 100% | B 100% | `data/prominent_wis.json` |
| Civic Opera Building (called Kemper Insurance Building from 1949) | **B** | `src/opera_morrison.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| Morrison Hotel (tower) | **B** | `src/opera_morrison.cpp` (its own model) | B 100% | B 100% | `data/skyline.json` |
| North Side Sewage Treatment Works - Pump and Blower House | **B** | `src/sewage_works.cpp` (its own model) | A 0%, B 100% | B 100% | `data/prominent.json` |
| G. D. Searle & Co. headquarters and laboratories | **B** | `src/skokie.cpp` (its own model) | B 100% | B 100% | `data/prominent.json` |
| Niles Township High School | **B** | `src/skokie.cpp` (its own model) | B 100% | A 7%, B 93% | `data/prominent.json` |

## Drawn from their records' tiers alone

| Landmark | Made by | Model | Its lines | Record's lines | File of the record |
|---|---|---|---|---|---|
| Abbott Laboratories North Chicago plant | **A** | from its record's tiers | A 90%, B 10% | A 90%, B 10% | `data/prominent_north.json` |
| Adler Planetarium and Astronomical Museum | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Alhambra Theatre and office building (built as the Uihlein Theater) | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Art Institute of Chicago (1893 building with Blackstone Hall, and Gunsaulus Hall over the Illinois Central tracks) | **A** | from its record's tiers | A 99%, B 1% | A 99%, B 1% | `data/grantpark.json` |
| Art Institute of Chicago - McKinlock Court galleries (1924) and Kenneth Sawyer Goodman Theatre (1925) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Bankers Building | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Boys' Technical High School (Boys' Trade and Technical High School) | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Brumder Building (Germania Building until 1918) | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Calvary Presbyterian Church | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Cathedral of St. John the Evangelist | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Chicago & North Western Lake Front Depot (clock tower) | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Chicago Natural History Museum (Field Museum) | **A** | from its record's tiers | A 96%, B 4% | A 96%, B 4% | `data/grantpark.json` |
| Chicago Public Library (Central Library) and G.A.R. Memorial Hall | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Clarence Buckingham Memorial Fountain | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Congress Drive bridge pylons (pair) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Cudahy Tower | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Davidson Theatre and Hotel | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Division Street gas holder (Peoples Gas) | **A** | from its record's tiers | A 99%, B 1% | A 99%, B 1% | `data/prominent.json` |
| Empire Building and Riverside Theater | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Gilbert Knapp School | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Grant Park Peristyle and terminal fountain (Michigan Avenue promenade, north end) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Grant Park band shell (1931, Hollywood Bowl type) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Hotel Randolph | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Hotel Wisconsin | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Mackie Building (Chamber of Commerce) | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Majestic Building | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Michigan Boulevard Building | **A** | from its record's tiers | A 92%, B 8% | A 92%, B 8% | `data/grantpark.json` |
| Montgomery Ward & Co. Tower Building (after removal of the pyramid top, 1947) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| Norman Flats ("The Norman") | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Palace Theatre | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Republican House (hotel) | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| Soldier Field (Municipal Grant Park Stadium) with the Chicago Park District Administration Building (1939) | **A** | from its record's tiers | A 100% | A 100% | `data/grantpark.json` |
| St. John's Evangelical Lutheran Church | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Trinity Evangelical Lutheran Church | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Warner Theatre and office building | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Wells Building | **A** | from its record's tiers | A 100% | A 100% | `data/skyline_mke.json` |
| Wisconsin Theatre (Saxe's) and Carpenter Building | **A** | from its record's tiers | A 100% | A 100% | `data/demolished_wis.json` |
| 624 South Michigan (the building adjoining the Blackstone) | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| Allen-Bradley Co. works (1950 state, before the 1962 clock tower) | **A+B** | from its record's tiers | A 27%, B 73% | A 27%, B 73% | `data/prominent_wis.json` |
| Blackstone Hotel | **A+B** | from its record's tiers | A 85%, B 15% | A 85%, B 15% | `data/grantpark.json` |
| Buckingham Building | **A+B** | from its record's tiers | A 54%, B 46% | A 54%, B 46% | `data/grantpark.json` |
| Congress Hotel (Auditorium Annex 1893, south additions 1902-07) | **A+B** | from its record's tiers | A 48%, B 52% | A 48%, B 52% | `data/grantpark.json` |
| Dearborn Station train shed | **A+B** | from its record's tiers | A 11%, B 89% | A 11%, B 89% | `data/demolished.json` |
| Gas holder, Public Service Co. of Northern Illinois (Oakton & McCormick) | **A+B** | from its record's tiers | A 45%, B 55% | A 45%, B 55% | `data/prominent.json` |
| International Harvester Building | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| John G. Shedd Aquarium | **A+B** | from its record's tiers | A 83%, B 17% | A 83%, B 17% | `data/grantpark.json` |
| Lake View Building | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| McCormick Building | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| Monroe Building | **A+B** | from its record's tiers | A 80%, B 20% | A 80%, B 20% | `data/grantpark.json` |
| Peoples Gas Building | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| Railway Exchange Building | **A+B** | from its record's tiers | A 89%, B 11% | A 89%, B 11% | `data/grantpark.json` |
| Shiloh House | **A+B** | from its record's tiers | A 14%, B 86% | A 14%, B 86% | `data/prominent_north.json` |
| Skokie Shops (Chicago Rapid Transit / CTA) | **A+B** | from its record's tiers | A 78%, B 22% | A 78%, B 22% | `data/prominent.json` |
| Standard Oil Company (Indiana) Building | **A+B** | from its record's tiers | A 54%, B 46% | A 54%, B 46% | `data/grantpark.json` |
| Stevens Hotel | **A+B** | from its record's tiers | A 29%, B 71% | A 29%, B 71% | `data/grantpark.json` |
| University Club of Chicago | **A+B** | from its record's tiers | A 77%, B 23% | A 77%, B 23% | `data/grantpark.json` |
| Waukegan Township High School | **A+B** | from its record's tiers | A 79%, B 21% | A 79%, B 21% | `data/prominent_north.json` |
| Willoughby Tower | **A+B** | from its record's tiers | A 61%, B 39% | A 61%, B 39% | `data/grantpark.json` |
| Zion-Benton Township High School | **A+B** | from its record's tiers | A 29%, B 71% | A 29%, B 71% | `data/prominent_north.json` |
| American Brass Co. (Anaconda) Kenosha works | **B** | from its record's tiers | A 5%, B 95% | A 5%, B 95% | `data/prominent_wis.json` |
| Atlantic Hotel (former Kaiserhof) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Cable Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Central Station (Illinois Central, 12th Street) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Chicago Coliseum | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Chicago Federal Building and Post Office (1905) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Chicago Mercantile Exchange Building (1927) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Chicago Stock Exchange Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Chicago and North Western Terminal (head house) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| City Hall Square Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Columbus Memorial Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Downey Veterans Administration Hospital (main group) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Edgewater Beach Apartments | **B** | from its record's tiers | A 1%, B 99% | A 1%, B 99% | `data/prominent.json` |
| Federal Building and U.S. Courthouse | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| First National Bank Building (1903) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| First Wisconsin National Bank Building | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Grand Central Station (head house, clock tower and train shed) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Great Lakes Naval Hospital, main building (Building 1H) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Great Lakes Naval Training Station Building 1 (Administration Building) and clock tower | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Great Lakes Naval Training Station power house and chimney | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/prominent_north.json` |
| Great Northern Office and Theatre Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Horlick Malted Milk Co. plant | **B** | from its record's tiers | A 2%, B 98% | A 2%, B 98% | `data/prominent_wis.json` |
| Hotel LaSalle | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Hotel Sherman (Sherman House, 1911 building and 1925 annex) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Hotel Waukegan | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| J. I. Case Co. main works | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/prominent_wis.json` |
| John Crerar Library | **B** | from its record's tiers | A 4%, B 96% | A 4%, B 96% | `data/demolished.json` |
| Karcher Hotel | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Kenosha County Courthouse | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| L. Teweles Seed Co. warehouse | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| LaSalle Street Station (1903 head house and platform sheds) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Lake Bluff Village Hall | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Lake County Courthouse (1878) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Milwaukee County Courthouse | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Milwaukee Road Elevator E (grain elevator) | **B** | from its record's tiers | A 1%, B 99% | A 1%, B 99% | `data/prominent_wis.json` |
| Milwaukee Road Union Depot (Everett Street depot) and clock tower | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Moody Bible Institute - Crowell Hall (Administration Building) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent.json` |
| New Lawrence Hotel | **B** | from its record's tiers | B 100% | B 100% | `data/prominent.json` |
| Pabst Brewery | **B** | from its record's tiers | A 2%, B 98% | A 2%, B 98% | `data/prominent_wis.json` |
| Pabst Building (as cut down in the late 1940s) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Peter Hand Brewery (Meister Brau) | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/demolished.json` |
| Public Service Building (TMER&L / Wisconsin Electric Power Co.) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Pullman Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Racine County Courthouse | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Reid, Murdoch & Co. Building | **B** | from its record's tiers | B 100% | B 100% | `data/prominent.json` |
| Republic Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Roanoke Building and Tower | **B** | from its record's tiers | A 1%, B 99% | A 1%, B 99% | `data/skyline.json` |
| S.C. Johnson Administration Building | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| S.C. Johnson Research Tower (structure complete, opened November 1950) | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_wis.json` |
| Schiller Building / Garrick Theater | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Sheraton Hotel (built as Medinah Athletic Club; Hotel Continental 1944-47) | **B** | from its record's tiers | B 100% | B 100% | `data/skyline.json` |
| Simmons Co. plant | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/prominent_wis.json` |
| Steuben Club Building (188 West Randolph) | **B** | from its record's tiers | B 100% | B 100% | `data/skyline.json` |
| The Fair (department store) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| The Moody Memorial Church | **B** | from its record's tiers | B 100% | B 100% | `data/prominent.json` |
| Tribune Building (1902; 7 South Dearborn) | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Unity Building | **B** | from its record's tiers | B 100% | B 100% | `data/demolished.json` |
| Waukegan Building | **B** | from its record's tiers | B 100% | B 100% | `data/prominent_north.json` |
| Waukegan Generating Station (Public Service Co. of Northern Illinois) | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/prominent_north.json` |
| Zion Hotel (Elijah Hospice) | **B** | from its record's tiers | A 3%, B 97% | A 3%, B 97% | `data/prominent_north.json` |
