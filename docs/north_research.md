# North of Harmswoods: building-age sources and the Skokie Valley Route to the state line (as of June 1950)

Research date 2026-12-14. Confidence tags: **certain** (primary document or live service checked today), **probable** (one good secondary source, or inference from two), **unsure** (inference / single weak source).
All service URLs below were queried today from a script with no account or key unless marked "not tested".

---

## PART A - year-built data outside Cook County

### Summary table

| Area | Year built available? | Best source | Join / location | Max records |
|---|---|---|---|---|
| Lake County IL | YES, residential only (about 90 % of RES parcels; almost none for commercial, industrial, exempt) | `maps.lakecountyil.gov .../GISMapping/WABParcels/MapServer/12` | polygon + `INSIDE_X`/`INSIDE_Y` (lon/lat) in the same layer | 1000, pagination supported |
| Kenosha County WI | YES, all building types, per building | table `SpecialAppData/PortalData/MapServer/3` | join `ParcelNumber` to parcel polygons `SpecialAppData/Parcels/FeatureServer/0` (`ParcelNum`) | 2000 |
| Racine County WI | NO at county level (field `RESYRBLT` exists but is NULL in all 84,789 rows) | City of Racine only: table `gis.cityofracine.org .../CDV/NSED1/MapServer/6` (`YearBlt`) | no geometry; join by parcel id / address (join not tested) | 2000 |
| City of Milwaukee | YES (`YR_BUILT`, 149,844 of 159,950 parcels) | `milwaukeemaps.milwaukee.gov .../property/parcels_mprop/MapServer/2`, or MPROP CSV / CKAN datastore | polygon in the REST layer | REST layer 200,000 |
| Milwaukee County suburbs (Oak Creek, South Milwaukee, Cudahy, St Francis) | NOT FOUND | county parcel layers have no year field | - | - |
| Wisconsin Statewide Parcel Map (V12, 2026) | NO year-built attribute | - | - | - |

### A1. Lake County, Illinois - certain

- Layer: `https://maps.lakecountyil.gov/arcgis/rest/services/GISMapping/WABParcels/MapServer/12` ("Tax Parcel Information", polygons, 215 fields, native SR 3857, formats JSON / geoJSON / PBF, `maxRecordCount` 1000, pagination with `resultOffset` works when `orderByFields=OBJECTID` is given).
- Year fields: `improve_year_built` (integer), `improve_eff_year_built` (effective year after remodelling; ignore it for 1950 filtering). Other useful fields: `PIN`, `situs_addr_line_1`, `situs_addr_city`, `class_desc_pardat` (RES/COM/IND/EX/FA/FB), `stories` (text, e.g. "2 STORY"), `bldg_sq_ft`, `multi_bldg` (Y/N), `housetypecode`, `const_type`.
- Location fields: polygon geometry, and `INSIDE_X` (longitude), `INSIDE_Y` (latitude) = a point inside the parcel, WGS84.
- Tested example (returns JSON):
  `https://maps.lakecountyil.gov/arcgis/rest/services/GISMapping/WABParcels/MapServer/12/query?where=improve_year_built%3E0&geometry=-87.86,42.20,-87.85,42.205&geometryType=esriGeometryEnvelope&inSR=4326&spatialRel=esriSpatialRelIntersects&outFields=PIN,situs_addr_line_1,situs_addr_city,improve_year_built,improve_eff_year_built,class_desc_pardat,stories,bldg_sq_ft,multi_bldg,INSIDE_X,INSIDE_Y&returnGeometry=false&resultRecordCount=3&f=json`
  First record: `{'PIN': '1617201009', 'situs_addr_line_1': '1900 MILLBURNE RD', 'situs_addr_city': 'LAKE FOREST', 'improve_year_built': 1980, 'improve_eff_year_built': 1992, 'class_desc_pardat': 'RES-Residential', 'stories': '2 STORY', 'bldg_sq_ft': None, 'multi_bldg': 'N', 'INSIDE_X': -87.85228041, 'INSIDE_Y': 42.20534589}`
- Coverage measured today in the corridor box lon -87.90..-87.80, lat 42.15..42.50: 79,123 parcels; 15,879 have `improve_year_built` between 1 and 1950. By class (parcels / with a year): RES 68,131 / 61,707; COM 4,670 / 118; IND 1,034 / 3; EX (exempt: schools, churches, government, Great Lakes) 4,504 / 130; Farm A 94 / 80. **So factories, shops, churches and public buildings have no year here** and need the alternative below (1946 air photo).
- Same fields also in yearly snapshots: `.../GISMapping/WABHistoricParcels/MapServer/0` (2024), `/1` (2023), `/2` (2025).
- The open-data hub layer (`https://services3.arcgis.com/HESxeTbDliKKvec2/arcgis/rest/services/OpenData_ParcelPolygons/FeatureServer`, max 2000) has only PIN, address, taxpayer and `INSIDE_X/Y`: no year built. The county "Buildings" layer (`GISMapping/WABLandmarks/MapServer/0`) has no year either.
- Licence: no licence or copyright text in the service metadata. The hub is `https://data-lakecountyil.opendata.arcgis.com/`; I did not find or read a terms page, so treat it as "public county data, attribution to Lake County, Illinois GIS; terms not verified" (unsure).

### A2. Kenosha County, Wisconsin - certain

- Building table: `https://mapping.kenoshacountywi.gov/server/rest/services/SpecialAppData/PortalData/MapServer/3` ("PortalBuildingData", a table without geometry, 112,075 rows, max 2000 per request). Fields: `ParcelNumber`, `BuildingNumber`, `YearBuilt`, `BuildingStyle` (e.g. "Two Story Old Style", "Commercial Building", "Det Garage - Frame", "Barn"), `NumberOfStories`, `TotalArea`, `ExteriorWall`, `AssessmentYear`. 104,252 rows have a year; 26,066 are 1950 or earlier. Garages and sheds are separate rows, so take the minimum year or filter on `BuildingStyle`.
- Parcel polygons: `https://mapping.kenoshacountywi.gov/server/rest/services/SpecialAppData/Parcels/FeatureServer/0` (key `ParcelNum`, same format `05-123-06-228-005`; supports `returnCentroid=true`, `outSR=4326`, max 2000).
- Tested: `https://mapping.kenoshacountywi.gov/server/rest/services/SpecialAppData/PortalData/MapServer/3/query?where=1%3D1&outFields=*&resultRecordCount=2&f=json`
  First record: `{'ParcelNumber': '05-123-06-207-010', 'AssessmentYear': 2015, 'BuildingNumber': 1, 'YearBuilt': 1900, 'BuildingStyle': 'Det Garage - Frame', 'TotalArea': 400, ...}`
  Parcels by box: `https://mapping.kenoshacountywi.gov/server/rest/services/SpecialAppData/Parcels/FeatureServer/0/query?where=1%3D1&geometry=-87.835,42.58,-87.833,42.582&geometryType=esriGeometryEnvelope&inSR=4326&spatialRel=esriSpatialRelIntersects&outFields=ParcelNum,PropHouseNumber,PropStreetname&returnGeometry=false&returnCentroid=true&outSR=4326&f=json`
  First record: `{"ParcelNum":"05-123-06-228-005","PropHouseNumber":"2023","PropStreetname":"60TH"}, centroid x -87.83445, y 42.58043`
