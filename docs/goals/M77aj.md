Status: done
Milestone: **Terrain in the modern look as its material lays it**: each picture at its own scale, and a second picture mixed in by the map's corners
Exit: `MapPicture::repeats`; `MaterialFace::blend` and `MapPicture::reflection_blends`, drawn by bsp.wgsl's `blended` from each corner's stored alpha; a shade spread wider than a repeat laid as its average
Labs: none new (`se-rtcw-world`'s modern shots of forest, mp_beach and mp_village)

**Built (2026-12-22).** The modern look draws one picture a surface, sized by the map's coordinates
alone, so a base its material scales was repeated eight times too often and a terrain's rock and
grass met at each triangle's edge. The base's scale now sizes the face. The first still picture a
material blends by its vertices' alpha, on a texture some corner of which stores less than a whole
one, is kept beside the base in the atlas and mixed a pixel by its own alpha times the corners', in
the display's values as the stages blend. A cloud's shadow multiplied over both, spread wider than
two repeats, is its average colour.

Next: M77ak.
