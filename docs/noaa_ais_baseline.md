# NOAA AIS baseline experiment

Updated 15 December 2026. This is the real-data ingestion record for Phase 2 of the [roadmap](../ROADMAP.md). It tests the deterministic engine on bounded public extracts. It does not establish detection accuracy or a learned anomaly model.

The source is NOAA Office for Coastal Management's [Nationwide AIS 2024](https://www.fisheries.noaa.gov/inport/item/73064). Its InPort record states no access constraint and a use constraint of coastal and ocean planning. The daily CSV files are distributed through the [NOAA 2024 index](https://noaaocm.blob.core.windows.net/ais/csv2/csv2024/index.html). The original four region-day extracts use 1 January and 1 July 2024. The downloaded source SHA-256 values are `04e80b2f2896f51a7623e098eb48503b95786c9badf06550ce9e7d418654cb2d` and `44d67c37f2b35f8e4cb33e802c0285646710edf6bd3f0e31720d69ab10d44c3b` respectively. The consecutive-day California check below also uses 2 January 2024. Raw files are kept outside the repository and are not uploaded as CI artifacts. Product use and redistribution of any source data require a separate licence review.

The Gulf of Maine adapter run selects records on each named day within longitude −71.5 to −69.0 and latitude 41.5 to 43.5, then keeps AIS vessel type 30 (fishing). It converts NOAA's `base_date_time`, `sog` and `cog` fields to the engine's UTC timestamp, speed and course columns. Rows with invalid MMSI, coordinates, timestamp, speed or course are counted and excluded. AIS unavailable values `sog = 102.3` and `cog = 360` are excluded. Repeated MMSI–timestamp pairs are counted, with conflicting positions counted separately. The adapter counts source-order reversals and writes each vessel's records in timestamp order. It bounds the output at 100,000 rows and 64 MiB. The output contains no inferred fishing activity labels.

The local conversion read 7,293,408 source rows. Of 76,213 rows inside the bounding box, 19,385 had vessel type 30. The adapter excluded 2,497 rows for unavailable or invalid speed or course and wrote 16,888 rows from 67 MMSIs. It counted 4,774 source-order reversals. The ordered CSV is 1,596,616 bytes with SHA-256 `9d84f142a6cf8a9b6145e3c6a646cd05e3771c96c601e80f5c2fb1b6f47f5bec`. These are ingestion counts for one winter day, not estimates of fishing fleet size or model performance.

The 1 July conversion read 8,995,093 source rows. Of 262,424 rows inside the same bounding box, 38,463 had vessel type 30. It excluded 5,765 rows for unavailable or invalid speed or course and wrote 32,698 rows from 169 MMSIs. It counted 8,580 source-order reversals. The ordered CSV is 3,043,861 bytes with SHA-256 `222327dfd356467715a31be94afe733febad6e3b1520e1473743066881fe9c75`. The two days have different vessel sets and receiver coverage; their counts are descriptive of these extracts.

A second region uses longitude −123.5 to −120.0 and latitude 36.0 to 39.0, covering part of central California. On 1 January it produced 5,112 valid rows from 14 MMSIs, with ordered-output SHA-256 `f8d1677415c4bdfe440152b3bba4b9ac3fea8dda9682ed81207d279df6174767`. On 1 July it produced 3,712 rows from 15 MMSIs, with SHA-256 `2cb2c95c951008f72245209dc5725b659efed4183f77eb424cf0b40dce58fa21`. The corresponding selected type-30 counts before invalid-speed/course exclusion were 8,825 and 5,817. This smaller sample provides a separate ingestion and score-sensitivity check; its vessel count limits any ranking interpretation.

To repeat the conversion, download the named source file from NOAA, verify its SHA-256, install `zstd`, then run:

```bash
python scripts/adapt_noaa_ais.py /path/to/ais-2024-01-01.csv.zst \
  /tmp/noaa-gulf-2024-01-01.csv /tmp/noaa-gulf-2024-01-01.manifest.json \
  --bbox=-71.5,41.5,-69.0,43.5 --date=2024-01-01 --vessel-type=30 \
  --source-url=https://noaaocm.blob.core.windows.net/ais/csv2/csv2024/ais-2024-01-01.csv.zst
```