- Caveat (probable): only 7,902 rows have parcel numbers beginning `01-` or `12-` and most City of Kenosha records I saw begin `05-`, so city coverage looks present, but I did not measure coverage per municipality.
- Other Kenosha layers: `Interactive_Mapping/Buildings/MapServer/0` has footprints with `Year_`, but that is the year of the air survey that captured the outline (1981..2026), not the construction year. `SpecialAppData/Parcel_Sales` has `YearBuilt` for only 2,936 recently sold parcels.
- Portal: `https://dataportal.kenoshacounty.org/` (DCAT feed `https://dataportal.kenoshacounty.org/api/feed/dcat-us/1.1.json`). No licence text in the service metadata (terms not verified).

### A3. Racine County, Wisconsin - certain that the county has none

- County parcels: `https://arcgis.racinecounty.com/arcgis/rest/services/DataPortal/Parcels_NAD83_2011_STATEPLANE/FeatureServer/0` (84,789 parcels, max 1000, credit "Racine County, ProWest"). It has `RESYRBLT`, `FLOORCOUNT`, `BLDGAREA`, but `RESYRBLT IS NOT NULL` returns 0 rows; the same is true of the other county services carrying that field. **No year-built data at county level.**
- City of Racine only: `https://gis.cityofracine.org/arcgis/rest/services/CDV/NSED1/MapServer/6` (table "Assessor_ParcelInfo", 26,803 rows, 24,827 with `YearBlt` > 0, also `EffYearBlt`, `ExtType`, `LandUseDisplay`, `StreetNumber`, `StreetName`, `ParcelID`; max 2000; no geometry).
  Tested: `.../CDV/NSED1/MapServer/6/query?where=YearBlt%3E0&outFields=*&resultRecordCount=1&f=json` gives `{'ParcelID': '00007001', 'StreetNumber': '522', 'StreetName': 'Sixth St', 'YearBlt': 1927, 'EffYearBlt': 1990, 'ExtType': 'Brick, Solid', 'LandUseDisplay': 'New auto/boat/equip dealership', ...}`. The join from `ParcelID` to parcel polygons (`.../GeneralServices/ParcelsAPI/MapServer/0`, field `PARCELID`) was not tested; an address join is the fallback. This service sits in a folder that looks like an internal application, so it may disappear (unsure). Covers all classes including commercial.
- The city also serves Sanborn fire-insurance mosaics as ImageServers (`https://gis.cityofracine.org/arcgis/rest/services/Sanborn/Sanborn_1933/ImageServer`, also 1887, 1894, 1908), not tested, useful for the 1950 built-up area in the city.
- Outside the city (Mount Pleasant, Caledonia, Sturtevant): nothing found.

### A4. City of Milwaukee (MPROP) - certain

- REST: `https://milwaukeemaps.milwaukee.gov/arcgis/rest/services/property/parcels_mprop/MapServer/2` ("Parcels - MPROP_full", polygons, `maxRecordCount` 200000). Fields `YR_BUILT` (integer, 0 = none), `BLDG_TYPE`, `NR_STORIES`, `BLDG_AREA`, `LAND_USE`, `LAND_USE_GP`, `TAXKEY`, address parts.
- Tested: `https://milwaukeemaps.milwaukee.gov/arcgis/rest/services/property/parcels_mprop/MapServer/2/query?where=YR_BUILT%3E0&geometry=-87.915,43.005,-87.91,43.01&geometryType=esriGeometryEnvelope&inSR=4326&spatialRel=esriSpatialRelIntersects&outFields=TAXKEY,HOUSE_NR_LO,SDIR,STREET,STTYPE,YR_BUILT,BLDG_TYPE,NR_STORIES,LAND_USE_GP&returnGeometry=false&resultRecordCount=2&f=json`
  First record: `{"TAXKEY":"4670101110","HOUSE_NR_LO":2018,"SDIR":"S","STREET":"1ST","STTYPE":"ST","YR_BUILT":1928,"BLDG_TYPE":"C402","NR_STORIES":"5","LAND_USE_GP":7}` (use `returnGeometry=true&outSR=4326` for the polygon).
- Bulk CSV: `https://data.milwaukee.gov/dataset/562ab824-48a5-42cd-b714-87e205e489ba/resource/0a2c7f31-cd15-4151-8222-09dd57d5f16d/download/mprop.csv`; CKAN datastore API `https://data.milwaukee.gov/api/3/action/datastore_search?resource_id=0a2c7f31-cd15-4151-8222-09dd57d5f16d&limit=1` (159,950 rows; all values are strings; no coordinates in the CSV, join `TAXKEY` to the parcel shapefile `https://data.milwaukee.gov/dataset/3e238aee-5a21-4e2f-8ae7-803440c5d88a/resource/83503103-1049-4bc6-851f-2597d9cf580e/download/parcelpolygontax.zip`). Documentation PDF: `https://data.milwaukee.gov/dataset/562ab824-48a5-42cd-b714-87e205e489ba/resource/3d94613b-a1df-4ed1-86d9-d9205925e2ab/download/mprop_fall_2024.pdf`.
- Licence: Creative Commons Attribution (as stated by the CKAN package metadata).
- Milwaukee County outside the city: `https://lio.milwaukeecountywi.gov/arcgis/rest/services/PropertyInfo/Parcels_EagleView/MapServer/0` and `.../Parcels_w_Officials/MapServer/0` (max 2000) have owner, value, zoning, `DWELLING_CNT`, but no year built. Not found for the suburbs the line crosses.

### A5. Wisconsin Statewide Parcel Map - certain: no year built

- `https://services3.arcgis.com/n6uYoouQZW75n5WI/ArcGIS/rest/services/Wisconsin_Statewide_Parcels_DB/FeatureServer/0` (layer "V1200_WisconsinParcels_2026", i.e. V12; max 2000). Fields are ownership, address, `CNTASSDVALUE`, `LNDVALUE`, `IMPVALUE`, `PROPCLASS`, acres, `LONGITUDE`, `LATITUDE`. No year-built field (the V9 to V11 schema is the same in this respect, probable). `IMPVALUE > 0` at least says a parcel is built on today.

### A6. Alternatives where year built is missing (commercial / industrial Lake County; Racine County; Milwaukee suburbs)

