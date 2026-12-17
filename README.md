# NOCTURNE

**Générateur MIDI d'accords et de mélodies** — VST3 / AU pour macOS, by LE2NY · VELOURS.

NOCTURNE écrit des progressions d'accords riches (7e, 9e, 11e, 13e, sus, ii-V, dominantes secondaires,
substitutions tritoniques, accords empruntés, diminués de passage) avec des voicings qui s'enchaînent
naturellement, une ligne de basse, et une mélodie qui suit l'harmonie (notes de l'accord sur les temps
forts, approches chromatiques, motifs qui reviennent).

## Réglages
| | |
|---|---|
| **Key / Scale** | 12 tonalités, 8 gammes (Major, Minor, Dorian, Mixolydian, Lydian, Phrygian, Harmonic & Melodic Minor) |
| **Style** | Late Night R&B, Neo-Soul, Trap Soul, Gospel, Jazz, Bossa, Pop / Afro, Cinematic |
| **Bars / Chords per bar** | 2, 4 ou 8 mesures · 1, 2 accords par mesure ou mixte |
| **Rhythm** | Sustain, Push (anticipations), Pulse (3-3-2), Comp |
| **Complexity** | de simple (triades, add9) à très riche (extensions + substitutions) |
| **Density / Swing / Humanize** | nombre de notes de la mélodie, swing en 16e, timing / vélocité / strum |
| **New chords / New melody / Undo** | régénère une partie sans toucher l'autre |

Changer la tonalité, la gamme ou un bouton garde la même « idée » : seuls les boutons *New* tirent une nouvelle idée.

## Sortie
- **MIDI out** : accords canal 1, mélodie canal 2, basse canal 3 (synchro sur le tempo de l'hôte).
- **Glisser-déposer** des tuiles CHORDS / MELODY / ALL directement dans FL Studio.
- **SAVE .MID** pour enregistrer un fichier.
- **PLAY + SOUND** : écoute immédiate avec le piano intégré.

## Télécharger
Page **Releases** (ou onglet *Actions* → dernier build → `NOCTURNE-macOS`), puis lance
`Installer NOCTURNE.command` (clic droit → Ouvrir).

## Compiler
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Nocturne_VST3 Nocturne_AU
```

© 2026 VELOURS — NOCTURNE by LE2NY
