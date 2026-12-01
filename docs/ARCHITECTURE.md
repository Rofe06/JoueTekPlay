# Architecture de JoueTekPlay

Document de conception de l'application. Il fixe le découpage en modules, le
modèle de threads et la façon dont les threads communiquent. Les détails du
protocole MIDI de la Joué Play sont dans [PROTOCOL.md](PROTOCOL.md).

> État au 2026-12-01 : `JoueDevice`, la détection des pads (`PadDetector`,
> `PadProtocol`) et une première `UI` (`MainComponent`) existent. Le reste
> décrit la cible ; chaque module renvoie au ticket qui l'implémente.

## 1. Vue d'ensemble

Le chemin principal de l'application va de l'appui sur le pad au son :

```
Joué Play ──USB MIDI──▶ JoueDevice ──▶ JoueDecoder ──file──▶ AudioEngine ──▶ carte son
                                            │                 ├─ Looper (enregistre / rejoue)
                                            │                 ├─ InstrumentEngine (voix)
                                            ▼                 └─ Mixer (volumes, effets)
                                           UI ◀──── Project (modèle, sauvegarde, export)
```

Deux principes guident tout le reste :

1. **Le thread audio ne doit jamais attendre.** Ni allocation, ni verrou, ni
   entrée/sortie. Tout ce dont il a besoin est préparé ailleurs et lui est
   transmis par des files sans verrou.
2. **Chaque donnée a un seul thread propriétaire.** Les autres threads n'y
   touchent pas directement : ils envoient des messages.

## 2. Modules

| Module | Dossier | Rôle | Thread(s) | Ticket |
|---|---|---|---|---|
| `JoueDevice` | `src/midi/` | Connexion MIDI à la Joué Play (ports `Joue Play` et `Joue Edit`), hot-plug, mode manuel pour d'autres contrôleurs | UI (pilotage), MIDI (réception) | #12 ✅ |
| `JoueDecoder` | `src/midi/` | Traduit le MIDI brut en événements typés (`NoteOn`, `NoteOff`, `Pressure`, `PitchBend`, `PadChanged`, `Unknown`), mappe note → zone selon le pad actif. Contient `PadDetector` | MIDI | #13, #14 (détection ✅) |
| `InstrumentEngine` | `src/audio/` | Instruments jouables : sampler multi-échantillons, synthé soustractif. Pool de voix préalloué, vol de voix | Audio (rendu), chargeur (chargement des samples) | #16, #17, #11 |
| `Looper` | `src/looper/` | Horloge à l'échantillon, tempo, métronome ; 4 pistes MIDI de 1 à 32 mesures : record, overdub, undo, quantification | Audio | #18, #19 |
| `Mixer` | `src/audio/` | Par piste : volume, pan, mute, solo, filtre, vumètre. Sends réverb / delay, limiteur général | Audio (traitement), UI (réglages) | #21 |
| `UI` | `src/ui/` | Fenêtre, visualisation du pad, looper, mixeur, réglages audio/MIDI | UI | #20 |
| `Project` | `src/project/` | Modèle du projet (tempo, pistes, notes, instruments, mixeur), sauvegarde JSON versionnée, autosave, export WAV / MIDI | UI, chargeur | #22, #23 |

Deux éléments transverses complètent ces modules :

- **`AudioEngine`** (`src/audio/`) : le callback audio. Il ne contient pas de
  logique métier : il vide les files, fait avancer l'horloge et appelle
  `Looper`, `InstrumentEngine` et `Mixer` dans l'ordre (voir §5). Il peut aussi
  tourner sans carte son, ce qui sert à l'export hors temps réel (#23) et aux
  tests.
- **`core`** (`src/core/`) : types partagés sans dépendance métier
  (`SpscQueue`, `JoueEvent`, `Command`, `Notification`).

### Règles de dépendance

```
ui ──▶ project ──▶ looper ──▶ core
 │        │                    ▲
 │        └──▶ audio ──────────┤
 └──────────▶ midi ────────────┘
```

- `midi` ne connaît pas `audio`, et inversement : ils ne partagent que les
  types de `core` (`JoueEvent`, `SpscQueue`).
- Aucun module ne dépend de `ui`. L'UI observe (listeners, polling) et envoie
  des commandes.
- Les parties pures (`PadProtocol`, `JoueDeviceMatcher`, mapping note → zone,
  logique du looper, sérialisation du projet) ne dépendent d'aucun
  périphérique et sont testées unitairement dans `tests/`.

### Qui possède quoi

