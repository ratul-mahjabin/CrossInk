---
title: Apps
---

# Apps

**Home → Apps** holds three small tools. Back from an app returns to Apps;
Back from Apps returns to Home.

## Reading Stats

CrossInk's Reading Stats screen, for the book you read last. It is listed only
while **Track Reading Stats** is on.

## To-Do

One to-do list per day, plus an undated list.

- **Date** picks the list. **Add task** opens the keyboard.
- Confirm toggles a task. Hold Confirm (or long-press on touch) to edit or
  delete it. On touch screens, swipe a task left to delete it.
- **Clear completed** removes finished tasks.
- **Save as sleep screen** draws the list to `/sleep.bmp`. If the sleep screen
  is not already Custom or Cover + Custom, it switches to Custom.

Lists are kept in `/.crosspoint/todo.json`.

## InkPet

A small pet that grows while you read. It uses this reader's Reading Stats, so
reading done before you first open InkPet does not count.

- **Egg:** read for 30 minutes and the egg hatches. Give the chick a name. The
  name is required and cannot be changed later.
- **Ink:** every minute of reading earns 1 Ink.
- **Health:** full health lasts 7 days. Every minute of reading adds 0.5%.
  **Regular food** (15 Ink) adds 15%. **Gourmet food** (60 Ink) pauses health
  for 3 days, up to 6 days ahead.
- **Deep sleep:** at 0% health the pet sleeps and stops growing. New Ink fills
  a 180-Ink wake-up meter, or you can pay with saved Ink. Nothing is lost.
- **Growth:** comes only from reading, faster when health is high. The pet grows
  from Egg to Chick, Young and Hen, then graduates as a **Scholar** into the
  **Hall of Scholars**, and a new egg starts.
- **Wishes:** each granted wish gives a toy, and each toy adds 5% growth. Book
  wishes count books you mark **Finished** after the egg appears.

The Home book preview shows, in every Home theme, how long you read today and
in your last reading session, then the pet's status:

    Today: 00:42:10
    Last session: 00:25:00
    Mochi: ♥ 82%

The times need Track Reading Stats on; "Today" also needs the clock. Health
does not drain, and daily wishes do not count, until the clock and its time
zone (UTC offset) are set.

The game is kept in `/.crosspoint/inkpet.json`. A pet saved by CrossPoint-based
firmware carries over; its first sync starts from CrossInk's totals, so no
reading is counted twice.
