# LifeLine

**Smart ER triage: always the right patient next.**

LifeLine is a web app that orders emergency-room patients by severity *and* waiting time. It uses a min-heap priority queue with automatic aging, so critical cases are seen first and low-urgency patients are never forgotten.

It runs entirely in the browser: no server, no install, no login.

Built by **Zahraa Hamid** for the Data Structures course, Department of Applied Information Systems, College of Excellence, University of Baghdad. Supervised by Dr. Amer Al-Mahdawi.

---

## The problem

In many emergency rooms, the order of patients depends on arrival time or manual judgement. That causes two failures:

- A critical patient can wait behind someone with a minor complaint.
- If only severity counts, low-urgency patients can wait forever (starvation).

The queue also never stops changing: patients deteriorate, new ones arrive, and sometimes a whole group arrives at once.

## The solution

LifeLine keeps the waiting patients in a **min-heap** and always calls the one at the root. Every change (new patient, deterioration, removal, mass arrival) updates the order instantly.

### Features

- **Register patients** with a name and a condition. The severity level (ESI 1 to 5) is suggested automatically from the condition and can be changed by hand.
- **Call next patient** moves the top of the queue to the *Treated* list (keyboard shortcut: `N`).
- **Re-classify or remove** any waiting patient at any time; the queue re-orders immediately.
- **Automatic aging**: a patient who waits past their target time is flagged and moves forward.
- **Critical alert**: an ESI 1 patient triggers a banner and an optional alarm sound.
- **Batch arrival** (+10 / +50 patients) simulates a mass-casualty event and reports how many swaps the heap needed.
- **Heap view** shows the real heap as a tree and as an array, with the priority key of every patient.
- Search and filter by ESI level.

## How it works

### Severity levels (ESI)

| Level | Meaning | Example |
|---|---|---|
| ESI 1 | Critical | Cardiac arrest, severe bleeding |
| ESI 2 | Emergent | Chest pain, stroke symptoms |
| ESI 3 | Urgent | Abdominal pain, high fever |
| ESI 4 | Less urgent | Ankle sprain, deep cut |
| ESI 5 | Non-urgent | Sore throat, prescription refill |

### Priority key

Each patient gets a composite key, compared left to right:

```
key = (tier, deadline, seq)
```

- **tier**: `0` for ESI 1, `1` for everyone else. Critical patients always go first.
- **deadline**: arrival time + the target wait of the patient's level. The longer someone waits, the closer their deadline gets relative to newer arrivals, which is what makes aging work.
- **seq**: arrival counter, used to break ties fairly.

### Data structures

- **Min-heap** (array based) on the key above. The root is always the next patient.
- **Hash map** from patient ID to heap index, so removing or re-classifying a patient does not scan the queue.
- **Floyd's heap construction** loads a whole batch in linear time. The batch button shows its swap count next to the cost of inserting the same patients one by one (in our tests, roughly 35 to 45% fewer swaps).

### Complexity

| Operation | Cost |
|---|---|
| Register patient (push) | O(log n) |
| See next patient (peek) | O(1) |
| Call next patient (pop) | O(log n) |
| Remove / re-classify | O(log n) |
| Batch of n patients (Floyd) | O(n) |

## Run it

**Online:** open the published page (see the repository description for the link).

**Locally:** download the repository and open `index.html` in any modern browser. Nothing else is needed.

**Host it yourself:** `index.html` is a single static file. Any static host works (GitHub Pages, Netlify, etc.).

## Project structure

```
index.html        the complete app (UI + heap engine in JavaScript)
cpp-reference/    original C++ implementation of the same algorithms
README.md
```

`cpp-reference/` is the original academic implementation (`triage.h` holds the heap, `main.cpp` a small HTTP server). It is kept as a reference and is **not** needed to run the web app. To build it: `g++ -std=c++17 main.cpp -o server -pthread`, then open `http://localhost:8080`.

## Built with

- **Frontend:** plain HTML, CSS and JavaScript. No frameworks, no build step, no external dependencies besides Google Fonts.
- **Algorithms:** designed and first implemented in C++ for the Data Structures course.
- **AI assistance:** Claude (Anthropic) was used to port the engine from C++ to browser JavaScript, to add the batch comparison and reset features, and to test that the heap property and the call order stay correct over thousands of random operations.

## Notes and limitations

- Target waits are in **seconds** so aging is visible during a live demo. A real deployment would use minutes.
- The automatic severity suggestion is simple keyword matching. It is decision support only; the nurse or doctor makes the final triage decision.
- This is a demo. State is kept in the browser session only (`sessionStorage`) and is never sent anywhere. There is no real patient data, no login and no database.
- Possible next steps: persistent storage, staff accounts, a multi-screen waiting-room display, and integration with a hospital information system.