Aujourd'hui `MainComponent` possède `AudioDeviceManager`, `JoueDevice` et
`PadDetector`. Quand le moteur audio arrive (#15), ces objets passent dans un
**`AppController`** possédé par `JoueTekPlayApplication`. La fenêtre reçoit une
référence : fermer ou reconstruire l'UI ne coupe ni le MIDI ni l'audio.

Ordre de construction (l'inverse à la destruction) : `Project` →
`AudioEngine` → `JoueDecoder` → `JoueDevice` → `AudioDeviceManager` → UI. Un
objet qui reçoit des appels d'un autre thread est construit avant et détruit
après l'objet qui l'appelle (comme `PadDetector` avant `JoueDevice` aujourd'hui).

## 3. Diagramme de classes

```mermaid
classDiagram
    direction LR

    class AppController {
        +AudioDeviceManager deviceManager
        +JoueDevice device
        +JoueDecoder decoder
        +AudioEngine engine
        +Project project
        +InstrumentLoader loader
    }

    class JoueDevice {
        +start()
        +selectAutomatic()
        +selectManual(MidiDeviceInfo)
        +getStatus() Status
        -handleIncomingMidiMessage()
    }
    class Receiver {
        <<interface>>
        +handleMidi(Port, MidiMessage)
    }
    class JoueDecoder {
        -atomic~PadType~ activePad
        +handleMidi(Port, MidiMessage)
        +decode(MidiMessage) JoueEvent
    }
    class PadDetector {
        +getState() State
        +selectManually(PadType)
        +setAutoDetect(bool)
        +boardChanged(bool, bool)
    }
    class PadProtocol {
        <<namespace>>
        +parsePadNotification()
        +padTypeFromId()
        +padTypeFromChannel()
    }

    class SpscQueue~T~ {
        -AbstractFifo fifo
        -array~T~ buffer
        +push(T) bool
        +popAll(fn) int
    }

    class AudioEngine {
        +prepare(sampleRate, maxBlock)
        +process(AudioBuffer)
        -drainCommands()
        -drainMidiEvents()
    }
    class InstrumentEngine {
        -Instrument* instruments[5]
        +handle(track, JoueEvent, offset)
        +render(track, buffer)
    }
    class Instrument {
        <<abstract>>
        +noteOn()
        +noteOff()
        +setPressure()
        +setPitchBend()
        +render(buffer)
    }
    class Sampler
    class Synth
    class Voice
    class Looper {
        +Clock clock
        +LoopTrack tracks[4]
        +record(JoueEvent, position)
        +collect(track, range, out)
    }
    class Clock {
        +advance(numSamples)
        +getPosition()
    }
    class LoopTrack {
        -array~LoopEvent~ events
        +undoLastTake()
    }
    class Mixer {
        -ChannelStrip strips[5]
        -Reverb reverb
        -Delay delay
        -Limiter limiter
        +process(trackBuffers, output)
    }
    class MixerParameters {
        +atomic~float~ gain, pan
        +atomic~bool~ mute, solo
    }

    class Project {
        +tempo, tracks, mixer
        +save(File)
        +load(File)
        +apply(Notification)
    }
    class MainComponent

    AppController *-- JoueDevice
    AppController *-- JoueDecoder
    AppController *-- AudioEngine
    AppController *-- Project
    JoueDevice --> Receiver : MIDI thread
    Receiver <|.. JoueDecoder
    JoueDecoder *-- PadDetector
    PadDetector ..> PadProtocol
    JoueDecoder --> SpscQueue : midiToAudio
    AudioEngine --> SpscQueue : pop
    AudioEngine *-- Looper
    AudioEngine *-- InstrumentEngine
    AudioEngine *-- Mixer
    Looper *-- Clock
    Looper *-- LoopTrack
    InstrumentEngine o-- Instrument
    Instrument <|-- Sampler
    Instrument <|-- Synth
    Sampler *-- Voice
    Synth *-- Voice
    Mixer --> MixerParameters : lit
    MainComponent --> AppController
    MainComponent --> MixerParameters : écrit
    Project ..> AudioEngine : Command
```

`InstrumentEngine` a 5 emplacements d'instrument : les 4 pistes du looper et
le jeu en direct. Le `Mixer` a une tranche (`ChannelStrip`) par emplacement.

## 4. Modèle de threads

| Thread | Créé par | Contient | Peut | Ne doit pas |
|---|---|---|---|---|
| **UI** (message thread JUCE) | JUCE | `UI`, `Project`, pilotage de `JoueDevice`, réglages, listeners | Allouer, verrouiller, faire des E/S courtes, notifier des listeners | Bloquer longtemps (chargement de samples, export) |
| **MIDI** | Pilote MIDI de l'OS (thread ALSA de JUCE, thread CoreMIDI, callback WinMM/WinRT) | `JoueDevice::handleIncomingMidiMessage`, `JoueDecoder`, `PadDetector::handleMidi` | Pousser dans une file, `triggerAsyncUpdate()` | Bloquer, faire des E/S, prendre un verrou que le thread audio prend |
| **Audio** (temps réel) | Pilote audio, via `AudioDeviceManager` | `AudioEngine`, `Looper`, `InstrumentEngine`, `Mixer` | Calculer, lire et écrire dans la mémoire préallouée, `push` / `pop` sur les files, atomiques | Voir règles ci-dessous |
| **Chargeur** (`juce::ThreadPool`, 1 thread) | `AppController` | Lecture WAV/FLAC, construction d'instruments, sauvegarde, export | Tout, y compris des E/S longues | Toucher aux objets du thread audio |

### Règles du thread audio

Le callback a `bufferSize / sampleRate` secondes pour rendre son bloc
(2,7 ms pour 128 échantillons à 48 kHz). Un dépassement s'entend (clic). Dans
tout le code appelé depuis `AudioEngine::process()` :

- **Zéro allocation** : pas de `new`/`delete`, `malloc`, `std::vector::push_back`
  au-delà de la capacité réservée, `std::function` qui capture, `juce::String`,
  `juce::MidiMessage` SysEx, `juce::var`. Tous les buffers (voix, buffers de
  piste, événements du looper) sont alloués dans `prepare()`, appelé hors du
  thread audio.
- **Zéro verrou** : pas de `std::mutex`, `CriticalSection`, `SpinLock`, ni
  d'appel qui en prend un en interne (`MessageManager`,
  `AsyncUpdater::triggerAsyncUpdate`, `juce::MidiMessageCollector`).
- **Zéro E/S ni appel système** : pas de fichier, de log, de `DBG`, de
  `Thread::sleep`.
- **Libération différée** : un objet remplacé (instrument, contenu de piste
  chargé depuis un projet) n'est pas détruit sur le thread audio. Son pointeur
  est renvoyé au thread UI par une file (§5.3), qui le détruit.

Ces règles seront vérifiées dans la CI par RealtimeSanitizer (Clang ≥ 20,
`-fsanitize=realtime`, `process()` marqué `[[clang::nonblocking]]`) quand le
moteur audio existera.

### Le thread MIDI est un producteur unique

`juce::AbstractFifo` n'est sûr qu'avec un seul producteur et un seul
consommateur. Les deux ports de la carte peuvent être servis par deux threads
différents selon l'OS. Donc :

- seul le port `main` (notes, CC, pitch bend) produit dans `midiToAudio` et
  `midiToUi` ;
- le port `edit` (SysEx) ne va qu'à `PadDetector`, qui passe par le thread UI.

`PadDetector` utilise aujourd'hui un `SpinLock` entre le thread MIDI et le
thread UI pour la notification de pad. C'est acceptable car le thread audio
n'y participe pas ; il pourra passer sur une `SpscQueue` avec #13.

## 5. Communication entre threads

### 5.1 Les canaux

```mermaid
flowchart LR
    MIDI["Thread MIDI<br/>JoueDecoder"]
    AUDIO["Thread audio<br/>AudioEngine"]
    UI["Thread UI<br/>UI + Project"]
    LOAD["Thread chargeur"]

    MIDI -- "midiToAudio<br/>SpscQueue#lt;JoueEvent#gt;" --> AUDIO
    MIDI -- "midiToUi<br/>SpscQueue#lt;JoueEvent#gt;" --> UI
    MIDI -- "PadChanged<br/>AsyncUpdater" --> UI
    UI -- "uiToAudio<br/>SpscQueue#lt;Command#gt;" --> AUDIO
    UI -. "paramètres continus<br/>std::atomic" .-> AUDIO
    AUDIO -- "audioToUi<br/>SpscQueue#lt;Notification#gt;" --> UI
    AUDIO -- "garbage<br/>SpscQueue#lt;Disposable#gt;" --> UI
    AUDIO -. "vumètres, position<br/>std::atomic" .-> UI
    UI -- "tâche" --> LOAD
    LOAD -- "callAsync (résultat)" --> UI
```

| Canal | Producteur → consommateur | Contenu | Capacité | Si pleine |
|---|---|---|---|---|
| `midiToAudio` | MIDI → audio | `JoueEvent` | 1024 | Événement perdu, compteur `droppedMidiEvents` incrémenté (affiché en debug) |
| `midiToUi` | MIDI → UI | `JoueEvent` (visualisation du pad) | 256 | Événement perdu, sans conséquence (affichage seulement) |
| `uiToAudio` | UI → audio | `Command` : transport, looper, changement d'instrument, chargement de piste | 256 | `push` renvoie `false` : l'UI garde la commande et la renvoie au tick suivant. Une commande n'est jamais perdue |
| `audioToUi` | audio → UI | `Notification` : note enregistrée, prise terminée, mesure jouée, débordement | 4096 | Perdue, drapeau `notificationsOverflowed` levé ; l'UI resynchronise le `Project` |
| `garbage` | audio → UI | Pointeurs à détruire (`Instrument*`, contenu de piste) | 64 | Ne doit pas arriver : un remplacement n'est envoyé que si une place est libre (`jassert`) |
| Atomiques | UI → audio | `MixerParameters` (gain, pan, mute, solo, filtre, sends), tempo | — | — |
| Atomiques | audio → UI | Niveaux de vumètre, position de lecture, état du looper | — | — |

L'UI vide ses files dans un `juce::Timer` à 60 Hz. Le thread audio ne
réveille jamais l'UI : c'est l'UI qui vient lire.

Les paramètres continus (volume, pan…) ne passent pas par une file : seule la
dernière valeur compte. Le thread audio lit l'atomique une fois par bloc et
l'applique avec `juce::SmoothedValue` pour éviter les clics.

### 5.2 `SpscQueue` : file sans verrou sur `juce::AbstractFifo`

```cpp
// src/core/SpscQueue.h
template <typename T, int Capacity>
class SpscQueue
{
    static_assert (std::is_trivially_copyable_v<T>, "copiée par valeur, sans allocation");

public:
    /** Producteur uniquement. Renvoie false si la file est pleine. */
    bool push (const T& item) noexcept
    {
        auto scope = fifo.write (1);

        if (scope.blockSize1 + scope.blockSize2 == 0)
            return false;

        scope.forEach ([&] (int index) { buffer[(size_t) index] = item; });
        return true;
    }

    /** Consommateur uniquement. Appelle fn sur chaque élément, dans l'ordre. */
    template <typename Fn>
    int popAll (Fn&& fn) noexcept
    {
        auto scope = fifo.read (fifo.getNumReady());
        scope.forEach ([&] (int index) { fn (buffer[(size_t) index]); });
        return scope.blockSize1 + scope.blockSize2;
    }

private:
    juce::AbstractFifo fifo { Capacity + 1 };   // AbstractFifo garde une case vide
    std::array<T, Capacity + 1> buffer {};
};
```

Les éléments sont des types simples copiés par valeur :

```cpp
// src/core/JoueEvent.h
struct JoueEvent
{
    enum class Type : uint8_t { noteOn, noteOff, pressure, pitchBend, padChanged, unknown };

    Type type = Type::unknown;
    uint8_t channel = 0;     // 1-16
    uint8_t note = 0;
    uint8_t zone = 0;        // zone du pad actif (#13)
    float value = 0.0f;      // vélocité, pression ou bend, normalisé
    double timeMs = 0.0;     // Time::getMillisecondCounterHiRes() à la réception
};
```

`Command` et `Notification` suivent le même modèle : une énumération de type
et une petite union de champs, avec au plus un pointeur brut quand un objet
change de propriétaire.

### 5.3 Remplacer un objet sans allouer ni libérer sur le thread audio

Utilisé pour changer d'instrument et pour charger le contenu d'une piste
depuis un projet :

1. Le thread chargeur construit le nouvel objet (lecture des samples, etc.).
2. Le thread UI reçoit l'objet prêt et envoie `Command { setInstrument, slot, ptr }`
   sur `uiToAudio`.
3. Le thread audio, au début du bloc suivant, échange les pointeurs et pousse
   l'ancien dans `garbage`.
4. Le thread UI vide `garbage` et détruit l'ancien objet.

Les voix en cours sur l'ancien instrument sont coupées par un fondu de
quelques millisecondes au moment de l'échange.

### 5.4 Les notes enregistrées par le looper

Le looper enregistre dans ses propres tableaux préalloués (thread audio). Pour
que le `Project` (thread UI) puisse sauvegarder, chaque note enregistrée est
aussi envoyée sur `audioToUi`. Le `Project` garde ainsi une copie à jour, sans
jamais lire la mémoire du thread audio. Au chargement d'un projet, le chemin
inverse s'applique (§5.3).

## 6. Diagrammes de séquence

### 6.1 Appui sur le pad → son

```mermaid
sequenceDiagram
    autonumber
    participant Board as Joué Play
    participant Dev as JoueDevice
    participant Dec as JoueDecoder
    participant Q as midiToAudio
    participant UIQ as midiToUi
    participant Eng as AudioEngine
    participant Loop as Looper
    participant Inst as InstrumentEngine
    participant Mix as Mixer
    participant Out as Carte son
    participant UI as UI

    Board->>Dev: USB MIDI : Note On (canal 12, note 60, vél. 100)
    Note over Dev,UIQ: thread MIDI
    Dev->>Dec: handleMidi(Port::main, msg)
    Dec->>Dec: decode() → JoueEvent{noteOn, zone, 0.79}
    Dec->>Q: push(event)
    Dec->>UIQ: push(event)

    Note over Eng,Out: thread audio, bloc suivant (≤ 1 buffer d'attente)
    Out->>Eng: audioDeviceIOCallbackWithContext(output, n)
    Eng->>Eng: drainCommands() (uiToAudio)
    Eng->>Q: popAll()
    Q-->>Eng: event
    opt piste armée en enregistrement
        Eng->>Loop: record(event, clock.position)
    end
    Eng->>Inst: handle(slotDirect, event, offset)
    Inst->>Inst: prend une voix libre du pool (sinon vol de la plus ancienne)
    Eng->>Loop: collect(pistes, [pos, pos + n))
    Loop-->>Eng: notes des boucles à rejouer
    Eng->>Inst: handle(slotPiste, note, offset)
    Eng->>Inst: render(buffers de piste)
    Eng->>Mix: process(buffers de piste, output)
    Mix-->>Out: bloc audio rendu
    Out->>Out: DAC → haut-parleurs

    Note over UI: thread UI, timer 60 Hz
    UI->>UIQ: popAll()
    UIQ-->>UI: event
    UI->>UI: allume la zone touchée sur la vue du pad
```

Les Note Off, la pression et le pitch bend suivent le même chemin ;
l'instrument les applique à la voix déjà active pour cette note.

### 6.2 Changement de pad → nouvel instrument

```mermaid
sequenceDiagram
    autonumber
    participant Board as Joué Play
    participant PD as PadDetector
    participant UI as UI / AppController
    participant Load as Thread chargeur
    participant Eng as AudioEngine

    Board->>PD: SysEx sur Joue Edit (IFO23_25031600)
    Note over PD: thread MIDI
    PD->>PD: parsePadNotification(), triggerAsyncUpdate()
    PD->>UI: padChanged(Drum)  [thread UI]
    UI->>Load: charger l'instrument par défaut du pad
    Load->>Load: lit les samples, construit Sampler
    Load->>UI: callAsync(instrument prêt)
    UI->>Eng: uiToAudio.push(setInstrument, slotDirect, ptr)
    Note over Eng: bloc suivant
    Eng->>Eng: échange les pointeurs, fondu des voix de l'ancien
    Eng->>UI: garbage.push(ancien)
    UI->>UI: delete ancien
```

## 7. Latence

Budget visé entre l'appui et le son : **moins de 10 ms**.

| Étape | Ordre de grandeur |
|---|---|
| Joué Play → USB → pilote MIDI | ~1 ms |
| Thread MIDI → `midiToAudio` | < 0,1 ms |
| Attente du prochain bloc audio | 0 à 1 buffer (0 à 2,7 ms à 128 éch. / 48 kHz) |
| Rendu du bloc | 1 buffer (2,7 ms) |
| Buffer de sortie du pilote | 1 à 2 buffers selon l'OS (ASIO, CoreAudio, JACK/ALSA) |

Dans une première version, un événement est joué au début du bloc qui le
reçoit (gigue d'au plus un buffer). Le champ `JoueEvent::timeMs` permet de le
placer plus tard à l'échantillon près dans le bloc, comme le fait
`juce::MidiMessageCollector`, mais sans son verrou. La mesure réelle se fait
dans #25.

## 8. Arborescence cible

```
src/
├── Main.cpp
├── AppController.{h,cpp}
├── core/      SpscQueue.h, JoueEvent.h, Command.h, Notification.h
├── midi/      JoueDevice, JoueDeviceMatcher, PadProtocol, PadDetector, JoueDecoder
├── audio/     AudioEngine, InstrumentEngine, Instrument, Sampler, Synth, Voice, Mixer, effets
├── looper/    Clock, Metronome, Looper, LoopTrack
├── project/   Project, ProjectSerializer, Exporter
└── ui/        MainComponent, PadView, LooperView, MixerView, SettingsPanel
```
