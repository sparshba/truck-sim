# Golden Triangle map data (Delhi - Jaipur - Agra)

Map data (c) OpenStreetMap contributors, ODbL. The game's credits must show this.
Elevation: Mapzen/Tilezen terrarium tiles (AWS open data).

- golden_triangle.json            road graph for ASimMapImporter (scale 1:19)
- golden_triangle_height.png      16-bit landscape heightmap, 2017x2017 (heights 1:10)
- golden_triangle_height_import.json  landscape location/scale to use on import
- preview.png                     picture of the road network

Regenerate (needs python3 + numpy + pillow):
  python tools/osm_to_sim.py roads.json places.json golden_triangle.json
  python tools/make_heightmap.py golden_triangle.json tiles/ golden_triangle_height.png
roads.json / places.json come from the Overpass API (see the queries in the session notes).
