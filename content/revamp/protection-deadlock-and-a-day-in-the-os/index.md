---
title: "Protection, Deadlock and a Day in the Life of the OS"
slug: "protection-deadlock-and-a-day-in-the-os"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the operating system decides which program may touch which file or device, what happens when programs wait for each other in a circle, how the parts of the system stack up in layers, and one ordinary minute on a phone traced through all of it."
tags: [how-computers-work, operating-systems, permissions, protection, deadlock, beginners]
series: "how-computers-work"
series_order: 21
teaches: [hcw-permissions, hcw-file-permissions, hcw-app-permissions, hcw-rooting-and-jailbreaking, hcw-deadlock, hcw-deadlock-prevention-by-ordering, hcw-deadlock-detection, hcw-os-layers, hcw-common-operating-systems, hcw-linux-kernel-and-distributions, hcw-os-day-in-the-life]
mentions: [virtual-memory, system-call, user-mode, kernel-mode, thrashing, device-driver, interrupt, dma, context-switch, time-slice, process-states]
prerequisites: [files-system-calls-and-devices]
merged_from: []
---

A phone holds apps written by hundreds of different companies, and you trust very few of them completely. The torch app, the game you installed last week and your banking app all run on the same processor and keep their data in the same memory chips and on the same storage. Something has to stop the game from reading your bank details, and something has to sort things out when two apps both want the microphone at the same moment.

That something is the operating system. The two previous chapters, [What an Operating System Does](/what-an-operating-system-does) and [Files, System Calls, Drivers and Many Cores](/files-system-calls-and-devices), took its parts one at a time: processes and the scheduler, virtual memory, files, system calls, drivers and interrupts. This chapter adds the last two jobs, protecting programs from each other and untangling programs that wait for each other, then stacks all the parts into one picture and follows a single minute on a phone through every one of them.

## Permissions and protection {#protection}

The first line of defence is one you have already met. [Virtual memory](/what-an-operating-system-does) gives every process its own private set of addresses, and the processor translates those addresses into real memory locations using tables that only the operating system can change. A game simply has no address that leads into the banking app's memory. It cannot even name the bytes it would like to steal.

Memory is only part of the story, though. Apps also need things that are shared by everyone: the files on the storage, the camera, the microphone, the location sensor and the network. An app cannot reach any of these directly. Apps run in **user mode**, a setting of the processor in which instructions that touch devices are refused, so the only way to read a file or switch on the camera is to make a [system call](/files-system-calls-and-devices) and ask the kernel to do it. That makes every system call a checkpoint. When a request arrives, the kernel looks up who is asking and what they want, and it either carries out the request or refuses it. Typical checks are "may this app read this file?", "may this app use the camera?" and "may this app send data over the network?".

> [!DEFINITION] Permissions
> **Permissions** are the rules the operating system keeps about who may do what. File permissions say which people and programs may read, change or run each file. App permissions say which apps may use sensitive parts of the phone, such as the camera, the microphone, your photos and your location. The kernel enforces both kinds whenever a system call asks for something.

![Three app boxes sit side by side at the top, separated by thick walls labelled virtual memory. Below them a wide band is labelled kernel, permission check. Under the band are three devices: camera, photos and microphone. An arrow from the app Snap goes down through the check to the camera with the word allowed. An arrow from the app Torch goes down to the check and ends at a red cross with the word refused, so it never reaches the microphone.](figures/protection.svg)

*Figure 1. Walls between the apps keep their memory apart, and every request for a shared thing has to pass the kernel's check.*

### File permissions: read, write and execute {#file-permissions}

For files, the operating system keeps three separate permissions.

- **Read** lets you look at what is in the file: open a photo, play a song, show a document.
- **Write** lets you change the file, which includes deleting it. Editing a photo, saving a new version of a document and throwing a file away all need write permission.
- **Execute** lets you run the file as a program. A song file is not meant to be run, so it has no execute permission. An app's program file does.