1. **Georeferenced historical air-photo mosaics, Illinois State Geological Survey - certain, and the best find.** ArcGIS ImageServers, queryable by bounding box with `exportImage`, no account:
   - `https://data.isgs.illinois.edu/arcgis/rest/services/Imagery/IL_Lake_1946/ImageServer` (0.61 m pixels, 1 band, covers the east half of Lake County including the whole route)
   - `.../Imagery/IL_Lake_1939/ImageServer` (0.68 m), `.../Imagery/IL_Lake_1961/ImageServer` (0.30 m), `.../Imagery/IL_Cook_1938_39/ImageServer` (0.67 m), later years also exist (1974, 1980-81, 1993...).
   - Limits: max image 15000 x 4100 pixels per request; capabilities Image, Metadata, Catalog, Download.
   - Tested: `https://data.isgs.illinois.edu/arcgis/rest/services/Imagery/IL_Lake_1946/ImageServer/exportImage?bbox=-87.8475,42.3585,-87.8445,42.3610&bboxSR=4326&imageSR=3857&size=800,900&format=jpgpng&f=image` returns a JPEG of Washington Street / Edison Court in Waukegan in which the double track, the station buildings south of the street and every house roof are plainly visible. 1946 and 1961 bracket 1950: a footprint that is roofed in 1946 existed in 1950; one absent in 1961 did not. A script can sample the 1946 image under each OSM footprint (roof brightness / texture against the 1946 ground) to keep or drop non-residential buildings.
   - Licence: no text in the service metadata; ISGS Illinois Historical Aerial Photography (ILHAP) material is from USDA photography, public domain in origin; terms not verified (probable).
2. **USGS historical topographic maps (georeferenced GeoTIFF, public domain) - certain.** Direct files under `https://prd-tnm.s3.amazonaws.com/StagedProducts/Maps/HistoricalTopo/GeoTIFF/IL/` (listing works: `https://prd-tnm.s3.amazonaws.com/?list-type=2&prefix=StagedProducts/Maps/HistoricalTopo/GeoTIFF/IL/IL_Highland%20Park`). Relevant 1:24,000 sheets found: `IL_Park Ridge_308430_1953`, `IL_Highland Park_307815_1951` and `_307816_1953` (covers Northbrook to Lake Forest), `IL_Libertyville_..._1960`, `IL_Waukegan_..._1960`, `IL_Zion_..._1960`, `IL_Wadsworth_..._1960`, `WI_Kenosha_..._1958`, `WI_Racine South_..._1958`; 1928/1929 editions of Highland Park and Park Ridge too. The 1951/1953 sheets show individual buildings outside the pink "urban" tint. The TNM product API (`https://tnmaccess.nationalmap.gov/api/v1/products?datasets=Historical%20Topographic%20Maps&bbox=...`) timed out today; the S3 listing is the reliable route. Viewer: `https://ngmdb.usgs.gov/topoview/`.
3. Wisconsin historical air photos: WHAIFinder (`https://maps.sco.wisc.edu/WHAIFinder/`, 1937-41 county photography) - not tested; as far as I know these are individual scanned frames with approximate footprints, not a mosaic service (unsure). No Kenosha / Racine / Milwaukee county historical ortho service was found on their ArcGIS servers (Milwaukee County serves only "Latest_Ortho"; Racine city's oldest is 1999).
4. 1950 census: tract and block statistics give counts of dwelling units by year built in bands, not per building; not useful for placing individual buildings. Not pursued.

---

## PART B - the Skokie Valley Route, Dempster Street to the state line, June 1950

### B0. Key sources

- **Public timetable G-54, June 5, 1949, "Reprinted May, 1950"** (scan, Illinois Railway Museum): `http://irm-cta.org/NSL/TT/NSL%20Timetable%201949-06-05%20(2).pdf`. This is the timetable in force in June 1950. Certain.
- Station order and mileages from CERA Bulletin 107 track diagrams as transcribed at `https://www.chicagorailfan.com/ttcnsm2.html` (Skokie Valley), `ttcnsm3.html` (Milwaukee Division), `ttcnsm4.html` (Mundelein branch), `ttcnsm1.html` (Shore Line).
- North Shore Line company construction photographs 1924-27 with captions (IRM Strahorn Library): index `http://irm-cta.org/Pictures/NSL/NSL.html`; Skokie Valley parts 2a/2b (Lake Bluff to North Chicago), 7a/7b/7c (stations Harmswoods to Sheridan Elms), 8a/8b/8c (substations).
- CERA Bulletin 23 (1941, Electroliners): `https://www.cera-chicago.org/Resources/Documents/Bulletin%2023.pdf`.
- Wikipedia "Chicago North Shore and Milwaukee Railroad" (cites ICC Reports vol. 290 and CERA 107): `https://en.wikipedia.org/wiki/Chicago_North_Shore_and_Milwaukee_Railroad`; "Arthur U. Gerber"; "Skokie Valley Trail".
- OpenStreetMap (ODbL) abandoned-railway and bike-path ways, fetched today through the Overpass mirror `https://maps.mail.ru/osm/tools/overpass/api/interpreter` (overpass-api.de was unreachable through the proxy; this mirror worked). All coordinates below are computed from those ways: the intersection of the named street with the right-of-way centre line. Accuracy of a crossing point about 10 m; the station building is then within about 50 m of it unless noted.
- Could not be read: `northshoreline.com/stations.html` (server down, 503; web.archive.org blocked by the proxy); the chicagorailfan "Interurban Trail Photos" pages (`trns0..5.html`, now 404; only search-engine snippets); the Wikipedia article "Skokie Valley Route" does not exist (404); Wikipedia API rate-limited.

### B1. The route in one paragraph (certain unless noted)

North of Dempster the double track runs NNW in a straight line on the **east side of the Chicago & North Western's Skokie branch freight track**, sharing the strip with the Public Service Company (today ComEd) steel transmission towers, past Glenview, Northfield and Northbrook. Just south of Lake-Cook Road the C&NW "New Line" (today's Union Pacific Milwaukee Subdivision, freight) comes in from the west and the North Shore then runs along **its east side** through Highland Park's west edge, Highwood's west edge and west Lake Forest, with the Skokie Highway (US 41) close by. At Skokie Junction (tower KO, near Laurel Avenue, Lake Forest) it crosses on the level the C&NW connection that runs from the New Line north-east to Lake Bluff. At South Upton Junction (about 42.2729, -87.8650) the main line leaves the C&NW New Line and curves north-east to join the Libertyville-Mundelein branch at Green Bay Junction, runs east on the branch alignment under the Green Bay Road bridge into Lake Bluff, and then curves north onto the "West Line", on the **west side of the C&NW lake-shore main line (today UP Kenosha Subdivision / Metra UP-North)**, past Great Lakes to North Chicago Junction, where it passes to the east side of the C&NW (through a cut and under the C&NW, probable) and meets the Shore Line Route. From North Chicago Junction the Milwaukee Division runs due north on private right-of-way about 1.3 km west of the C&NW, through the west side of North Chicago and Waukegan (Edison Court at Washington Street), Zion and Winthrop Harbor to the state line at Russell Road.
Mundelein trains leave the main line at South Upton Junction by a connection that continues north beside the C&NW to the Libertyville branch at Rockland Road and turn west (stops Knollwood, Rondout, Thornbury Village, Libertyville...).

