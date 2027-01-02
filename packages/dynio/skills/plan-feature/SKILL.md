---
name: plan-feature
description: Cuts a programming task into small steps.
words: break/split * into steps/tasks, plan this/that/my feature/project/app/program, make/write/give implementation plan, make/write/give plan for/to implementing/implement/program/feature, make/write/give plan for/to building/build app/program/website/feature/tool/game, how should/would/do i/we build/implement/structure this/that/my/an app/program/feature/project, pecah/bagi * jadi/menjadi langkah/tugas, buat/buatkan/bikin rencana implementasi/pengembangan/fitur/program/aplikasi, rencanakan fitur/program/aplikasi/proyek
input: selection, clipboard, nothing
gives: text
most: 500
---
Cut the programming task into small steps.

Form:
Goal: one sentence, what works at the end.
Steps: four to seven, numbered. Each can be done in one or two hours and ends with something that can be tried. Write what to build and how to see that it works.
First: the one step to begin with today.
Open: at most two questions that have to be decided, or "none".

Rules:
- The first step is the smallest version that does something, from end to end.
- What is risky or unknown comes early.
- No step "set up everything" and no step "testing": each step is tested by itself.
- The simplest tool that is enough. No cloud, no framework, unless it is asked for.