Each permission works like one of the switches from [Counting in Binary](/counting-in-binary): it is either on or off. With three switches for one person there are $2 \times 2 \times 2 = 8$ possible settings, from "nothing allowed" to "read, write and execute all allowed". A file can give different people different settings. Suppose Asha owns the file holiday.jpg and Ben shares the computer. Asha's switches are read on, write on and execute off. Ben's are read on, write off and execute off. When Ben's photo editor asks to save changes to the file, the kernel finds write switched off for Ben and refuses the request, while the same request from Asha is carried out.

| Request | Switches on | Answer |
|---|---|---|
| Asha edits the photo | read, write | allowed |
| Ben edits the photo | read | refused |
| Ben views the photo | read | allowed |

> [!DEEPER] Going deeper
> Linux, macOS and other systems in the Unix family keep the three switches for three kinds of people: the file's owner, a named group of users, and everyone else. That makes $3 \times 3 = 9$ switches and $2^9 = 512$ possible settings for each file. A file listing shows them as nine letters, such as rw-r--r--, where a dash marks a switch that is off: here the owner may read and write, and the group and everyone else may only read. Android uses the same machinery in a different way: it gives every app its own user identity, so one app's files are closed to every other app by default.

<Quiz id="q1" />

### App permissions on a phone {#app-permissions}

The first time a camera app wants the camera, the phone asks you whether to allow it. Your tap is recorded by the operating system in its own table, out of reach of the app. From then on, each time the app makes a system call that would switch on the camera, the kernel consults that table before it lets the camera's driver do anything.

Suppose you allow a photo app called Snap to use the camera but refuse it your location, and you refuse a torch app everything except the light. Snap's request to take a picture is carried out. Snap's request for your position is refused, and the app has to carry on without it; a well-written app shows a message, and a badly written one may stop working. If the torch app tries to switch on the microphone, its system call is refused as well. There is no back door, because the microphone is reachable only through its driver inside the kernel, and the kernel does not run the driver for a refused request.

The same table explains the settings screen on a phone. Turning a permission off later does not change the app at all. It changes the operating system's table, and the next request is answered differently.

### Why the barrier matters {#why-protection}

Without permissions, any app on your phone could read your messages, switch on the camera or microphone without telling you, delete your photos or quietly send your contacts to a company you have never heard of. Permissions are what make it reasonably safe to install software written by strangers.

The barrier is only as good as the kernel's code. Sometimes a mistake is discovered that lets a program slip past a check, and a malicious app could use it. Many security updates repair holes of this kind, which is why installing them promptly matters.

> [!WARNING]
> **Rooting** an Android phone or **jailbreaking** an iPhone means deliberately switching off parts of this protection so that you, or an app you choose, can do anything at all. Some people do it to customise their phones. The price is that the operating system no longer stands between the apps and your data: a malicious app on such a phone could read every file and record every key you press.

<Quiz id="q2" />

## When waiting goes wrong: deadlock {#deadlock}

Programs wait all the time, and usually that is fine. The [earlier chapter on processes](/what-an-operating-system-does) described the waiting state: a process that has asked for data from the storage or the network sits aside until the data arrives, and other processes use the processor in the meantime. Programs also wait for each other. Some things can be used by only one program at a time. On many phones only one app at a time may record from the microphone, so the operating system lends it to one app, and any other app that asks has to wait until it is given back.

One particular pattern of waiting never ends. Picture two apps on a phone: Vlog, which records video diaries, and Call, a video-calling app. Each needs both the microphone and the camera, and each takes them one at a time. Vlog asks for the microphone first; Call asks for the camera first. Follow one unlucky order of events:

1. Vlog asks for the microphone. It is free, so the operating system lends it to Vlog.
2. The scheduler switches to Call. Call asks for the camera. It is free, so Call gets it.
3. Vlog asks for the camera. Call has it, so Vlog waits.
4. Call asks for the microphone. Vlog has it, so Call waits.

Now each app holds one device and waits for the other one. Vlog will give back the microphone only after it has finished recording, which needs the camera. Call will give back the camera only after it has finished its call, which needs the microphone. Neither can ever reach the point where it lets go.

> [!DEFINITION] Deadlock
> A group of programs is in **deadlock** when they wait for each other in a circle: each one holds something that the next one needs, and waits for something that another one in the circle holds. None of them can ever continue.

