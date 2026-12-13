#!/usr/bin/env python3
"""Convert a pinned upstream dataset to UTF-8 CSV and flash-resident C++ records."""
import csv, hashlib, json, pathlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
def main():
    source=ROOT/'reference/station.csv'
    with source.open(encoding='utf-8-sig',newline='') as f:
        rows=list(csv.DictReader(f))
    converted=[]; seen=set()
    for s in rows:
        code=int(s['code']);lat=float(s['lat']);lon=float(s['lng'])
        assert code not in seen and 20<lat<50 and 120<lon<155
        assert s['name'] and len(s['name'].encode())<192
        seen.add(code)
        converted.append((code,s['name'],s['name_kana'],lat,lon))
    converted.sort(key=lambda r:r[0])
    out=ROOT/'sdcard/ekimemo/stations.csv'
    with out.open('w',encoding='utf-8',newline='') as f:
        w=csv.writer(f);w.writerow(['code','name','kana','lat','lon']);w.writerows(converted)
    with (ROOT/'include/Stations.h').open('w',encoding='utf-8') as f:
        f.write('// Derived from Seo-4d696b75/station_database. Data: CC BY-SA 4.0. See DATA_LICENSE.md.\n#pragma once\n#include "Navigation.h"\n')
        f.write('static const eki::Station STATIONS[]={\n')
        for code,name,kana,lat,lon in converted:
            f.write('{%d,%.6ff,%.6ff,%s,%s},\n'%(code,lat,lon,json.dumps(name,ensure_ascii=False),json.dumps(kana,ensure_ascii=False)))
        f.write('};\nstatic constexpr size_t STATION_COUNT=sizeof(STATIONS)/sizeof(STATIONS[0]);\n')
    # Geographic styles, per prefecture; not an operator/line assignment.
    def region(p):
        assert 1 <= p <= 47
        if p == 1: return 0
        if p in (21,22,23,24): return 2
        if p in (16,17,18) or 25 <= p <= 35: return 3
        if 36 <= p <= 39: return 4
        if 40 <= p <= 47: return 5
        return 1
    ids=[region(int(s["prefecture"])) for s in sorted(rows,key=lambda s:int(s["code"]))]
    with (ROOT/"include/StationRegions.h").open("w") as f:
        f.write("// Geographic styles derived from station_database, CC BY-SA 4.0. See DATA_LICENSE.md.\n#pragma once\nstatic const uint8_t REGION_BY_INDEX[]={\n")
        for i in range(0,len(ids),100): f.write(",".join(map(str,ids[i:i+100]))+",\n")
        f.write("};\nstatic_assert(sizeof(REGION_BY_INDEX)==STATION_COUNT, \"station region count\");\n")
    metadata={'upstream':'https://github.com/Seo-4d696b75/station_database',
      'commit':json.loads((ROOT/'reference/station-tree.json').read_text())['sha'],
      'version':json.loads((ROOT/'reference/station-version.json').read_text())['version'],
      'count':len(converted),'license':'CC-BY-SA-4.0',
      'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
      'csv_sha256':hashlib.sha256(out.read_bytes()).hexdigest()}
    (ROOT/'sdcard/ekimemo/station-source.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2)+'\n')
    print(json.dumps(metadata,ensure_ascii=False,indent=2))
if __name__=='__main__':main()
