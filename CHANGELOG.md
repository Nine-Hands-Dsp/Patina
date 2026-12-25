# Patina - historique des modifications

## 1.3.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.3.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.2.0 (25 déc. 2026)
- Presets dans un dossier : Load User Preset, Save User Preset et Preset Folder (clic sur la barre de presets ou clic droit) enregistrent et chargent autant de presets que voulu dans le dossier choisi, sous-dossiers compris. Un dossier par pédale, ou un seul pour toutes les pédales.
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et parcourent les presets d'usine puis ceux du dossier.
- Le menu des presets s'ouvre centré sur la barre.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Les presets utilisateur de la version 1.1.0 et les anciens User 1 à 9 sont repris automatiquement dans ce dossier, avec leur nom.
- La touche SAVE ouvre le menu d'enregistrement.
- Menus communs avec une majuscule à chaque mot.

## 1.1.0 (25 déc. 2026)
- NOISE : 16 bruits au lieu de 14, avec ELECTRIC (buzz de redressement, grésillements de faux contact) et LUNAR LINK (liaison radio lointaine qui respire, bips d'alternat). Deux presets usine qui les utilisent : Lunar Transmission et Faulty Wiring.
- Bypass propre : paramètre Bypass reconnu par REAPER (bouton de contournement de la piste), fondu de 20 ms sans clic et signal contourné retardé de la latence du plugin, donc toujours aligné avec les autres pistes.
- Presets utilisateur en nombre illimité, rangés par nom (les anciens User 1-9 sont repris) : Save (enregistre le preset en cours), Save As New Preset, Delete.
- Preset de démarrage : Set As Startup Preset choisit les réglages d'ouverture des nouvelles instances, Reset Startup Preset revient à Patina Classic.
- Le nom du preset reste affiché quand un réglage bouge, suivi de « * » (au lieu de « Edited »). À la réouverture d'un projet, le nom et l'état modifié sont retrouvés (avant : « Edited » s'affichait à tort).
- Undo / Redo (menu des presets et clic droit) : jusqu'à 200 pas, pour les réglages faits à la souris et les changements de preset ; l'automation du DAW et le MIDI n'entrent pas dans l'historique.
- Clic droit sur un réglage : Set Value (saisie au clavier, Hz / kHz, dB, ms, %) et Reset To Default.
- Pédale d'expression : la course réellement envoyée par la pédale est apprise (0 et 100 % exacts même si elle n'envoie que 2-116), petites zones mortes aux butées ; enregistrée avec le projet.
- Potards sans flou de mouvement.
- Noms des réglages avec une majuscule à chaque mot (ex. « Noise Routing Post », « Wow / Flutter »), menus aussi.
- Interface plus légère : seule la zone du réglage qui bouge est redessinée (avant : toute la fenêtre à chaque mouvement ou survol), utile avec plusieurs fenêtres ouvertes et l'automation.

## 1.0.3 (25 déc. 2026)
- Fréquences affichées en hertz entiers entre 10 Hz et 1 kHz (« 235 Hz » au lieu de « 234.9216 Hz »).

## 1.0.2 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.0.1 (30 nov. 2026)
- Clic droit dans les champs de texte : meme menu que les autres clics droits du plugin, meme taille de fenetre et de police (avant : menu JUCE agrandi par le zoom de l'interface ou sans le design du plugin).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