![Two app boxes, Vlog on the left and Call on the right, with the microphone above them and the camera below. A solid arrow from the microphone to Vlog says held by. A dashed arrow from Vlog to the camera says wants. A solid arrow from the camera to Call says held by. A dashed arrow from Call to the microphone says wants. Together the four arrows run around in a closed loop.](figures/crossed.svg)

*Figure 2. Each app holds one device and wants the other. The arrows form a loop, and a loop of waiting is a deadlock.*

### Stuck forever, which is different from slow {#stuck}

A deadlocked app is permanently stuck. Waiting longer does not help, because nothing inside the circle will ever change. Something outside it has to step in: the operating system takes a device away, or you force the app to quit. This is one common reason for an app that freezes and never recovers, the kind that stays frozen until you close it yourself.

Deadlock is easy to confuse with **thrashing**, which [an earlier chapter](/what-an-operating-system-does) described: a computer so short of memory that it spends most of its time moving pages between memory and storage. A thrashing computer is painfully slow, yet every program is still creeping forward, and the problem fades when you close a few programs. A deadlocked group of apps makes no progress at all, however much memory or time is available.

Deadlocks are also hard to catch because they depend on luck. The scheduler decides, moment by moment, which app runs next. In the Vlog and Call example each app has three steps: take its first device, take its second device, then record and give both back. Following every choice the scheduler could make gives exactly 4 different ways the two apps can run:

| Run | Order of steps | Outcome |
|---|---|---|
| 1 | Vlog takes both, records and gives back; then Call does the same | both finish |
| 2 | Vlog takes the microphone; Call takes the camera | stuck |
| 3 | Call takes the camera; Vlog takes the microphone | stuck |
| 4 | Call takes both, records and gives back; then Vlog does the same | both finish |

Two of the four runs end in a deadlock. On a real phone the apps do much more work between steps, so the unlucky moment is far rarer. The two apps can work together correctly for weeks, and then on one morning the timing lines up and both freeze. A bug that appears only sometimes is much harder to find than one that appears every time.

<Quiz id="q3" />

### Prevention: agree on an order {#prevention}

The circle needs two apps that take the same devices in opposite orders. Remove that and the circle cannot form. The rule is simple: everyone agrees on one fixed order for the shared devices, say "microphone first, then camera", and every app asks for them in that order.

With the rule, Call also asks for the microphone first. If Vlog already has it, Call waits, but it waits while holding nothing. Vlog can take the camera, record, and give both back, and then Call gets its turn. Following every choice of the scheduler again gives only 2 possible runs, Vlog first or Call first, and both end with both apps finished. The general reason is that a circle of waiting would need some app to hold a later device while waiting for an earlier one, and the agreed order forbids exactly that.

<Quiz id="q4" />

### Detection: find the loop and break it {#detection}

The second approach lets apps ask in any order and checks from time to time whether a deadlock has formed. The operating system draws a chart of who is waiting for whom: an arrow from each waiting app to the app that holds what it wants. A deadlock shows up as a loop of arrows.

Figure 3 shows a phone with five apps. Vlog holds the microphone and waits for the camera. A document scanner app, Scanner, holds the camera and waits for the photo library, which a photo editor, Editor, has open for changes. Editor waits for the microphone to add a voice note. Call holds nothing and also waits for the microphone. Music holds the speaker and is not waiting for anything.

![Five app boxes. Vlog, Scanner and Editor sit at the corners of a triangle with arrows Vlog to Scanner labelled camera, Scanner to Editor labelled photo library, and Editor back to Vlog labelled microphone, all drawn in red as a loop; each label names what the app at the start of the arrow wants. Call sits at the top left with a grey arrow into Vlog labelled microphone. Music sits apart at the bottom with no arrows and the note playing.](figures/waitfor.svg)

*Figure 3. A chart of who waits for whom. The red arrows form a loop, so Vlog, Scanner and Editor are deadlocked; Call is stuck behind the loop without being part of it.*

Following the arrows from Vlog leads to Scanner, then to Editor and back to Vlog, so those 3 apps form a loop. Call is stuck too, but only because it waits for an app inside the loop. Music is unaffected and keeps playing.