Length from Old Orchard Road to the state line along the OSM centre line: 51.3 km. From Harms/Golf Road add about 0.9 km.

### B2. Stations and stops, south to north

Miles are "approximate from Chicago" from the chicagorailfan/CERA 107 list. "Km" is chainage along my OSM centre line measured from Old Orchard Road (42.0626, -87.7596).
Timetable G-54 (June 1949, reprinted May 1950) shows, for the Skokie Valley local stations, municipal headings exactly as: "West Evanston - Harmswoods; Glenview - Glenayre; West Winnetka - Northfield; West Glencoe - Northbrook; West Highland Park - Woodridge, Briergate, Highmoor; West Lake Forest - Sheridan Elms, Deerpath". Certain.

All nine local stations Harmswoods to Deerpath (but see Deerpath) were built in spring 1926 to one pattern by the company's architect Arthur U. Gerber: a small "Insull Spanish" building, frame on a concrete-block foundation, stucco walls, red terra-cotta tile roof, on the **east (northbound) side**, with a separate open waiting shelter on the southbound platform, low platforms (timber, later some concrete) and a walkway across the tracks. Sources: IRM captions 7a-7c (construction sequence: block foundation, wood framing, tar paper, wire lath, stucco, tile roof; "SB shelter"; "crosswalk"); thetrolleydodger caption "one of nine such stations on the Skokie Valley Route, all built in 1926. Briergate is the sole survivor" (`https://thetrolleydodger.com/tag/skokie-valley-route/`); Wikipedia "Arthur U. Gerber". Certain for the design and the 1926 date; **probable** for "east side at every one" (the captions say "View NE ... station" at most of them, taken from the tracks). Whether every building was still staffed or even standing in 1950 was not found; all nine names are in the 1950 timetable, so all were open as stops (certain).