The `NOAA AIS baseline` workflow runs when relevant analysis code changes and can also be started manually. It downloads the pinned source days, checks their hashes, builds the C++ engine, analyses each of the four original region-day extracts twice and saves only the ingestion manifests and aggregate benchmark results. The benchmark compares summary, vessel, event and warning payloads across runs and records wall time and peak resident memory on the Linux runner. It also checks the consecutive-day California extract against the pinned boundaries below. No per-vessel report or raw AIS file is retained as an artifact.

In [manual CI run 33](https://github.com/drmshoaib/OceanWatch/actions/runs/49079260452), OceanWatchAI 0.1.0 read all 16,888 normalised rows and analysed 67 vessels without input warnings. It produced 852 events: 20 AIS gaps, 465 high-turning clusters and 367 low-speed clusters. The risk bands were 61 Low and 6 Medium, with a highest score of 41.7130. These are outputs of the configured rules on this extract; no independent labels were available to assess their correctness.

The two engine passes took 0.077 and 0.076 seconds on the CI runner. The child-process peak resident-memory upper bounds were 22,156 and 24,608 KiB. Both passes had payload SHA-256 `ca40dd3d8251feecff5d87b297426afd4d89716237c35ab2b19a065dfdb53d7b`. The preceding order-preserving trial gave the same aggregate event and risk-band counts but 4,774 `ais_non_monotonic_timestamp` warnings. The adapter now retains those reversals in its quality manifest and writes ordered tracks for the engine.

In [NOAA workflow run 4](https://github.com/drmshoaib/OceanWatch/actions/runs/49119442426), the July baseline read all 32,698 normalised rows and analysed 169 vessels without input warnings. It produced 1,514 events: 76 AIS gaps, 812 high-turning clusters and 626 low-speed clusters. The risk bands were 150 Low, 18 Medium and 1 High; the highest score was 52.5528. Both passes had payload SHA-256 `40873ad66c18a382b63c8c44fab45f82a741f535bdf0558baca215ccc8cd6544`. They took 0.138 and 0.136 seconds; the recorded child-process peak resident-memory upper bound was 38,264 KiB. These are rule outputs for the selected extract, without independent activity labels.

In [NOAA workflow run 6](https://github.com/drmshoaib/OceanWatch/actions/runs/49416359971), the central California January baseline analysed 5,112 rows from 14 vessels with no input warnings. It produced 172 events (98 high-turning and 74 low-speed clusters); all vessels were Low band. Both passes had payload SHA-256 `367479b0fe9e14e4f93ada48fcb920f9ac7301ff270f60f61311025343c186ce`. The July baseline analysed 3,712 rows from 15 vessels with no input warnings. It produced 216 events (8 AIS gaps, 145 high-turning clusters and 63 low-speed clusters), with 13 Low and 2 Medium vessels. Both passes had payload SHA-256 `8c7dfc31192b50839f0f022ccede5d2057618fc7d8622350cef8f7c5cbdcbeb6`. Each pass took 0.010–0.012 seconds on that CI runner; the child-process peak resident-memory upper bounds stayed below 20,000 KiB. These samples are too small for a stable estimate of risk-band prevalence.

## Observation coverage sensitivity

[NOAA workflow run 1](https://github.com/drmshoaib/OceanWatch/actions/runs/49118657098) and [run 4](https://github.com/drmshoaib/OceanWatch/actions/runs/49119442426) repeated the baselines and analysed three deterministic reductions of each day's extract. The `retain_75_percent` and `retain_50_percent` cases use a fixed SHA-256 selection rule for each MMSI and timestamp. The gap case removes observations in a two-hour window centred on each vessel's observed time span. Both endpoints of every track are retained, so the vessel set is unchanged within each day. The workflow ran every variant twice and matched the summary, vessel, event and warning payload hashes between passes. Its artifact contains the input hashes and aggregate results; it contains no AIS rows or vessel reports.

| Input | Rows retained | Events | Vessels changing band | Baseline top 10 retained | Median absolute score change | Maximum absolute score change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Baseline | 16,888 | 852 | 0 | 10 | 0 | 0 |
| 75% retention | 12,685 | 702 | 0 | 9 | 0.370 | 9.053 |
| 50% retention | 8,420 | 514 | 4 | 8 | 0.613 | 19.507 |
| Two-hour gap | 14,218 | 733 | 5 | 7 | 7.108 | 43.614 |

AIS-gap events rose from 20 in the baseline to 22, 24 and 58 respectively. Turning and low-speed cluster counts fell as observations were removed. Under the two-hour gap, the number of Medium-band vessels rose from 6 to 11. These are controlled missingness tests on one day's observed tracks. They show that the current ranking depends materially on AIS coverage for some vessels; they do not measure detection accuracy or represent the true distribution of transmission gaps.

The same perturbations on 1 July gave:

| Input | Rows retained | Events | Vessels changing band | Baseline top 10 retained | Median absolute score change | Maximum absolute score change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Baseline | 32,698 | 1,514 | 0 | 10 | 0 | 0 |
| 75% retention | 24,650 | 1,260 | 5 | 7 | 0.308 | 16.787 |
| 50% retention | 16,468 | 943 | 12 | 7 | 0.827 | 20.019 |
| Two-hour gap | 27,523 | 1,240 | 18 | 3 | 7.711 | 48.441 |

July AIS-gap events rose from 76 to 85, 92 and 179 respectively. The two-hour gap changed more bands and more of the top ten than the same perturbation in January. This comparison measures sensitivity within each day's observed vessel set; the two days contain different vessels and have different receiver coverage.

The [central California run](https://github.com/drmshoaib/OceanWatch/actions/runs/49416359971) repeated the same perturbations. All variant payloads matched on two passes.

| Day and input | Rows retained | Events | Vessels changing band | Median absolute score change | Maximum absolute score change |
| --- | ---: | ---: | ---: | ---: | ---: |
| January baseline | 5,112 | 172 | 0 | 0 | 0 |
| January 75% retention | 3,832 | 154 | 0 | 0.528 | 3.938 |
| January 50% retention | 2,594 | 120 | 0 | 1.447 | 9.507 |
| January two-hour gap | 4,480 | 152 | 2 | 8.319 | 26.521 |
| July baseline | 3,712 | 216 | 0 | 0 | 0 |
| July 75% retention | 2,782 | 186 | 0 | 0.706 | 8.090 |
| July 50% retention | 1,858 | 163 | 1 | 3.039 | 18.268 |
| July two-hour gap | 3,260 | 204 | 2 | 8.380 | 10.536 |

The two-hour gap created 13 AIS-gap events in the January California extract, whose baseline had none. July AIS-gap events rose from 8 to 20. The median absolute score change exceeded 8 points on both days. This confirms coverage sensitivity in the second region for the cases tested; the 14- and 15-vessel samples limit broader inference.

## Consecutive days and California protected areas

The [California Department of Fish and Wildlife MPA dataset](https://publish.data.ca.gov/dataset/california-marine-protected-areas-ds582) is published under Creative Commons Attribution. Its [GeoJSON resource](https://data-cdfw.opendata.arcgis.com/api/download/v1/items/117a99c8745a48c6a48bac70005b1b11/geojson?layers=0) has SHA-256 `5f89e5869d66ca30c89977b419791c1124ad771efbbe5678a1997bedc84b995b` for the version downloaded on 15 December 2026. The [checked-in extract](../data/benchmarks/california_mpa.geojson) contains the complete geometry of source features 119 (Pillar Point SMCA) and 120 (Montara SMR). It has SHA-256 `a5f7dd62c92f9056b8cd1248ecfae90c8c7927552e6092709901ce6f4d0e9123`. `scripts/select_cdfw_mpa.py` reproduces this extract from the pinned source file. The source portal describes a representation of MPAs as of 1 January 2019 and records a later data update. These boundaries serve as a geometry benchmark for 2024 AIS observations; the test makes no claim about historical legal status or permitted activity.

The 2 January NOAA source file has SHA-256 `43bf674d62fddb69251f891fa2e3d92bcc98b3e764298130a5827b3be62d382d`. The California adapter wrote 5,161 valid type-30 observations from 15 MMSIs; its output SHA-256 is `6bf35f8258155fcd2630e2ec7174bc31535895e6c06ff7e79f360274e95f4a94`. Joining it with the 1 January California extract produced 10,273 observations from 18 MMSIs, including 11 observed on both days. The combined file has SHA-256 `1c597d58b7e74a22235af1992d1e2ec774fa69dff30a9f6629f45e3bdf554d8e`. The join checks source manifests, dates, filters, row counts and duplicate vessel timestamps before sorting the two-day tracks.

The local C++ run read all 10,273 observations without warnings. Among the 14 vessels seen on 1 January, adding 2 January changed one risk band. The median absolute risk-score change was 0.506 points and the maximum was 18.996 points. This measures sensitivity to extending the observation window for these vessels; it is not a day-to-day estimate of behaviour.

With the two boundaries, one vessel had 24 observed points inside, across two area visits. Straight-segment interpolation estimated 0.504 hours inside. The boundary run added two `PROTECTED_AREA_ENTRY` events and ten `LOITERING_NEAR_BOUNDARY` events to the 284 events from the same AIS input without boundaries. Each scenario produced identical summary, vessel, event and warning payloads on two passes. Four vessels had a nonzero separate protected-area score, with a maximum of 100 after the configured cap. The risk scores and bands did not change, as the current engine reports protected-area scores separately from its risk ranking.

The per-area near-zone visit times summed to 289.159 hours. Three vessels each accumulated about 95 hours across the two adjacent area buffers despite tracks shorter than 48 hours; their largest AIS gaps were under 1.2 hours. Overlapping buffers caused the measured double count. The vessel-level near total now counts these intervals once and is 144.496 hours across the sample. Near-zone timing still uses endpoints, so long unobserved intervals remain uncertain. The separate protected-area score still reaches its configured cap and needs duration calibration before it is used to compare longer tracks. This benchmark establishes reproducible ingestion and area geometry behaviour for this bounded sample; it supplies no reference labels for detection accuracy.

The [18 December benchmark run](https://github.com/drmshoaib/OceanWatch/actions/runs/50252579504) measured the score components after the overlap correction. Four of 18 vessels had a nonzero protected-area score, and three reached the 100-point cap. The largest uncapped score was 1,197.917. Across vessels, the inside-time contribution was 25.200 points and the near-time contribution was 3,612.410 points. The configured rates are 50 points per inside hour and 25 per near hour. Thus four near hours reach the cap even without an entry. These figures identify duration and near-zone exposure as the immediate calibration problem; changing the rates requires a comparison across longer observation windows and reviewed vessel cases. The benchmark outputs are aggregate measurements, not evidence that any vessel acted improperly.

The [one-day versus two-day run](https://github.com/drmshoaib/OceanWatch/actions/runs/50356911131) applied the same boundaries to both windows. Three vessels had already reached the cap on 1 January. Among the 14 vessels observed that day, one protected-area score changed after adding 2 January; its absolute change was 61.943 points. The other 13 scores were unchanged. The early saturation therefore occurs within one day for this extract. Further rate calibration should examine near-zone exposure across more vessels and observation periods rather than attributing the cap to the two-day join.

The next pinned input is the 3 January 2024 NOAA file, SHA-256 `875bc3159ef4f4b5d62e65de8f319ef72dcb47384d8e04b95145a17cd3ad742a`. The same California filter selected 8,124 type-30 rows and wrote 4,554 valid observations, with output SHA-256 `a8d79fe81a8d33a0df56ee977efdd241baff58dc783ba81bf5f6c4e58d09e6c4`. The workflow joins all three consecutive days, checks the manifest and repeats the first-day versus full-window boundary comparison. This extends the temporal sensitivity test; it does not supply independent behaviour labels.

The [three-day CI run](https://github.com/drmshoaib/OceanWatch/actions/runs/50402355859) analysed 14,827 observations from 22 vessels; nine were observed on all three days. Five vessels had a nonzero protected-area score and four reached the 100-point cap. The largest uncapped score was 1,799.174. Across the extract, unique near-zone time was 241.417 hours, contributing 6,035.424 uncapped score points; inside time was 0.637 hours, contributing 31.874 points. Relative to the 14 vessels seen on day one, one protected-area score changed by 61.943 points. These are rule outputs under the present rates. The cap still removes most near-time variation among exposed vessels, so this three-day sample does not justify a revised rate without a wider vessel set and reviewed cases.

To reproduce the boundary input, download the linked CDFW GeoJSON resource, check its SHA-256 and run `python scripts/select_cdfw_mpa.py <source.geojson> data/benchmarks/california_mpa.geojson`. The NOAA workflow downloads and verifies the second AIS day, runs `scripts/combine_noaa_ais_days.py`, and executes `scripts/benchmark_protected_areas.py` twice for each of the first-day, combined-day and boundary scenarios. Its artifact contains only manifests and aggregate results.

Interpretation remains limited by two isolated days in each of two selected regions plus one consecutive-day California pair, the selection of AIS type 30, missing or incorrect vessel identity attributes, and absent reference labels. NOAA's InPort record documents receiver and transmission effects on data presence. A useful detection assessment needs longer periods, wider vessel groups and independent review labels. The Phase 2 completion check remains open for those comparisons and for calibration of protected-area timing and scores.