To break the loop, the operating system has to take something back by force. Suppose it stops Editor and returns the photo library. Scanner can now open the library, finish and give back the camera. Vlog then takes the camera, finishes its recording and gives back the microphone, and finally Call gets the microphone. Of the 4 waiting apps, 3 finish and 1 is stopped.

<Quiz id="q5" />

### No cure is free {#costs}

Each remedy has a price. The ordering rule only works if every programmer follows it in every app, and it often forces an app to take a device earlier than it needs it and keep it longer, so other apps wait more. Detection lets apps work freely, but checking the chart takes time, and breaking a loop means stopping a program, which loses whatever unsaved work it had; Editor's changes to the photo are gone. Many systems choose the cheapest option of all for everyday apps: they do nothing special and let you force-quit an app that has frozen.

## The layers of an operating system {#layers}

The pieces of the last three chapters fit together in layers, like the floors of a building, where each floor relies on the one below it.

1. **Hardware** is at the bottom: the processor, memory, storage, screen, camera, Wi-Fi chip and the rest.
2. **Device drivers** sit just above. Each driver knows how to talk to one kind of device and hides its details from everything above.
3. **The kernel** sits at the centre of everything the operating system does. It contains the scheduler, which decides who runs; the memory manager, which runs virtual memory; the file system, which keeps track of files; and the permission checks of this chapter.
4. **The system call interface** is the counter where programs hand in their requests to the kernel.
5. **Applications** are at the top: the apps you use, running in user mode.

The operating system is the middle three layers: the drivers, the kernel and the system call interface. You touch only the top layer. When you tap a button, the request travels down through the layers until some piece of hardware does the work, and the answer travels back up to the screen.

![Five stacked bands. From the bottom: hardware, device drivers, kernel with the scheduler, memory manager, file system and permissions written inside it, system call interface, and applications at the top. A brace on the right spans the middle three bands and is labelled the operating system. A dashed line above the system call interface is marked user mode above and kernel mode below. An arrow from a small person on the left points into the applications band.](figures/layers.svg)

*Figure 4. The layers of a computer. You talk to the apps, and the operating system is everything between the apps and the hardware.*

Saving a photo in a gallery app shows the path. The app makes a system call asking to write the photo to a file. The kernel checks that the app may write there, the file system decides where on the storage the photo's bytes go, the storage driver turns that into commands for the storage chip, and the chip stores the bytes. A short "done" travels back up the same way, and the app shows its little tick.

<Quiz id="q6" />

## Common operating systems {#common-os}

The phones and computers you know run different operating systems on hardware that works the same way underneath. They are different managers for the same kind of machine.

- **iOS**, made by Apple, runs iPhones and iPads. Apple designs it together with its own hardware and keeps strict control over which apps may be installed.
- **Android**, made by Google, runs most other smartphones, from Samsung phones to Google's own Pixel phones. It is built on the Linux kernel.
- **Windows**, made by Microsoft, is the most common system on desktop and laptop PCs.
- **macOS**, made by Apple, runs Mac computers. It has its roots in the Unix family, and its kernel, called XNU, is the same kernel that iOS uses.
- **Linux** is free and open source, written by a worldwide community. It is widely used on servers and supercomputers, and on the desktops of many enthusiasts.

Strictly speaking, the name Linux belongs only to a kernel. To get a complete system you can install, people combine the Linux kernel with drivers, tools, a desktop and apps, and such a package is called a **distribution**; Ubuntu and Fedora are two well-known ones. Android is another way of building a full system on the same kernel. As a result the Linux kernel runs both in a great many pockets and in a great many of the large servers behind websites.

All of these systems do the jobs this series has described: processes and scheduling, virtual memory, a file system, system calls and permissions. They differ in how they look and feel, in the details of their scheduling rules, in how they organise permissions, and in which hardware they support.

<Quiz id="q7" />

## A day in the life of the OS {#a-day}

Every part of the operating system works in one ordinary moment. You are listening to music on your phone with the screen on. A friend sends you a message, a notification appears, and you tap it to read the message. The numbered steps below follow what the operating system does.

