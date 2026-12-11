# Movie to title music

The native movie profile creates one executor at game startup. It registers an
MPEG service (32 KiB stack) and the existing ADX service. During a movie the
game thread owns the SFD file, demuxer, audio device, controller and render
tickets. A movie-only 32 KiB continuation keeps the library call and its
borrowed arguments alive while either decoder works. While a receipt is
pending, the game can check Start and display completion without reentering
the player. The two services share an executor; this is not parallel decoding.

EOF, skip and error drain the current turn and release its bindings before
playback storage is destroyed. The title then explicitly requests music cue
`0002` on the existing ADX service. No movie PCM or decoder state carries over.

Run `python3 dreamcast/tests/movie_workers/check.py` for the host lifecycle
control. The SH-4 link must redirect the actual libSFD player and audio-feed
calls. Neither check measures playback cadence, starvation or stack high-water.