| # | Name (timetable) | Mile | Km | Lat, Lon (crossing point) | Cross street | Facility in 1950 | Trains stopping, June 1950 |
|---|---|---|---|---|---|---|---|
| - | Dempster Street, Skokie | 13.6 | - | built part | Dempster St | Gerber brick station 1925 (survives, moved 130-150 ft east in 2002) | all Skokie Valley limiteds and Mundelein trains; **Electroliners do not stop** |
| 1 | Harmswoods | 14.5 | -0.9 | built part (about 42.0552, -87.7572) | Golf Road (then Simpson St) | Insull Spanish station, east side, north of the road ("View NE ... Harmswood station", "Located at Simpson St, now Golf Rd") | Mundelein trains only |
| 2 | Glenayre | 15.5 | 0.74 | 42.06870, -87.76146 | Glenview Road | Insull Spanish station, east side; C&NW gate house and gates at the crossing | Mundelein trains only |
| 3 | Northfield (Wau-Bun until about 1929) | 17.9 | 4.47 | 42.10147, -87.77135 | Willow Road | Insull Spanish station, east side, north of Willow Rd (probable); freight siding east of the station; crossing gate house | Mundelein trains only |
| 4 | Northbrook | 20.8 | 8.95 | 42.13794, -87.79434 | Dundee Road, IL 68 (then Glencoe Rd) | Insull Spanish station on the north side of Dundee Rd, east of the tracks; gate tower at the crossing; southbound shelter | Mundelein trains only |
| 5 | Woodridge | 22.5 | 11.67 | 42.15986, -87.80853 | Clavey Road, Highland Park | Insull Spanish station, east side | Mundelein trains only |
| 6 | Briergate | 24.1 | 14.13 | 42.17975, -87.82113 | Deerfield Road, Highland Park / Deerfield | Insull Spanish station north of Deerfield Rd; gate tower; **building survives** (on Old Deerfield Road, used by a heating contractor; exact address not verified) | Mundelein trains only |
| 7 | Highmoor | 26.1 | 16.60 | 42.19980, -87.83424 | Half Day Road, IL 22 | Insull Spanish station north of Half Day Rd; line is on a fill here and crosses Half Day Rd on a bridge, so the station is up on the embankment (probable) | Mundelein trains only |
| 8 | Sheridan Elms | 27.0 | 18.87 | 42.21805, -87.84631 | Old Elm Road, Lake Forest | Insull Spanish station south of Old Elm Rd, east side ("View SE from Old Elm Rd showing Sheridan Elms station") | Mundelein trains only |
| 9 | Deerpath | 29.1 | 22.3 | about 42.2465, -87.8617 | just south of Deerpath (road), west Lake Forest | station "just south of Deerpath Avenue" (reader comment by the Trolley Dodger editor); building type not found - **no construction photos of it in the 1926 set, so it may be a later, simpler stop (unsure)** | Mundelein trains only |
| - | Skokie Junction, tower KO | 30.0 | 23.69 | 42.25889, -87.86165 | (Laurel Avenue) | interlocking tower; level crossing of the C&NW Lake Bluff connection | no stop |
| - | South Upton Junction | 31.1 | 25.3 | 42.2729, -87.8650 | - | junction switches, remote from South Upton Tower | no stop |
| - | Green Bay Junction | 31.6 | 26.3 | 42.2794, -87.8584 | west of Green Bay Road | junction with the Mundelein branch, remote from South Upton Tower | no stop |
| 10 | Lake Bluff, "Scranton Avenue" | 32.2 | 27.3 | about 42.2793, -87.8467 | Scranton Avenue at the C&NW, Lake Bluff | timetable name "Lake Bluff - Scranton Avenue"; platforms on the West Line where it curves north; building not found (unsure) | some limiteds: northbound 403 (Sun) 6:52, 417 (Sat) 1:52, 419 (Sat) 2:58, 425 6:03, 427 6:59, 429 7:55, 431, 433, 435, 437; southbound 402, 404 and others; Mundelein-branch shuttle connections ("Connection at Scranton Ave., Lake Bluff") |
| - | Blodgett (Avenue) | 32.4 | 27.8 | 42.2832, -87.8473 | Blodgett Ave | not a timetable stop | - |
| 11 | Great Lakes, "Downey's (West)" | 34.0 | 30.53 | 42.30767, -87.84701 | Buckley Road, IL 137 (Downey's Crossing) | stop on the West Line at the west edge of Great Lakes Naval Training Station; facility not found (probably platforms and a shelter, unsure) | nearly all limiteds (e.g. 401 6:26, 403, 405, 409, 411, 413, 415, 417, 419, 421, 423, 425...); not Electroliners |
| - | Pettibone | 34.1 | 30.7 | about 42.309, -87.847 | - | freight yard and locomotive shop beside the line just north of Buckley Rd | - |
| 12 | North Chicago Junction | 34.7 | 31.5 | 42.3163, -87.8447 | south of 22nd Street (now Martin Luther King Jr Drive), North Chicago | junction of the Skokie Valley and Shore Line routes; platforms; interlocking; building not found | all limiteds; **Electroliners 801 (9:00 am); 803 only Sat/Sun; 805 not Sat; 809 not Sun; 807 no stop** |
| 13 | North Chicago, "10th Street" | - | 34.38 | 42.34134, -87.84648 | 10th Street | local stop; one southbound Mundelein-route train (210) starts here at 5:06 pm; the route map in the timetable marks "North Chicago (10th Street)" | local/suburban only |
| 14 | Waukegan, Edison Court | 37.8 | 36.43 | 42.35965, -87.84618 | Washington Street at Edison Court, Waukegan (a mile west of downtown) | the main Waukegan station for Milwaukee trains; the 1946 air photo shows station buildings on both sides of the track immediately **south** of Washington St; described as an old wooden station (single source); a Merchandise Despatch (freight) station also stood here; state historical marker since 2000 | all limiteds; **Electroliners 801, 803 (Sat/Sun), 805 (not Sat), 809 (not Sun)** |
| 15 | Glen Flora | 39.1 | 38.42 | 42.37750, -87.84593 | Glen Flora Avenue, Waukegan | local stop; not in the June 1949 / May 1950 public timetable | none shown (probably closed or unadvertised, unsure) |
| 16 | Beach | 42.2 | 43.27 | 42.42098, -87.84570 | Beach Road | local stop; not in the 1950 public timetable | none shown (unsure) |
| 17 | Zion | 43.9 | 46.6 | about 42.4510, -87.8453 | north of Salem Boulevard (the line crossed Salem Blvd on a bridge; "the station was located north of the bridge") | large brick depot with a tower at the north end of long high-level platforms, three stub tracks (Railfan & Railroad, "25 Years Gone"); built large at the insistence of the Zion church authorities; demolished a few years after 1963 | all limiteds (e.g. 401 6:42, 405 8:12, 409 10:12); **no Electroliner stops** |
| 18 | Winthrop Harbor | 46.1 | 49.71 | 42.47887, -87.84510 | 9th Street | local stop; a brick substation of 1924 stood at Winthrop Harbor (exact spot not found); not in the 1950 public timetable | none shown (unsure) |
| 19 | State Line | 47.2 | 51.25 | 42.4927, -87.8450 | Russell Road | flag stop at most | none shown |

Notes on the table:
- Electroliner stops (northbound 801, 803, 805, 807, 809; G-54 page 1-2, certain): Roosevelt Road and all Loop "L" stations, Belmont, Wilson, Howard, then **North Chicago Junction and Edison Court on four of the five trips (with the day restrictions above), Kenosha, Racine, and the Milwaukee street stops**. Train 807 (4:56 pm) runs Howard to Kenosha non-stop. No Electroliner stops at Dempster, Lake Bluff, Downey's or Zion. Southbound 800 stops at North Chicago Junction Sundays only (8:59).
- Running times for the simulation (standard limited 401): Howard 5:58, Dempster 6:05, Downey's 6:26, North Chicago Jct 6:30, Edison Court 6:36, Zion 6:42, Kenosha 6:51. Dempster to Downey's is 20.4 miles in 21 minutes start to stop: 58 mph average. Electroliner 801: Howard 8:29, North Chicago Jct 9:00 (25.9 miles in 31 minutes).
- Mundelein trains (700 series; G-54 page 9): e.g. 701 Dempster 6:48, Harmswoods 6:50, Glenayre 6:52, Northfield 6:55, Northbrook 6:58, Woodridge 7:00, Briergate 7:02, Highmoor 7:04, Sheridan Elms 7:06, Deerpath 7:09, Knollwood 7:14, Rondout 7:16, Thornbury Village 7:18, Libertyville 7:19..., Mundelein 7:26. About hourly, more in rush hours. These are the only trains calling at stations 1 to 9.
- Zion local stops listed by northshoreline.com (via a search snippet only): "Beach Station, Zion (Salem Rd), 33rd Street, 29th Street, 27th Street, Zion, 21st Street, 18th Street, Winthrop Harbor, 13th Street, Winthrop Harbor (main station)". Unsure which existed in 1950; none is in the public timetable.
- The Zion coordinate: the mileage list puts Zion 1.7 miles beyond Beach, which falls nearer 27th Street (42.4462); the trail-photo caption says north of the Salem Boulevard bridge (42.4504). I give the latter; check on the 1946 air photo (`IL_Lake_1946`, bbox around -87.8470,42.4440,-87.8435,42.4530).

### B3. Track, overhead, speed, signals

- **Double track throughout**, on private right-of-way, Dempster to the state line and on to Milwaukee (ICC Reports 290, via Wikipedia; chicagorailfan). Certain. Rail 100 lb; curves were re-lined in 1940-41 "for 90 mph" (CERA Bulletin 23). Certain.
- **Overhead, Skokie Valley Route (Crawford Avenue to North Chicago Junction): compound catenary** - "primary and secondary messengers and 4/0 grooved trolley" (CERA 23, describing the Winnetka overhead as "similar to that used on the Skokie Valley"). Supports are steel catenary bridges spanning both tracks; much of the way the same strip carries the Public Service Company's steel high-tension towers (IRM captions repeatedly: "catenary bridges", "catenary towers", "high tension tower", "primary messenger"). Structures are numbered downward going north: 292 at Golf Road, 272 at Lake Avenue, 257 at Willow Road, 236 at Sunset Ridge Road, 210 at Clavey Road, 195 at Deerfield Road, 185 at Park Avenue, 166 at Old Mill Road, 161 at Old Elm Road, with suffixes -1, -2. From my chainages one number is about 150 m (500 ft), so with the suffixes the catenary bridges stand roughly every 75 m (250 ft) - **inferred, unsure**. Section breaks with switches are on the bridge at each substation.
- **Overhead, Milwaukee Division:** "a combination of overhead catenary and overhead trolley wire, with the transition made on the north end of Waukegan" (Wikipedia, citing CERA). So catenary from North Chicago Junction through Edison Court to north Waukegan, then simple trolley wire on poles (bracket arms or span wire, not found which) to Zion, the state line and Kenosha. Probable.
- Libertyville branch: trolley wire, with catenary on the connections between Lake Bluff and South Upton (Wikipedia). Probable.
- Voltage: nominal 650 V DC (CERA 23, via search snippet; other sources say 600 V). Probable.
- **Speed:** timetable speed limit not found. Sources: Electroliners ran "as fast as 90 mph between Dempster Street and North Chicago Junction" (Wikipedia); CERA 23 (1941): balancing speed about 76 mph with full load without field shunting, schedule speeds of 70-75 mph in open country; standard steel cars somewhat slower. For the simulator: 80 mph cruising, up to 85-90 on the long tangents between Dempster and Deerpath, is defensible (probable).
- **Signals:** automatic block signals, single direction with the current of traffic (right-hand running), Dempster to North Chicago Junction and on to Kenosha; manual block Kenosha to Ryan Road (chicagorailfan; Wikipedia citing CERA). Certain. Signal aspect type (colour light is likely for a 1926 installation) was **not found**.
- **Interlockings** (chicagorailfan, IRM "Control Tower" set): Dempster Street tower; **KO / Skokie Junction** tower (manual; level crossing with the C&NW; 42.2589, -87.8617; the company photographed a new "Skokie Interlocking Tower" in February 1926); **South Upton Tower** (manual; where the Libertyville branch crosses the C&NW New Line at Rockland Road, about 42.2795, -87.8672; it also works South Upton Junction and Green Bay Junction by remote control; old and new towers shown in a 1926 photo; a "Rockland Tower" was also built in 1926 - probably the same place, unsure); **North Chicago Junction** (interlocked; tower position not found). Grade crossings had manned gate towers / gate houses in 1926 at Glenview Rd, Willow Rd, Dundee Rd, Deerfield Rd (IRM captions); whether they were still manned or had automatic flashers by 1950 was not found.

### B4. Substations (company photographs, IRM parts 8a-8c) - certain for existence and names in 1925-27; probable that all were still in use in 1950

Five new automatic substations were built for the Skokie Valley line in winter 1925-26, all to one pattern: a small single-room **brick building** beside the track with a fenced outdoor transformer yard and a steel lattice tower bringing down the 33 kV lines; inside, one rotary converter and a switchboard (substation 5 is captioned with "rectifiers"). Feeder cables run to a section break on the nearest catenary bridge.

| No. | Name in captions | Position | Lat, Lon (approx.) | Side |
|---|---|---|---|---|
| 1 | Lake Avenue (Glenview / Wilmette) | just north of Lake Avenue, bridge 272-2 | 42.0806, -87.7652 | east of the tracks |
| 2 | Kotz Road, now Sunset Ridge Road | at the road, bridge 236-2 | 42.1310, -87.7898 | not stated (views "NE" and "N" of the building: probably east) |
| 3 | Briergate | just south of Deerfield Road | 42.1790, -87.8207 | not stated |
| 4 | Old Mill Road (Lake Forest) | at Old Mill Road, bridge 166-1 | 42.2118, -87.8422 | east of the tracks ("View East towards substation ... conduit from sub to tracks") |
| 5 | Laurel Avenue (Lake Forest, by Skokie Junction) | at Laurel Avenue | 42.2593, -87.8616 | not stated |

Further north: **Winthrop Harbor** substation (built autumn 1924, brick; position not found), Kenosha, Bose Road, College Avenue (all Wisconsin). Older substations on the Shore Line (Highwood, Fort Sheridan 1927, Winnetka 1927, Lake Bluff, North Chicago, Waukegan) may feed the North Chicago Junction - Waukegan section; their positions relative to this route were **not found**. A substation at "Zion" was not found.

### B5. Bridges, grade separations, water and crossings, south to north

Computed crossing list (km from Old Orchard Road; modern street names; "today" bridges that did not exist in 1950 are flagged):

| Km | Lat, Lon | Feature | 1950 status |
|---|---|---|---|
| 0.05 | 42.06262, -87.75956 | Old Orchard Road (then Harrison St) | grade crossing; the North Shore & Western (Glen View golf club line) bridge over the right-of-way here was removed in 1926 |
| 0.74 | 42.06870, -87.76146 | Glenview Road | grade crossing, Glenayre |
| 1.98 | 42.07960, -87.76495 | Lake Avenue | grade crossing; Edinger & Sons fuel / coal dealer siding; substation 1 |
| 2.81 | 42.08678, -87.76723 | Skokie River (North Branch Chicago River, Skokie fork) | railway bridge (OSM still tags a bridge on the disused track) |
| 3.64 | 42.09412, -87.76909 | Winnetka Road | grade crossing |
| 4.47 | 42.10147, -87.77135 | Willow Road | grade crossing, Northfield; line curves slightly west north of here |
| 8.10 | 42.13102, -87.78985 | Sunset Ridge Road (Kotz Rd) | grade crossing; substation 2 |
| 8.95 | 42.13794, -87.79434 | Dundee Road IL 68 | grade crossing, Northbrook |
| 9.9 | 42.1457, -87.7994 | Edens Spur (I-94) | **not there in 1950** (Edens Expressway itself opened December 1951 and passes east of the line; unsure of the exact state of construction in June 1950) |
| 10.75 | 42.15246, -87.80379 | Lake-Cook Road (County Line Rd) | grade crossing; Cook / Lake county line; C&NW New Line alongside to the west from here |
| 11.67 | 42.15986, -87.80853 | Clavey Road | grade crossing, Woodridge |
| 13.83 | 42.17749, -87.81935 | Old Deerfield Road | (the 1950 Deerfield Road alignment, probable) |
| 14.13 | 42.17975, -87.82113 | Deerfield Road | grade crossing with gate tower in 1926, Briergate; today's road overbridge is later |
| 15.28 | 42.18894, -87.82744 | Park Avenue West | grade crossing; siding for Menoni (later Menoni & Mocogni) building materials on the east side |
| 16.60 | 42.19980, -87.83424 | Half Day Road IL 22 | **railway bridge over the road** (1925: steel girders on timber supports; line on a long fill either side), Highmoor |
| 18.1 | 42.2118, -87.8422 | Old Mill Road | grade crossing in 1926; substation 4 |
| 18.87 | 42.21805, -87.84631 | Old Elm Road | grade crossing, Sheridan Elms |
| 20.67 | 42.23263, -87.85579 | Westleigh Road | grade crossing (probable) |
| 21.33 | 42.2380, -87.8593 | Skokie Highway US 41 | **railway bridge over the highway** (the bike path uses a bridge here today, OSM way 59304415; that it is the North Shore's own bridge is probable) |
| 22.38 | 42.24711, -87.86167 | Deerpath | **railway bridge over the road** (a North Shore bridge stood unused here for years before the bike path took it over; chicagorailfan snippet); Deerpath station just south |
| 23.69 | 42.25889, -87.86165 | C&NW Lake Bluff connection (UP Lake Subdivision, now abandoned) | level crossing, tower KO |
| 25.88 | 42.27799, -87.86316 | Skokie River headwaters ("Skokie Creek", diverted during construction in 1925) | small bridge or culvert |
| 26.66 | 42.27928, -87.85424 | Green Bay Road | **road bridge over the railway** (the line is in a cut with rip-rap: "Green Bay cut") |
| 27.3 | 42.2793, -87.8467 | Lake Bluff: Scranton Avenue | the Mundelein branch continues east under the C&NW main line to the Shore Line station ("going under the Chicago and North Western tracks, where the Mundelein branch began"); the Skokie Valley main turns north here |
| 27.8 | 42.2832, -87.8473 | Blodgett Avenue | grade crossing (probable) |
| 30.53 | 42.30767, -87.84701 | Buckley Road IL 137 | "Downey's Crossing", grade crossing in 1926 |
| 31.2-31.5 | 42.313-42.316 | cut south of North Chicago Junction; the line passes from the west to the east side of the C&NW | **underpass beneath the C&NW (probable; a 1926 caption says "Cut South of North Chicago Junction")** |
| 31.93 | 42.31933, -87.84651 | 22nd Street (Martin Luther King Jr Drive) | grade crossing |
| 32.22 | 42.32196, -87.84656 | Elgin, Joliet & Eastern (now CN Leithton Subdivision) | **EJ&E bridge over the North Shore** (still there over the bike path at Commonwealth Avenue; johnmarvigbridges.org) |
| 32.3-34.4 | - | Broadway, 20th to 10th Streets, North Chicago | a grade crossing at every street, about 200 m apart |
| 35.52 | 42.35159, -87.84636 | Belvidere Road IL 120 | grade crossing (probable) |
| 36.43 | 42.35965, -87.84618 | Washington Street | grade crossing (visible in the 1946 photo), Edison Court |
| 37.09 | 42.36558, -87.84607 | Waukegan River | fill with culvert today (1950 structure not found) |
| 37.45 | 42.36879, -87.84598 | Grand Avenue IL 132 | grade crossing (probable) |
| 38.42 | 42.37750, -87.84593 | Glen Flora Avenue | grade crossing |
| 39.81 | 42.38990, -87.84574 | Golf Road (Waukegan) | grade crossing |
| 42.06 | 42.41008, -87.84538 | Yorkhouse Road | grade crossing |
| 43.21 | 42.42048, -87.84571 | South Branch Bull Creek | culvert |
| 43.27 | 42.42098, -87.84570 | Beach Road | grade crossing, Beach |
| 44.30 | 42.43024, -87.84562 | Wadsworth Road | grade crossing |
| 44.38 | 42.43095, -87.84561 | North Branch Bull Creek | culvert |
| 44.9-46.3 | - | 33rd, 31st, 29th, 27th, 26th Streets, Zion | grade crossings |
| 46.54 | 42.45039, -87.84536 | Salem Boulevard | **railway bridge over the boulevard**; Zion station just north |
| 47.49 | 42.45890, -87.84535 | Bethlehem Avenue IL 173 | grade crossing (probable) |
| 49.71 | 42.47887, -87.84510 | 9th Street, Winthrop Harbor | grade crossing |
| 51.29 | 42.49313, -87.84499 | Russell Road | state line; grade crossing |

Crossings of the Milwaukee Road and of the EJ&E at Rondout are on the Mundelein branch, not on this route (certain from the geometry). The Des Plaines River is likewise only on the branch.

### B6. The right-of-way today, for tracing on a modern map (OSM, certain unless noted)

- Dempster Street to Lake-Cook Road: the North Shore's track was sold to the C&NW in 1964-65 as a freight line (C&NW gave up its own parallel track), later Union Pacific; out of use since 2001 and lifted 2004-05, though Wikipedia also says "abandoned and overgrown sections of track exist between Dempster Street and Lake Cook Road". In OSM: a chain of `railway=disused` / `abandoned` ways (ids 888453165, 888453167, 888453168, 888453172, 59244379, 59244371, 888378727, 59244372 "Chicago, North Shore & Milwaukee", 940581984...) with a second parallel chain tagged old operator C&NW (888378732, 1081205161) a few metres west. ComEd transmission towers run the whole way. A Skokie Valley Trail segment is planned (Northfield) but not continuous.
- Lake-Cook Road to Rockland Road (IL 176), Lake Bluff: **Skokie Valley Bikeway / Skokie Valley Trail** (OSM name "Skokie Valley Bikeway", `railway=abandoned` + cycleway, e.g. ways 1233714438, 1533641662, 59304428, 59304430, 1296285025, 1067728982, 59304436, 230889553, 230889518) under the ComEd line, immediately east of the Union Pacific Milwaukee Subdivision freight line. North of South Upton Junction (42.2729) the bikeway follows the Mundelein connection north to Rockland Road, not the main line.
- South Upton Junction to Green Bay Junction: OSM way 59309793 "Skokie Valley Division" (abandoned, no path).
- Green Bay Junction to Lake Bluff: **North Shore Bike Path** along Rockland Road (the Mundelein branch), ways 230891292, 59309804, 230891290, 59309779.
- Lake Bluff to North Chicago Junction: OSM "West Line" (ways 59304417, 111776264, 59309305), not a path; it lies on the west side of the Metra / UP Kenosha Subdivision tracks. Near Great Lakes the Bobby E. Thompson Expressway (IL 137) was built on North Shore right-of-way (chicagorailfan: "north of Great Lakes ... an expressway has been built over the right of way"; that is the Shore Line / junction area, probable).
- North Chicago Junction to the state line: **Robert McClory Bike Path** (formerly North Shore Path), dead straight at about -87.846, continuing as the Kenosha County Bike Trail in Wisconsin. ComEd lines follow it for much of the way (probable).

Decimated centre line used for the chainages (lat,lon pairs, 8 m tolerance, Old Orchard Road to Russell Road) is in the appendix.

### B7. What a passenger saw in June 1950 (lineside, south to north)

Certain for the existence and position of each item from maps; what exactly was visible from the train is my inference (probable).
- **Harms Woods and the North Branch forest preserves** to the west at Harmswoods; Wilmette Golf Club and the North Shore / Glen View golf country near Old Orchard Road; **Curtiss airfield / Glenview Naval Air Station** about 2 km west of Glenayre (very active in 1950).
- The **Skokie River** bridge north of Lake Avenue; the **Skokie Lagoons** (Civilian Conservation Corps work 1933-42, Cook County Forest Preserve) lie 1 to 1.5 km east of the line between Willow Road and Dundee Road, across open ground (the C&NW Skokie branch is on the other, west side). The future Chicago Botanic Garden site (north of Dundee Road, about 2 km east of the line) was still forest-preserve marsh.
- Northfield (village of Wau-Bun until 1929) and Northbrook were small; the 1951/1953 USGS sheets show mostly open farmland and nurseries between stations. Coal and fuel dealers had sidings at Lake Avenue (Edinger & Sons) and Willow Road.
- **Edens Expressway** was under construction in 1950 (opened December 1951) east of the line between Lake Avenue and Lake-Cook Road (probable for visible earthworks).
- From Lake-Cook Road the **C&NW freight "New Line"** runs alongside on the west with long steam-hauled (and by 1950 partly diesel) freights; **Skokie Highway (US 41)** converges and is crossed on a bridge north of Westleigh Road.
- West Highland Park: Sunset Valley golf course and Briergate golf / subdivision land near Clavey and Deerfield Roads (not verified individually); building-supply yard at Park Avenue. **Fort Sheridan is on the Shore Line Route** 3 km east and is not visible.
- West Lake Forest: estates, Deerpath golf course area, open fields; **Lake Forest Cemetery is on the lake**, not here.
- Skokie Junction and South Upton: the C&NW connection, interlocking towers, then the cut under Green Bay Road into **Lake Bluff**.
- Lake Bluff to North Chicago, west side of the C&NW: **Great Lakes Naval Training Station** fills the east side beyond the C&NW from about Lake Bluff's north edge to North Chicago (very busy in June 1950, the month the Korean War began); the **Veterans Administration hospital at Downey** is west of the line at Buckley Road (the stop's name); Pettibone freight yard and the company's locomotive shop just north of Buckley Road.
- **North Chicago:** the industrial district lies east and north-east of the junction along the C&NW and EJ&E (Abbott Laboratories at 14th Street and Sheridan Road, Fansteel, Chicago Hardware Foundry, American Steel & Wire in Waukegan); the Milwaukee Division itself runs up the residential west side, under the **EJ&E bridge**, with a street crossing every block from 20th to 10th Street. Not verified from a 1950 source which plants were visible; the 1946 air photo will show them.
- **Waukegan:** Edison Court at Washington Street, among houses; Rynskel Coal & Supply and a Public Service Company (Edison) switch track at Edison Court; Crane Co. plumbing buildings beside the main line (1930 company photo); the Waukegan River ravine north of Brookside Avenue; Bonnie Brook golf course near Glen Flora (not verified). **Johns-Manville is on the lake shore** 2.5 km east and not visible from this line.
- Open farmland from Golf Road to Beach Road and Wadsworth Road; then **Zion**: the grid of numbered streets, the line crossing Salem Boulevard on a bridge with the big brick station; **Shiloh Park, the site of Shiloh Tabernacle (burned 1937) and Zion Hotel (Elijah Hospice)** are at the centre of the city about 1.3 km east of the station near the C&NW, so not close to the train. Then Winthrop Harbor's west edge and open country to the state line.

### B8. What I could not find

- Building or shelter type in 1950 at Deerpath, Lake Bluff (Scranton Avenue), Downey's, North Chicago Junction, 10th Street, Glen Flora, Beach, Winthrop Harbor; whether the local stops north of Edison Court were still served in 1950 (the public timetable shows none of them).
- Exact address of the surviving Briergate building; which Skokie Valley station buildings were still staffed in 1950.
- Signal aspect type and signal positions; North Chicago Junction tower position; speed restrictions by location.
- The exact form of the crossing of the C&NW south of North Chicago Junction (I infer an underpass in a cut).
- Trolley-wire support type north of Waukegan; substation positions between North Chicago and Zion.
- A machine-readable 1950 station list from northshoreline.com (server down) and the CERA Bulletin 107 text itself (not online).
- Year-built data for Racine County outside the city and for Milwaukee County suburbs; a terms-of-use page for the Lake, Kenosha and Racine services.

### Source URLs (Part B)

- http://irm-cta.org/NSL/TT/NSL%20Timetable%201949-06-05%20(2).pdf
- http://irm-cta.org/Pictures/NSL/NSL.html and .../SkokieValley/Part2a/Part2a.html, Part2b, Part3a, Part7a, Part7b, Part7c, Part8a, Part8b, Part8c; .../MiscPhotos/1-35/10-ControlTower/10-ControlTower.html; .../MiscPhotos/36-70/58-59-62-SkokieValleyConst/58-59-62-SkokieValleyConst.html; .../MiscPhotos/36-70/44-1933ReportPhotos/44-1933ReportPhotos.html
- https://www.chicagorailfan.com/ttcnsm1.html, ttcnsm2.html, ttcnsm3.html, ttcnsm4.html
- https://www.cera-chicago.org/Resources/Documents/Bulletin%2023.pdf
- https://en.wikipedia.org/wiki/Chicago_North_Shore_and_Milwaukee_Railroad ; https://en.wikipedia.org/wiki/Arthur_U._Gerber ; https://en.wikipedia.org/wiki/Skokie_Valley_Trail ; https://en.wikipedia.org/wiki/Zion_station
- https://thetrolleydodger.com/tag/skokie-valley-route/ ; https://thetrolleydodger.com/2023/08/23/north-shore-line-rarities-part-one/ ; https://thetrolleydodger.com/tag/zion-il/
- https://railfan.com/25-years-gone-north-shore-line/ (Zion depot description, via search summary)
- https://www.shore-line.org/uploads/1/0/1/2/101266102/f_f-summer-2021-growing-up-along-north-shore.pdf (Edison Court, via search summary)
- https://www.traillink.com/trail/robert-mcclory-bike-path-(formerly-north-shore-bike-path)/ ; https://johnmarvigbridges.org/new/bridge.php?id=868
- OpenStreetMap, (c) OpenStreetMap contributors, ODbL

---

## Appendix - decimated centre line (lat,lon), Old Orchard Road to Russell Road

```
42.06222,-87.75943 42.09030,-87.76834 42.09567,-87.76949 42.10135,-87.77131 42.10413,-87.77246 
42.15272,-87.80385 42.15959,-87.80844 42.16016,-87.80863 42.16452,-87.81162 42.16791,-87.81366 
42.17123,-87.81527 42.17736,-87.81925 42.18171,-87.82269 42.18573,-87.82531 42.18859,-87.82699 
42.18877,-87.82734 42.18928,-87.82769 42.19105,-87.82861 42.20013,-87.83442 42.20345,-87.83683 
42.20379,-87.83694 42.20419,-87.83731 42.23784,-87.85920 42.23924,-87.86006 42.24097,-87.86088 
42.24303,-87.86149 42.24522,-87.86171 42.25629,-87.86157 42.26159,-87.86181 42.26303,-87.86201 
42.27348,-87.86516 42.27507,-87.86499 42.27602,-87.86470 42.27729,-87.86390 42.27811,-87.86299 
42.27871,-87.86167 42.27922,-87.85976 42.27940,-87.85835 42.27928,-87.85448 42.27941,-87.84956 
42.27919,-87.84776 42.27931,-87.84694 42.27896,-87.84650 42.28096,-87.84756 42.28229,-87.84725 
42.30972,-87.84693 42.31250,-87.84639 42.31414,-87.84573 42.31570,-87.84486 42.31682,-87.84465 
42.31733,-87.84484 42.31792,-87.84613 42.31851,-87.84652 42.32687,-87.84670 42.33599,-87.84646 
42.34139,-87.84648 42.35008,-87.84618 42.35170,-87.84637 42.35554,-87.84615 42.35580,-87.84634 
42.36000,-87.84614 42.36833,-87.84600 42.36863,-87.84610 42.36900,-87.84589 42.37398,-87.84599 
42.38700,-87.84566 42.38969,-87.84586 42.39009,-87.84561 42.39032,-87.84571 42.41002,-87.84538 
42.41769,-87.84575 42.49315,-87.84499
```
