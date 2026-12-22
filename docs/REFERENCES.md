# Reference notes

Facts taken from material the project owner holds. The pages themselves are not
reproduced here.

## Central Electric Railfans' Association bulletin on the North Shore Line

Electroliners 801-804 (pp. 153-160):
- Four articulated sections: A (coach and smoker), B (tavern-lounge), C (coach), A-1 (coach and smoker).
- Eight motors. The truck at the centre of the train is unpowered.
- Field shunting was designed in but not installed. Balancing speed (level tangent
  track, still air, normal voltage) about 78 mph with a full load; about 105 mph
  was expected with field shunts. Used to calibrate `src/train.h`.
- Two four-motor equipments, either of which can be cut out.
- Westinghouse XMA-1 master controller; Westinghouse HSC brake schedule; deadman handle and pedal.
- Pilot originally 15 1/2 in above the rail, later restyled lower with guard angles along the sides.
- Trolley poles and third-rail beams; a trolley / third-rail changeover switch in the cab.
- Fold-out drawing: plan, side elevation and end view at 3.5 mm to the foot.
  Truck centres scaled from a photograph of it: 3.30, 13.75, 23.68, 33.60, 44.05 m
  behind the nose, give or take 0.3 m. To be redone from a flat scan.

Track maps (pp. 172-187, drawn by Charles W. Greeley, compiled by Roy G. Benedict):
- 28 maps from Howard Street to Milwaukee showing track, third rail or overhead,
  switches, signals, crossing protection, platforms, ticket offices, substations,
  towers, with installation and removal dates.
- Map 1: Skokie Valley Route opened 1924-25. Local stations Ridge, Asbury, Dodge,
  Crawford, Kostner, Oakton and Main were removed 3/27/48, so a 1950 train runs
  Howard to Dempster without stopping. Dempster Street (Niles Center) opened 3/28/25.
- Milwaukee Terminal at 6th and Michigan opened 9/15/20.
- Maps 8-11 (Winthrop Harbor, Kenosha, Racine, to the Milwaukee County line): the
  Milwaukee Division opened 1905-08. Stations open in 1950 on that stretch include
  Winthrop Harbor, Tobin Road, McKeon Road, Kenosha, 52nd St, 73rd St, Racine,
  17th St, Taylor Av, Four Mile Road, Six Mile Road; many minor stops had gone
  between 1947 and 1954. Interlocking towers at Kenosha and Racine (crossings of
  the C&NW and the CMStP&P). State Line stop lasted until 11/1/56.
- All 28 maps have now been seen. Nothing south of Howard Street is covered.

## Measurements taken from the fold-out drawing

From a 2000 x 1500 photograph of the fold-out (about 2.5 cm per pixel, paper buckled
at the folds), scaled to the 155 ft 4 in overall length and assuming the two end
sections match and the two centre sections match. Good to roughly 0.15 m along the
train and 0.05 m in height. Distances are behind the nose of the A-1 (804) end.

- Articulation joints at 13.60, 23.675 and 33.75 m: end sections 13.6 m, centre sections 10.1 m.
- End truck centres about 4.2 m from each nose; truck wheelbase about 2.0-2.1 m.
- Heights above rail: main roof 3.61 m; raised roof fairing 3.87 m (the 12 ft 7 in
  overall height); windows 1.84 to 2.59 m; striped band 1.19 to 1.79 m; pilot about 0.2 m.
- End section, side drawn: two nose windows, seven windows at 0.87 m pitch from
  2.4 m, a door at 8.8 to 9.7 m, then three windows. One side of each nose has a cab door.
- Section C: ten windows at 0.85 m pitch. Section B: three windows about 1.15 m wide
  at the end next to C; the rest of that side is blank.
- Plan: the nose rounds in over about 2.0 m; body width scales to 2.85 m against the
  published 9 ft 2 in (2.79 m).
- Not measurable from this photograph: the nose in three dimensions, the end view in
  any detail, the far side of the train, roof equipment.

Livery and ends, from colour photographs supplied by the project owner (the restored
801-802 indoors and on the museum line; 802 in Milwaukee streets in the 1960s; a
colour side elevation) and from american-rails.com, railpictures.net and
chicago-l.org. The photographs are reference only and are not in this repository.
- Both ends are alike: a broad rounded front the full width of the car, with three
  windscreen panes leaning back and the roof sweeping up behind them.
