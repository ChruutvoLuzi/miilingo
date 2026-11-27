# Miilingo
Language Learning for Nintendo 3DS

Miilingo is a homebrew language course. You answer on the touch screen. On the top screen a parrot teaches at the blackboard of a pixel-art classroom, and your Mii sits at a desk and gives your answers. The touch screen shows the top of that desk, and whatever you can tap lies on it as a sticky note.

## Installation

You need a 3DS with custom firmware. Miilingo comes as two files, and you only need one of them. `Miilingo.cia` puts the app on the HOME Menu, `Miilingo.3dsx` starts from the Homebrew Launcher. Both keep their progress in the same place, so you can switch later.

### On the HOME Menu (`Miilingo.cia`)

You need [FBI](https://github.com/nh-server/FBI-NH) or another title manager on the console.

1. Copy `Miilingo.cia` to your SD card. Any folder will do.
2. Put the card back in the console and open FBI.
3. Choose SD, go to the file, select it and choose Install CIA.
4. Back on the HOME Menu, Miilingo arrives as a wrapped present. Open it once and the icon appears.

To remove the app, delete it in System Settings under Data Management, or in FBI under Titles.

### In the Homebrew Launcher (`Miilingo.3dsx`)

1. Copy `Miilingo.3dsx` to the `3ds` folder on your SD card.
2. Put the card back in the console and open the Homebrew Launcher.
3. Start Miilingo from the list.

### On a PC

You can also try Miilingo with the [Azahar](https://azahar-emu.org) emulator. Choose File > Load File and pick `Miilingo.3dsx`. To get it into Azahar's game list instead, choose File > Install CIA and pick `Miilingo.cia`.

The `.cia` has been tested on a real 3DS. The `.3dsx` has so far only been run in Azahar, and installing the `.cia` in Azahar has not been tried.

### Sound

The parrot reads every word and sentence aloud, and Y repeats the last one. Like every homebrew app with sound, Miilingo needs the console's sound firmware as the file `3ds/dspfirm.cdc` on the SD card. Many setups already have it. If the course list says that the file is missing, create it with the DSP1 homebrew app.

In Azahar the file goes into the emulated SD card, which on Windows is `%APPDATA%\Azahar\sdmc\3ds`. A placeholder file of that name is enough there, because Azahar does not use its contents.

## Courses

The app runs in English or German and teaches English, German, Italian and French. You can take any of the four except the one the app is set to. On first start the app follows your console's language, and you can switch it on the course list.

Each course has 24 units of ten words and fifteen sentences. Units are grouped by level, and the board above the unit list shows the level of the page you are on. All 24 units are A1 for now. Every unit is a situation, such as saying hello, ordering in a café, shopping, asking the way, making plans, the weather or travelling. A unit mixes nouns with verb forms such as "I have" and small words such as "and" or "not". Its sentences are made of the words from that unit and the ones before it, with at most one new word.

A unit has three lessons. The first two teach five words each, the third reviews all ten and adds five of the sentences, picked at random. When a unit is finished the next one of its level unlocks, and the finished unit turns into a practice round that favours the words you got wrong most often.

The blue note with the crossed arrows on the unit list starts a mixed round. It asks ten words picked at random from every lesson you have finished in that course, and adds sentences from the units you have completed. The note stays faded until you have finished your first lesson.

## Exercises

- Multiple choice in both directions
- Matching five pairs
- Building a sentence from word tiles
- Typing a word with the 3DS keyboard. Missing accents and wrong capitals still count, and the app shows the correct spelling.

A note turns green when the answer is right and red when it is wrong. In the matching exercise the yellow notes are in the app's language and the blue ones in the language you are learning.

A new word is not shown to you first. You meet it as a question, and if you guess wrong the board gives the answer. A wrong answer comes back at the end of the lesson until you get it right. Finished lessons give XP and keep a day streak going.

## Controls

Everything works by touch. The buttons are shortcuts:

| Button | What it does |
| --- | --- |
| Any button or a tap on the start screen | Open the course list |
| A | Continue, check an answer, open the keyboard |
| Y | Hear the word or sentence again |
| B or START in a lesson | Ask whether to quit the lesson |
| B in the unit list | Back to the course list |
| L / R or D-pad left / right | Previous or next page of units |
| X in the unit list | Start a mixed round |
| SELECT on the course list | Open the settings |
| B or SELECT in the settings | Back to the course list |
| START on the course list | Quit to the HOME Menu or the Homebrew Launcher, wherever you started the app |

## Settings

The note with the gear wheel on the course list opens the settings. There are two switches, and both are saved with your progress.

- Read aloud: turn it off and the parrot stops speaking the words and sentences. The note is faded when the console has no sound for homebrew (see Sound above).
- Typing exercises: turn it off and the lessons ask for those words as multiple choice, so you never need the keyboard.

## Your Mii and the parrot

The app opens on the blackboard alone. When you press a button or tap the note, the view widens to the classroom and your Mii and the parrot slide in.

The parrot chalks every question on the blackboard. Your Mii says nothing until you have answered, then repeats your answer in a speech bubble. The parrot nods when it is right and shakes its head when it is wrong, and after a wrong answer the correct one goes up on the board. With the 3D slider up, the wall, the board, the characters and the bubble sit at different depths.

The Mii is the one set as your personal Mii on the console. To show it, Miilingo needs Wi-Fi the first time you start the app and again whenever you change the Mii's look. It asks a render server (`mii-unsecure.ariankordi.net`, the one [mii-transfer-3ds](https://github.com/jamesrhg/mii-transfer-ctr) uses) for a picture and keeps that picture on the SD card.

The request goes out over plain HTTP. Before sending the Mii data, Miilingo blanks the Mii's name, the creator's name, the console ID and the MAC address, so the server only receives the appearance. Without Wi-Fi you get a simple drawn figure in your Mii's colours.

## Your progress

The app saves your progress to `sdmc:/3ds/Miilingo/save.bin`. Copy that file to keep a backup or to move your progress to another SD card. Deleting it starts you from zero.

## Planned

- Voice recognition for speaking exercises
- A notice on screen when your Mii's picture is missing because the console had no internet the first time

## Credits

The fonts are [Nunito](https://github.com/googlefonts/nunito) and, on the blackboard and the sticky notes, [Caveat Brush](https://fonts.google.com/specimen/Caveat+Brush). Both are used under the SIL Open Font License.

Nine of the sentences come from [Tatoeba](https://tatoeba.org) and are used under [CC BY 2.0 FR](https://creativecommons.org/licenses/by/2.0/fr/). The unit files in `romfs/units` give the Tatoeba number and the author of each one.

The voices are made with [Piper](https://github.com/OHF-Voice/piper1-gpl). The French voice is built on the SIWIS French Speech Synthesis Database (CC BY 4.0), the German one on Thorsten Müller's voice dataset.
