# SNK Projects

Launcher **SNK Projects.exe** per installare i plugin SNK Projects in FL Studio con un clic,
e i plugin **SNK Tune** (autotune), **SNK Vocal Chain** (catena voce) e **SNK Reverb & Delay**.

| SNK Projects (launcher) | SNK Tune (plugin) |
|---|---|
| ![launcher](docs/snk-projects-launcher.png) | ![plugin](docs/snk-tune.png) |

## Download
Vai su **Releases → ultima versione** e scarica `SNK-Projects-Windows.zip`.
Estrai `SNK Projects.exe` dallo zip e aprilo (chiede i permessi di amministratore per scrivere nella cartella dei plugin) e premi
**Installa** su SNK Tune.

**Aggiornamenti automatici:** all'avvio (e ogni 30 minuti) SNK Projects controlla GitHub, si aggiorna da solo e aggiorna i plugin installati.

Il plugin finisce in `C:\Program Files\Common Files\VST3\SNK Projects\`, la cartella VST3
standard che FL Studio legge. In FL: Mixer → slot effetti → **SNK Tune**.
Se non compare subito: *Opzioni → Gestisci plugin → Trova plugin* (solo la prima volta).

## SNK Tune
- Autotune in tempo reale (rilevamento YIN + pitch shift in fase con la voce)
- **Anteprima**: grafico del pitch originale (grigio) e corretto (rosso), nota attuale, stonatura in cent
- Pulsante **AUTOTUNE ON/OFF** per ascoltare prima/dopo
- **Voce automatica**: riconosce da solo basso, baritono, tenore, contralto, mezzosoprano, soprano
- **Tonalità automatica (AUTO)**: capisce la tonalità del brano mentre canti
- Velocità (0 ms = effetto robot), Forza, Mix, preset HARD / MEDIO / NATURALE
- VST3 64-bit: FL Studio 12, 20, 21, 2024, 2025 (Windows)

## SNK Vocal Chain
![SNK Vocal Chain](docs/snk-vocal-chain.png)

Livello automatico (porta la voce a -18 dBFS), passa-alto, de-esser, compressore a una manopola,
EQ corpo / presenza / aria, saturazione, uscita e mix. Preset Trap, Rap, Pop, Melodica, Pulita.

## SNK Reverb & Delay
![SNK Reverb & Delay](docs/snk-reverb-delay.png)

Delay sincronizzato al BPM di FL (divisioni normali, terzine e puntate, ping-pong, filtri),
riverbero FDN a 8 linee (dimensione, durata, pre-delay, scuro, low cut, larghezza) e ducking
che abbassa gli effetti mentre si canta. Preset Slap, Trap, Melodica, Ambient, Solo reverb.

## Struttura
- `SNKTune/` – plugin (C++ / JUCE), motore DSP in `Source/SNKTuneDSP.h`
- `Launcher/` – SNK Projects.exe (C# / .NET 8 / Avalonia)
- `catalog.json` – elenco dei plugin mostrati nel launcher (aggiungine qui di nuovi)
- `.github/workflows/build.yml` – compila tutto e pubblica la release a ogni push

© SNK Projects

## SNK Master

Mastering automatico per il bus master: misura i LUFS come le piattaforme, porta il brano al volume giusto e lo limita senza clip. Glue, tono, larghezza stereo e bassi mono. Preset Streaming, YouTube, Club e Loud.

![SNK Master](docs/snk-master.png)

## SNK Vocal Fx

Effetti creativi per la voce: telefono, radio, megafono e walkie-talkie, chop a tempo sincronizzato col BPM del progetto e tape stop. Per intro, ad-lib e cambi di sezione.

![SNK Vocal Fx](docs/snk-vocal-fx.png)

## SNK Clipper

Clipper morbido con oversampling per 808, batteria e master: alza il volume senza picchi e senza distorsione cattiva. Curva e forma d'onda in tempo reale, preset 808, Drums, Master e Duro.

![SNK Clipper](docs/snk-clipper.png)

## SNK Pitch

Cambia l'altezza della voce di ±12 semitoni mantenendo la durata, con controllo separato delle formanti. Preset ottava giù, demone, chipmunk, hyperpop e altri.

![SNK Pitch](docs/snk-pitch.png)

## SNK Gate & Clean

Pulisce la voce tra una frase e l'altra: gate con lookahead, respiri abbassati invece che tagliati, togli rimbombo e tasto Impara rumore che trova la soglia da solo.

![SNK Gate & Clean](docs/snk-gate-clean.png)