- A headlight housing stands forward on the roof with a round grille either side,
  in a salmon peak that tapers back along the roof.
- Turquoise green body and roof. A salmon pilot wraps round each end, sweeps up
  behind the front truck and comes down again as the step wells below the doors.
- About ten fine salmon stripes on green below the windows for the whole length and
  round the ends, above a solid salmon band. More stripes above the windscreen,
  wrapping back to the cab door. Three fine salmon lines above the side windows.
- Silver window frames. White "Electroliner" script with a lightning flash on the
  end sections; "North Shore Line" between flashes on the centre sections.
- A salmon herald with a white edge and pointed ends below the windscreen.
- One side of each end has a cab door at the corner; the other has a window there.
- Black trucks and underfloor equipment.
- No paint reference found; the colours in `src/train.cpp` are by eye.
- Maps 21-28 have now been seen as well, completing the set.

## Measurements from the coloured side elevation (the master for shape)

A coloured side elevation of the whole train, 2000 px wide (2.49 cm per pixel),
supplied by the project owner. It sets every position and height in
`src/train.cpp`; the photographs set the colours and the look. Behind the front, m:
- Joints 13.5, 23.675, 33.85. End truck centres 3.6 from each end; wheelbase 2.16; wheels 0.71.
- Heights: pilot bottom 0.34; body bottom 1.04; solid salmon to 1.22; stripes to 1.84;
  windows 2.00-2.60; three lines 2.64-2.77; lettering 2.86-3.13; eave 3.25;
  end-car roof 3.70; raised roof 3.84 from 7.25 m back and over both centre sections.
- Front profile on the centre line: stands back 0.10 m above the pilot ledge, 0.24 at
  the belt, 0.43 at the top of the windscreen, 0.5 at the headlight. The roof drops
  0.13 m toward the front over the last 1.3 m.
- End section: window 1.19-1.86; seven windows from 2.34 at 0.895 pitch, 0.73 wide;
  door 8.84-9.77 with step well 7.7-10.7 down to 0.40; frosted window 10.25-11.01;
  windows 11.18-11.88 and 12.07-12.77. Script 2.34-5.06, flash to 8.6, number 9.87-10.30.
- Section 2: ten windows from 14.27 at 0.893 pitch. Section 3: windows 24.45-25.46,
  26.65-27.65, 28.83-29.84, the rest blank.
- Roof: a ventilator on each section (7.75, 18.85, 29.1, 39.15); four trolley poles,
  bases at 9.3, 17.6, 29.8, 37.8, drawn with the first and third raised.

## The 'L', Howard Street to Roosevelt Road (from the web, checked 2026-12-14)

- Route about 1950: North Side Main Line elevated (not the subway), normally the
  express tracks of the four-track section; counter-clockwise round the Loop;
  south on the old South Side elevated to the terminal at Roosevelt Road, which
  after 1 August 1949 was used by North Shore trains only.
  Sources: Wikipedia "Chicago North Shore and Milwaukee Railroad"; chicago-l.org station pages.
- North Shore stops: Howard, Wilson, Belmont, Chicago, Grand, Merchandise Mart;
  southbound Randolph/Wells, Madison/Wells, Quincy/Wells, LaSalle/Van Buren,
  State/Van Buren; northbound Adams/Wabash (the main North Shore station),
  Madison/Wabash, Randolph/Wabash, Clark/Lake. Whether Congress/Wabash was still
  used in 1950 is doubtful. This list rests on Wikipedia, not a timetable.
- Track maps: chicago-l.org has the CTA's own track diagram of November 1952 for
  the North-South route (two sheets), schematic rather than to scale, showing
  every track, crossover, interlocking and station; also 1913 and 1965 diagrams
  and 1942/1948/1954 route maps. The site forbids republication, so these are
  reference only and are not copied into this repository.
  https://www.chicago-l.org/maps/track/index.html
- Power: third rail throughout, except overhead trolley wire on the outermost
  southbound track between Howard and Granville (replaced by third rail 16 November
  1964, per chicago-l.org). Whether North Shore trains used that track is not established.