1. **The music plays.** The music app gets a time slice from the scheduler. It makes a system call to read the next part of the song from its file, and the file system and the storage driver fetch those bytes. It then makes another system call to send the sound to the speaker, and the audio driver passes it to the sound chip.
2. **The slice ends.** The timer interrupts the processor, and the kernel performs a context switch: it saves the music app's registers and hands the processor to the next ready process.
3. **The message arrives.** The Wi-Fi chip receives the message from the air. Using DMA, it copies the data straight into memory without bothering the processor, and when the copy is finished it raises an interrupt.
4. **The kernel wakes the messaging app.** The processor pauses what it was doing and runs the interrupt handler in the network driver. The handler sees that the data belongs to the messaging app, which has been in the waiting state, waiting for exactly this. The kernel moves the messaging app from waiting to ready, and the app soon gets a slice and puts up the notification.
5. **Your finger lands on the notification.** The chip under the glass that senses touch, the touch controller, raises an interrupt of its own. The input handler in the kernel works out where your finger landed and passes the tap on, and the system brings the messaging app to the front.
6. **The message appears.** The scheduler gives the messaging app a slice. It makes system calls to draw the message on the screen, and the graphics driver puts the pixels in place.
7. **The music never stops.** All this time the scheduler keeps switching between the music app, the messaging app and everything else that is ready, hundreds of times every second, so each of them moves forward a little at a time.
8. **Everyone stays apart.** Throughout, virtual memory keeps each app's memory private, and every system call above passed the permission checks: the messaging app may use the network and the screen, and the music app may read its song files and play sound.

The music keeps going because the time slices are so short. If the scheduler hands out slices of 5 milliseconds, it can start a new slice up to 200 times in every second. With 4 programs ready, say the music app, the messaging app, a web browser and a mail app, each gets 50 slices every second, and each waits only 15 milliseconds between its turns. The music app needs only a small share of the processor to keep the speaker supplied with sound, so you hear no gap.

One short moment used the scheduler, system calls, the file system, three drivers, DMA, interrupts, the waiting and ready states, context switches, virtual memory and permissions. On the screen, all you saw was a notification and then a message.

<Quiz id="q8" />

## Exercise: the copier and the fax {#exercise}

An office computer has one scanner and one printer. A copier program needs both: it takes the scanner first and then the printer. A fax program also needs both, but it takes the printer first and then the scanner. Describe an order of events that leaves both programs stuck, explain why it is a deadlock, and give a rule that prevents it.

> [!SOLUTION] Show solution
> 1. **An unlucky order.** The copier takes the scanner. The scheduler switches to the fax program, which takes the printer. The copier now asks for the printer and has to wait, because the fax program holds it. The fax program asks for the scanner and has to wait, because the copier holds it.
> 2. **Why it is a deadlock.** The copier holds the scanner and waits for the printer; the fax program holds the printer and waits for the scanner. In a chart of who waits for whom, the copier points to the fax program and the fax program points back to the copier, which is a loop. Neither will give anything back before it finishes, and neither can finish, so waiting longer cannot help.
> 3. **A rule that prevents it.** Both programs agree to take the scanner first and the printer second. If the copier has the scanner, the fax program waits while holding nothing, so the copier can also take the printer, finish and give both back, and then the fax program goes ahead. No program ever holds the printer while waiting for the scanner, so the loop cannot form.
> 4. **The price.** The fax program now ties up the scanner before it needs it, so other programs that want only the scanner may wait a little longer.

## Going further {#going-further}

The next chapter, [Programming Languages: Variables, Decisions, Loops and Functions](/programming-languages-the-basics), leaves the operating system and looks at how people write the programs it runs. For the operating system at a programmer's depth, the operating systems series covers deadlock in [Deadlock](/deadlock), [Deadlock Prevention](/deadlock-prevention) and [Deadlock Detection and Recovery](/deadlock-detection-and-recovery), protection in [Protection and the Access Matrix](/protection-and-the-access-matrix), and the different ways of arranging a kernel in [A Brief on Kinds of OS Kernels](/a-brief-on-kinds-of-os-kernels).
