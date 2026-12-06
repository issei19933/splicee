# Ryvenway Samples

Application Windows gratuite pour **trouver, écouter et glisser des samples dans Cubase**,
à la manière de Splice, mais avec :
- **tes propres dossiers de samples** (bibliothèque locale) ;
- **Freesound.org** : des centaines de milliers de sons gratuits et légaux, sous licence Creative Commons.

Aucun abonnement. L'appli ne va pas chercher le catalogue payant de Splice ni d'un autre service.

## Bibliothèque (tes sons)
- Recherche instantanée par mots (« pad sombre », « cello », « riser »…).
- Le BPM, la tonalité et la catégorie (Kick, Cordes, Pad, FX…) sont déduits des noms de fichiers et de dossiers.
  Exemples : `Dark_Pad_Loop_90bpm_Am.wav` → 90 BPM, A min, boucle ; `BD_Hard_03.wav` → Kick, one-shot.
- Filtres : catégorie, boucles ou one-shots, tonalité, plage de BPM, favoris (clic sur ☆).
- **Glisser-déposer vers Cubase** : attrape une ou plusieurs lignes et lâche-les sur une piste. Les fichiers sont copiés, tes originaux ne bougent pas.
- Écoute auto au clic, avec forme d'onde cliquable. **Espace** = lecture/arrêt, flèches = son suivant. Clic droit = ouvrir le dossier.
- L'analyse tourne en arrière-plan et est gardée en cache : un fichier déjà vu n'est pas relu.

## Freesound (sons gratuits)
- Recherche avec filtres de **licence** (par défaut : seulement les sons utilisables dans ta musique, CC0 et CC-BY), de durée et de tri.
- Clic = écoute de l'aperçu. Double-clic ou **Télécharger** = le son arrive dans ton dossier Freesound et apparaît dans la Bibliothèque, prêt à glisser dans Cubase.
- Chaque téléchargement ajoute une ligne dans `CREDITS.txt` (titre, auteur, licence, lien).

### Les licences, en clair
| Licence | Dans une musique vendue ou éditée ? |
|---|---|
| **CC0** (vert) | Oui, sans condition |
| **CC-BY** (orange) | Oui, **à condition de citer l'auteur** (crédits de la sortie, description YouTube…) : tout est dans `CREDITS.txt` |
| **CC-BY-NC** (rouge) | **Non** : pas d'usage commercial. Les morceaux confiés à ton éditeur ou vendus sont commerciaux |

Je ne suis pas juriste : pour un placement en synchro, vérifie la licence sur la page du son (bouton « Voir sur Freesound »).

## Première configuration (5 minutes)
1. **Réglages > Créer mes identifiants gratuits sur freesound.org** (compte Freesound gratuit, puis formulaire « apply »).
2. Recopie la valeur de la colonne **« Client secret/Api key »** dans **Clé d'API**. La recherche et les aperçus marchent déjà.
3. Pour les **fichiers originaux** (WAV, AIFF… au lieu de l'aperçu MP3 haute qualité) :
   - recopie aussi le **Client ID** ;
   - dans **Adresse de redirection**, mets l'adresse que Freesound t'indique quand tu crées tes identifiants
     pour « utiliser Freesound comme cible de redirection » ;
   - clique **Se connecter**, autorise l'appli dans ton navigateur, puis colle le code affiché et clique **Valider le code**.
     La connexion se renouvelle toute seule.
4. **Réglages > Ajouter un dossier…** pour chacun de tes dossiers de samples.
5. **Sortie audio…** si l'écoute ne sort pas sur la bonne carte son.

Les réglages sont enregistrés dans `%APPDATA%\Ryvenway Samples\`. Ils contiennent ta clé et ta connexion Freesound : ne partage pas ce dossier.

## Compilation (Windows)
Prérequis : **Visual Studio 2022** (« Développement Desktop en C++ »), **CMake 3.22+**, **Git**.

```powershell
git clone --depth 1 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
L'appli : `build\RyvenwaySamples_artefacts\Release\Ryvenway Samples.exe`.

Sur GitHub, `.github/workflows/build.yml` compile et teste tout seul à chaque envoi.
L'appli est téléchargeable dans l'onglet **Actions** (artefact « RyvenwaySamples-Windows »).
Pense à envoyer aussi le dossier `.github` (Windows le masque parfois : crée le fichier depuis GitHub avec
**Add file > Create new file**, nom `.github/workflows/build.yml`).

## Tests
```powershell
cmake -B build -DRYV_BUILD_TESTS=ON
cmake --build build --config Release --target RyvenwaySamplesTests
build\RyvenwaySamplesTests_artefacts\Release\RyvenwaySamplesTests.exe
```
Ils vérifient l'analyse des noms (BPM, tonalité, catégorie), la lecture des réponses Freesound,
les filtres de licence, la sécurité de connexion (PKCE) et l'index local, sans réseau.

## Fichiers
```
Source/Main.cpp              Démarrage de l'appli et fenêtre
Source/MainComponent.*       Onglets, lecteur, glisser-déposer vers Cubase, réglages enregistrés
Source/Panels.*              Onglets Bibliothèque, Freesound et Réglages
Source/SampleIndex.*         Scan des dossiers, analyse des noms, cache, recherche, favoris
Source/FreesoundClient.*     API Freesound v2 : recherche, aperçus, téléchargements, connexion OAuth2
Source/PreviewPlayer.*       Écoute avec forme d'onde
Source/Theme.h               Couleurs Ryvenway
tests/Tests.cpp              Tests
```

## Pistes suivantes
Détection du BPM et de la tonalité par analyse audio (pour les fichiers mal nommés), écoute calée au tempo
du projet, collections, sons similaires (Freesound le permet), autres banques gratuites.

## Licence de JUCE
JUCE 8 : AGPLv3 (code source publié) ou licence commerciale (« Starter » gratuite sous un certain chiffre d'affaires).
Pour un usage personnel ou un dépôt public, l'AGPLv3 convient.