- Not found online: a 1950 or 1951 North Shore timetable.

## Public timetable G-54, 5 June 1949 (reprinted May 1950)

Supplied by the project owner as a scan (not committed). It is the timetable in force on the
default date of 6 June 1950. What it settles:

- **Electroliners:** northbound 801, 803, 805, 807, 809; southbound 800, 802, 804, 808 (not
  Sundays), 818 (Sundays only), 806 (only while Daylight Saving Time is in force) and 816
  (only while it is not). About two hours end to end. Transcribed in `web/timetable.json`.
- **Chicago stops, northbound:** Roosevelt Road, Adams and Wabash, Madison and Wabash,
  Randolph and Wabash, Clark and Lake, Merchandise Mart, Grand Avenue, Chicago Avenue,
  Belmont Avenue, Wilson Avenue, Howard Street. **Southbound** the Loop stops are Randolph
  and Wells, Madison and Wells, Quincy and Wells, LaSalle and Van Buren, Dearborn-State-Van
  Buren, then Roosevelt Road: trains went round the Loop counter-clockwise.
- **Electroliners did not stop** at Dempster Street or Harmswoods (Harmswoods was served by
  the Mundelein trains only); their next stop north of Howard Street was North Chicago
  Junction (some days only) or Waukegan (Edison Court).
- **Times are Chicago time;** Wisconsin stayed on Central Standard Time all year.
- The route map in the folder shows the Skokie Valley and Shore Line routes and the
  Libertyville-Mundelein branch, with every station named.

## CTA trains on the 'L' in June 1950 (web research, December 2026)

For the computer-driven trains to come. Sources: chicago-l.org, and CTA documents scanned at
irm-cta.org (annual report for 1950, Transit News, employees' guide of July 1949, the
"Rapid Transit Cars" sheet of 23 May 1951 with side elevations of every car type).

- **No 6000-series cars were in Chicago on 6 June 1950.** The first arrived in August 1950 and
  entered regular service on the Logan Square branch on 17 September 1950; Ravenswood had
  them for all base service by spring 1951, North-South by 1952.
- **North-South route** (Howard to Englewood and Jackson Park, by the State Street subway):
  steel 4000-series cars only, in pairs, trains of up to eight cars; brown body, orange through
  the windows, grey roof in 1950 (green and cream came from 1951-52). Third rail throughout.
- **Ravenswood and Evanston Express:** wooden cars only in June 1950 (brown and orange).
  The four articulated 5001-5004 worked the Linden-Howard shuttle off-peak.
- **Loop:** both tracks ran counter-clockwise (1913-1969). Outer track: Ravenswood, Evanston
  Express and the North Shore Line. Inner track: Lake, Garfield Park, Douglas Park, Logan
  Square-Humboldt Park, all wooden cars.
- **A/B skip-stop** since 1 August 1949 on North-South and Ravenswood, about 6 a.m. to 7 p.m.
  Monday to Saturday. Grand Avenue on the North Side stayed open (Ravenswood "A" stop).
- **Four tracks from Chicago Avenue to Armitage** in 1950. Today's two are the inner pair (2 and
  3); the outer pair (1 and 4) was taken out of service in 1976. North Shore and Ravenswood
  trains probably used the outer pair; north of Armitage the subway trains used the inner pair.
- **Car dimensions** (CTA sheet): 4000-series 48 ft long, 8 ft 8 in to 8 ft 10 in wide, 12 ft 3.5 in
  high, truck centres 33 ft 8 in. "Baldies" (4001-4250): end doors, a centre door, smooth steel
  roof. "Plushies" (4251-4455): end doors only, 13 windows, canvas roof with a pole each end.
- **Not found:** headways and scheduled train lengths for 1949-51. Any intervals used will be
  assumed.

## North Shore Line signalling (summary supplied by the project owner, December 2026)

- **Automatic block signals** on double track, the Skokie Valley Route among it (track circuits).
  [chicagorailfan.com](https://www.chicagorailfan.com/ttcnsm1.html), [Wikipedia](https://en.wikipedia.org/wiki/Chicago_North_Shore_and_Milwaukee_Railroad),
  [North Shore "Highball", June 1928](http://irm-cta.org/NSL/Highball/NSL_Highball_1928-06-07(p1-16).pdf)
- **Manual block** on parts of the Milwaukee Division (Kenosha to Ryan Road).
- **Interlockings:** Union type F electric plants at Skokie Junction and South Upton, and a
  mechanical plant at Dempster Street.
  [Railway Signaling, 1926](https://www.jonroma.net/media/signaling/railway-signaling/1926/North%20Shore%20Line%20Installs%20Two%20Electric%20Interlockers.pdf)
- **Nachod signals** at passing sidings on single track (the North Avenue line).
- **Wig-wags** at some highway crossings. [abandonedrails.com](https://www.abandonedrails.com/chicago-north-shore-and-milwaukee-railroad)

Not yet used: the model's block signals stand where the CERA track map puts them but their form
is a guess, the Dempster Street interlocking and its tower are not modelled, and every crossing
has gates and flashers of one pattern.

## CERA Bulletin 107 track maps as scans (trainweb.us), and the steel cars' drawings

- The track maps (pages 172-188) were fetched from
  `https://www.trainweb.us/northshore/nsl/bul107/bul107.html` as 800-pixel scans: reference
  only, not committed. Maps 1 and 2 were compared with the tracks drawn (see docs/DATA.md).
  Map 1 confirms Harmswoods just north of Golf Road (Illinois 58), the C&NW beside the line
  from Oakton Street north, and the North Shore & Western overpass at Harrison Street
  "r. b. 1931, 1936". Maps 3-8 have not yet been compared, and the named sidings and team
  tracks are not yet drawn.
- Coaches 752-776 (the owner's photographs of pages 142-149, reference only): drawings at
  3.5 mm to the foot, as built and as Silverliners. Read off them for `src/nsl.cpp`:
  fifteen bays, windows in bays 1-11 and 13-15, a louvred panel in bay 12 after the
  "Skokie Valley modernization" of 1940-50 (which also took off the roof ventilators and
  put in a lowered ceiling with bull's-eye lights); two frosted lavatory windows on one
  side; three-faced ends; poles from bases about 15 ft in from each end. "Greenliner"
  colours from the caption on page 144. Silverliner red and silver began in 1950 and is not
  modelled.
- Diners 418-419 and car 420 (pages 150-152): the mechanical department diagrams with their
  dimension tables. The diners "took their turn as spare cars" after 1940; car 420 was
  vestibuled and made a 58-seat motor coach in 1943 and "operated in suburban service".
- 'L' signalling in 1950 (chicago-l.org; Railway Signaling 1935, 1938, 1944): no block
  signals on the elevated; spacing boards; dwarf home signals at the interlockings (not yet
  modelled). The Skokie Valley had 55 three-light colour-light automatics on their own masts.
- 'L' stations (chicago-l.org photographs): notes in the research file used for the Loop
  and North Side side-platform stations' houses, canopies and stairs; sizes scaled from
  photographs, about +/-20%.

## Wisconsin (state line to Milwaukee)

- Centre line and stations: OpenStreetMap ways (ODbL); USGS 1:24,000 sheets of 1958 (Kenosha,
  Racine South, Racine North, Franksville, Greendale, Milwaukee; public domain), first printings,
  which still show the line; Milwaukee County Land Information Office air photographs of 1951
  and 1956; the public timetable of 5 June 1949; Illinois Railway Museum photograph captions
  (company photographs of 1919-31); chicagorailfan.com mileage list. None of these is committed.
- Building years: Kenosha County parcel and building tables; City of Racine parcels; City of
  Milwaukee MPROP; SEWRPC "Historic Urban Growth" outlines.
- Signalling: automatic block to Kenosha and Ryan Road to Harrison Avenue, manual block between,
  street operation north of Harrison Avenue (chicagorailfan.com; Wikipedia from ICC reports).
- Not found: the 1950 local timetable; the Racine station's form and exact place; signal places
  and aspects; speed limits; trolley-wire support type; the number of terminal tracks.

## Traffic signals about 1950

- J. T. Miller, "Chicago's Electric Traffic Signal System", *Electrical World* 87:13, 27 Mar 1926,
  p. 658 (136 intersections). https://archive.org/details/sim_electrical-world_1926-03-27_87_13
- H. Foust, "New Neon Lamps Tested for Use in Stop and Go Signals", *Chicago Sunday Tribune*,
  2 Nov 1941 (about 4,000 signals at 963 intersections). https://archive.org/details/per_chicago-daily-tribune_1941-11-02_100_44
- "Caution Lights to Supplant 206 Stop-Go Signals", *Chicago Daily Tribune*, 10 Feb 1943, p. 12
  (720 City intersections, about 300 Park District; the 1,000 vehicles an hour warrant).
  https://archive.org/details/per_chicago-daily-tribune_1943-02-10_102_35
- *Chicago's Report to the People, 1933-1946*, City of Chicago, 1947, pp. 215-216 (1,328 signals
  at 299 newly protected intersections). https://archive.org/details/chicagosreportto00chic
- Chicago Motor Club on Archer Avenue, *Chicago Daily Tribune*, 8 Dec 1944.
  https://archive.org/details/per_chicago-daily-tribune_1944-12-08_103_294
- *Journal of the Proceedings of the City Council*, 22 Dec 1950, Revised Traffic Code (through
  streets, sec. 27-52). https://archive.org/details/proceedingsofcit146chic
- "Electronic Traffic Signals in Chicago", *Public Safety* 48:1, Jan 1956 (1,300 intersections; 78
  Loop intersections on the City Hall system). https://archive.org/details/sim_traffic-safety_1956-01_48_1
- *Traffic Engineering* 26:5, Feb 1956, pp. 209-210 (1,500 signals).
  https://archive.org/details/sim_institute-of-transportation-engineers-ite-journal_1956-02_26_5
- "The Chicago Bureau of Street Traffic", *Traffic Engineering* 30:12, Sep 1960 (close to 1,900 in
  1959). https://archive.org/details/sim_institute-of-transportation-engineers-ite-journal_1960-09_30_12
- W. R. Marston, "Unclogging Chicago's Arterial Streets", *Commerce* 58:8, Sep 1961 (signals at
  quarter-mile points: the later practice). https://archive.org/details/commerce-magazine_1961-09_58_8_0
- City of Chicago Office of Inspector General, *CDOT Traffic Signal Planning Audit*, 2020 (2,834).

## Speeds (15 December 2026)

Sources: J. Horachek, "The Electroliner Legend-2", *Trains*, November 1982 (the railroad's own
tests of 1945, the field-shunt test of 21 December 1950 and a stopwatch log of 1960; read through
full-text search of a lending copy, so as quoted fragments, not whole pages); CERA Bulletin 107,
*Route of the Electroliners*; Illinois Railway Museum roster pages; *Electric Railway Journal*,
30 January 1926, and CERA's *Chicago's Rapid Transit* for the 'L' cars; North Shore Line Employee
Time Table No. 58, 1 January 1956 (the nearest found to 1950) and the public timetable of June
1949; Shore Line Historical Society, *First & Fastest*, Summer 2011.

**What each train can do** (`TrainSpec`, `src/train.h`)

| | Electroliner | steel coach (per car) | CTA 4000-series (per car) |
|---|---|---|---|
| motors | 8 x 125 hp Westinghouse 1443-B | 4 x 140 hp Westinghouse 557 | 2 x 170 hp |
| weight | 214,000 lb empty | 102,300-104,400 lb | 76,400 lb |
| starting acceleration | 1.3 mph/s (1.2 measured in 1945; the 1960 log implies 1.4) | 1.8 mph/s (1945 tests) | 1.6 mph/s |
| balancing speed, level track | 85 mph (78 at 550 V with a full load; "a respectable 85" at 600-650 V) | one car 68.5, four cars 80, six 82 mph (CERA's table at 600-650 V; Horachek says 85) | 45 mph ("tended to max out around 45") |
| full service braking | 3 mph/s ("practical"; motormen used about 1.7) | 2 mph/s | 1.6 mph/s |
| emergency | 3.5 mph/s ASSUMED | 3 mph/s ASSUMED | 2.5 mph/s ASSUMED |
| brakes | Westinghouse HSC electro-pneumatic | Westinghouse AMU automatic air | Westinghouse AMU |

The speed up to which full effort is held (38, 30 and 17 mph) is ASSUMED, set so that the
Electroliner reaches 60 mph in about 67 s (the 1960 log has 43 mph in 30 s and 60 in a minute, by
a speedometer it says read high). No speed-time curve, gear ratio or stopping distance was found.

**The 110 mph Electroliner.** Field shunts were designed for but not fitted in 1941. They were
fitted to 801-802 at an overhaul finished on 21 December 1950; that afternoon the train ran 90 mph
between North Chicago Junction and Edison Court, 105 over the Kenosha interlocking and
"free-wheeled at better than 111 mph" downhill from College Avenue. The shunts were disconnected
at once (the train had nearly overrun crossing protection). So in 1950 service the trains ran as
built: this is what is modelled; nothing lets one exceed 112 mph. No primary source gives a
90 mph company limit: the timetable has no maximum speed at all.

**Field shunts, as an option.** The start screen has a switch for the Electroliner, off by
default: with it the train balances at 105 mph on the level (CERA's expected figure, which the
test's 105 mph over the Kenosha interlocking bears out; Horachek gives 95 as the expectation).
Nothing changes below about 45 mph; from there the effort falls away more slowly (ASSUMED: where
the shunting comes in, and the curve's shape). The cap of 112 mph still holds.

**Speed restrictions** (`ZONES` and `SPOTS`, `src/sim.cpp`; shown on the HUD with the next one
ahead; the speed turns red and "OVER SPEED" shows more than 1 mph over; nothing enforces it)

| where | restriction | source |
|---|---|---|
| Roosevelt Road to Wilson Avenue | North Shore trains "not beyond the full series point": taken as 35 mph | Time Table 58; the figure ASSUMED |
| round the Loop | 15 mph | ASSUMED: no table of the 'L''s curve speeds was found |
| Wilson Avenue to Howard Street | 45 mph | Time Table 58 |
| Oakton Street curve, Skokie | 35 | Time Table 58 |
| Dempster Street to Niles Center Road, southbound | 40 | Time Table 58 |
| Tower KO (the C&NW's crossing, 37.8 mi) | 40 | Time Table 58 |
| South Upton Junction to Lake Bluff | 30 | Time Table 58 |
| North Chicago Junction | 15 | Time Table 58 |
| Edison Court, Waukegan, across Washington Street | 10 | Horachek, for December 1950 (20 by 1956) |
| Kenosha, the C&NW's crossing | 40 | Horachek, 1950 (50 for passenger trains by 1956) |
| Racine, the Milwaukee Road's crossing | 50 | Time Table 58 |
| Racine, across Lindermann Avenue | 20 | Time Table 58 |
| Ryan, the C&NW's crossing | 50 | Time Table 58 |
| Austin | 30 northbound, 20 southbound | Time Table 58 |
| Oklahoma Avenue to the Milwaukee terminal | restricted speed (15) within yard limits, series only in the street | Time Table 58; the 4 mph at fire crossings and terminal switches is not modelled |
| elsewhere north of Howard Street | none | Time Table 58: "no speed limits, only speed restrictions" |

Besides these a curve restriction is worked out from the track's own radius wherever it comes to
55 mph or less (about 1.3 m/s2 sideways, in steps of 5 mph, never under 10): on the 'L' this
stands in for the Rapid Transit's curve speeds, which were not found. CTA trains are held to
45 mph on the 'L' and the same curve restrictions. The places are set from the timetable's
mileposts and today's map (the crossings of the other railroads, the named streets); Austin is
placed from its milepost alone.

**Speeds deduced from the schedule.** Employee Time Table No. 58 times trains to the whole minute
at a few points, which bounds what they ran at (averages, +-1 minute of rounding):

| train and section | miles | minutes | average | what it shows |
|---|---|---|---|---|
| 804 Electroliner, Tower KO to Northbrook, passing both | 8.96 | 7 | 77 mph | sustained running at about 80-85: the train's balancing speed, no limit below it |
| 801, Racine to Ryan, from a stand | 11.14 | 9 | 74 mph | the same |
| 801, Waukegan to Kenosha and Kenosha to Racine, start to stop | 15.0, 10.0 | 15, 10 | 60 mph | |
| 801, Wilson Avenue to Howard Street, start to stop | 3.97 | 8 | 30 mph | agrees with the 45 mph restriction |
| 801, Chicago Avenue to Belmont, start to stop | 3.85 | 9 | 26 mph | agrees with series running (about 35 mph) |
| 801, Roosevelt Road to Adams and Wabash | 0.87 | 4 | 13 mph | the Loop's curves at 10-15 mph |
| 801, Austin to Harrison, passing Oklahoma | 1.38 | 2 | 41 mph | so not 15 mph through the yard limits: taken as 30 |
| 804, Milwaukee to Harrison, three stops | 2.80 | 13 | 13 mph | street running at about 25 between stops |
| 201 (all stops), Skokie to Deerpath, nine stops | 15.44 | 25 | 37 mph | |

Used for: 30 mph from Oklahoma Avenue to Harrison Avenue and 25 mph in Milwaukee's streets (where
the timetable says only "restricted speed within yard limits" and "series only on the street"),
and as a check on the trains' performance: the modelled Electroliner covers Racine to Ryan from a
stand in about nine minutes.

**Speed signs.** The timetable says restrictions "are indicated by diagonal signs, showing letters
'S.R.' and figures denoting maximum speed in miles per hour"; Horachek's 1960 log notes "SR 30"
at Lake Bluff and "SR 35" at Oakton Street. A board stands 150 m before each restriction north of
Howard Street, on the right of the track it governs. ASSUMED: its form (a square on its corner,
yellow with black letters, on a post): no description or photograph was found. No board marks a
restriction's end. The 'L' has none (its curve signs of 1950 were not found).

## Signals, blocks and switches: what the timetable says and what is modelled (15 December 2026)

From Employee Time Table No. 58 (rules 3, 7, 11, 13-17, 21-24) and CERA Bulletin 107:

- **Automatic block territory**: Howard Street to 600 ft south of North Chicago Junction; from
  142 ft north of 22nd Street, North Chicago, to Kenosha Interlocking; Ryan Interlocking to
  Harrison Street, Milwaukee. Colour-light signals with number plates: green clear, yellow
  approach (half speed, not over 30), red stop and proceed at restricted speed (15). Modelled:
  three-aspect block signals in exactly these stretches, each at the place scaled off CERA
  Bulletin 107's track maps and for its own direction (`data/cera107_track.json`; docs/DATA.md,
  "CERA Bulletin 107's track maps scaled to the line"). (Until then: one pair every 1,200 m
  north of Dempster Street, ASSUMED.)
- **Manual block** from Kenosha to Ryan: signals only opposite the towers at Kenosha, Racine and
  Ryan. Modelled (from the scaled maps): at each tower the home signals either side of the
  crossing and the manual-block signal, two heads each, with the approach signals the maps
  show at Racine and Ryan (three-aspect like the others, not the two-light manual block aspect).
- **Interlockings** (all crossings of a steam railroad on the level): Tower KO (C&NW, Lake
  Forest), South Upton (C&NW), Kenosha (C&NW, automatic from 1948), Racine (Milwaukee Road), Ryan
  (C&NW). Their home and approach signals and the towers themselves are not modelled, beyond the
  three signals above and the speed restrictions.
- **The 'L'**: trains ran on sight under the Rapid Transit's rule 99, with spacing boards
  (modelled) and trip stops (not modelled).
- **Tracks**: double throughout, right-hand running, except single track between Austin and
  Oklahoma (signalled by absolute signals each end). NOT modelled: our line is double there.
- **Crossovers and passing tracks**: the timetable names about 35 main-line crossovers and
  twenty passing or storage tracks with their capacities but not their mileposts; the CERA maps
  show each switch and whether it was power, spring or hand thrown. NOT modelled: the side
  tracks drawn come from today's map, and computer-run trains do not use switches.
- **Crossing protection**: gates, wigwags, flashers by crossing are on the CERA maps; a light
  on a pole told the motorman the protection was working. Modelled: gates at every crossing
  (generic), no motorman's indicator.
