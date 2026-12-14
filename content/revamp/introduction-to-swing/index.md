---
title: "Swing GUIs: Components, Layout Managers and Event Handling"
slug: "introduction-to-swing"
date: "2025-03-20T19:45:16.720Z"
updated: "2026-12-14"
description: "Swing builds desktop windows out of components that Java draws itself. This chapter covers JFrame and the content pane, how layout managers compute sizes, the common components and their listeners, the Event Dispatch Thread, SwingWorker, menus, dialogs and the models behind JList and JTable."
tags: [java, swing, gui, layout-managers, event-handling, event-dispatch-thread, swingworker]
series: "Java"
series_order: 73
teaches: [awt-vs-swing, lightweight-vs-heavyweight, jframe-and-content-pane, layout-managers, common-swing-components, delegation-event-model, listeners-adapters-and-lambdas, event-dispatch-thread, invokelater-and-swingworker, jscrollpane-jlist-jcombobox, menus-and-dialogs, mvc-in-swing]
mentions: [observer-pattern, lambda-expressions, anonymous-classes, functional-interface, java-thread-creation, java-memory-model-happens-before, callable-and-future, headless-mode, close-operations, javafx]
prerequisites: [lambda-expressions, anonymous-classes, java-thread-creation]
merged_from: [introduction-to-swing]
---

Swing is the toolkit in the JDK for desktop programs with windows, buttons, lists and tables. It has been part of the Java platform since 1998 and still ships with JDK 25 in the `java.desktop` module, so a Swing program needs nothing beyond the JDK. This chapter builds four small programs: a tour of the layout managers, a loan form for a library, a catalog loader that does slow work in the background, and a library desk with menus, dialogs and a table.

Each program builds its user interface in a method that returns a panel. On a desktop the panel goes into a window; without a display, as on the machine that produced the outputs below, the program prints the rectangles Swing computed and clicks its own buttons, which is also how Swing code is [tested](#testing).

**Prerequisites:** [lambda expressions](/introduction-to-functional-programming-in-java), [anonymous classes](/packages-nested-classes-and-access-control-in-java#local-anonymous) and the basics of [threads](/introduction-to-multithreading-in-java#creating).

## AWT, Swing and native windows {#awt-vs-swing}

Java 1.0 arrived in 1996 with the Abstract Window Toolkit (AWT). Every AWT component, such as `java.awt.Button`, has a **peer**: a native control that the operating system creates and draws. AWT programs therefore look native, but AWT offers only the controls every platform has, and they behave slightly differently on each system. A component backed by a native peer is called **heavyweight**.

Swing came out of the Java Foundation Classes and became part of the platform in JDK 1.2. Its components are **lightweight**: a `JButton` has no native peer. It is a Java object that paints itself onto the surface of the window that contains it and handles the mouse and keyboard events that the window passes on. Because Swing draws everything, a Swing program behaves the same on every system, and its appearance is a replaceable part called the **look and feel**. Metal, the cross-platform look and feel, looks the same everywhere and is the default on Windows and Linux; on macOS the JDK starts with Aqua, the native Mac look, and other looks imitate Windows or GTK. Swing also adds components that AWT lacks, such as `JTable` and `JTree`.

Lightweight components still need a native window to draw on. The top-level containers `JFrame`, `JDialog` and `JWindow` extend AWT's `Frame`, `Dialog` and `Window`, and they are heavyweight: the operating system creates the window, its title bar and its border, and Swing paints everything inside. This is why `new JFrame()` throws a `HeadlessException` on a machine without a display, while a `JPanel` full of buttons works there.

Swing is built on top of AWT. `JComponent`, the base class of the Swing components, extends `java.awt.Container`, which extends `java.awt.Component`. Layout managers, event classes, colours, fonts and `Graphics` all come from AWT. Swing classes live in `javax.swing` and start with a J, and a Swing window should contain only Swing components.

> [!DEEPER] Going deeper
> A custom lightweight component draws itself by overriding `paintComponent(Graphics g)`, calling `super.paintComponent(g)` first so that the background is cleared, and then drawing with the `Graphics` object. Code never calls the paint methods directly. It calls `repaint()`, which asks Swing to paint the component later, on the event thread described below. Swing merges several `repaint()` calls into one paint, and it paints into an off-screen buffer first (double buffering), so the window does not flicker while it is redrawn.

<Quiz id="q1" />

## A first window {#first-window}

The first program builds a panel with five buttons and shows it in a window. The class starts like this (the imports and the printing code are in the full program below):

```java id="layout-tour-main" title="LayoutTour.java"
public class LayoutTour {
    static JPanel createContent() {
        JPanel content = new JPanel(new BorderLayout());
        content.add(new JButton("North"), BorderLayout.NORTH);
        content.add(new JButton("South"), BorderLayout.SOUTH);
        content.add(new JButton("West"), BorderLayout.WEST);
        content.add(new JButton("East"), BorderLayout.EAST);
        content.add(new JButton("Center"), BorderLayout.CENTER);
        return content;
    }

    static void showInWindow(JPanel content) {
        JFrame frame = new JFrame("Layout tour");
        frame.setDefaultCloseOperation(WindowConstants.DISPOSE_ON_CLOSE);
        frame.setContentPane(content);
        frame.pack();
        frame.setVisible(true);
    }

    public static void main(String[] args) throws Exception {
        if (!GraphicsEnvironment.isHeadless()) {
            SwingUtilities.invokeLater(() -> showInWindow(createContent()));
            return;
        }
        SwingUtilities.invokeAndWait(LayoutTour::printLayouts);
    }
}
```

`createContent` makes a `JPanel` with a `BorderLayout` and adds a button to each of its five regions. `showInWindow` creates the window: the title goes to the `JFrame` constructor, the close operation decides what the close button does, `setContentPane` makes our panel the content of the window, `pack()` sizes the window so that the panel gets its preferred size, and `setVisible(true)` shows it. `setVisible` comes last, after everything has been added.

`main` hands `showInWindow` to `SwingUtilities.invokeLater`, which runs it on a special thread, the Event Dispatch Thread. Swing objects must be created and changed only on that thread, for reasons the [section on the EDT](#edt) explains. `GraphicsEnvironment.isHeadless()` is true when there is no display; then `main` runs `printLayouts` on the EDT with `invokeAndWait` instead of opening a window.

<details><summary>Full program</summary>

```java id="layout-tour-full" title="LayoutTour.java"
import java.awt.BorderLayout;
import java.awt.Component;
import java.awt.Dimension;
import java.awt.GraphicsEnvironment;
import java.awt.GridLayout;
import java.awt.Rectangle;
import javax.swing.AbstractButton;
import javax.swing.Box;
import javax.swing.BoxLayout;
import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JPanel;
import javax.swing.SwingUtilities;
import javax.swing.WindowConstants;

public class LayoutTour {
    static JPanel createContent() {
        JPanel content = new JPanel(new BorderLayout());
        content.add(new JButton("North"), BorderLayout.NORTH);
        content.add(new JButton("South"), BorderLayout.SOUTH);
        content.add(new JButton("West"), BorderLayout.WEST);
        content.add(new JButton("East"), BorderLayout.EAST);
        content.add(new JButton("Center"), BorderLayout.CENTER);
        return content;
    }

    static void showInWindow(JPanel content) {
        JFrame frame = new JFrame("Layout tour");
        frame.setDefaultCloseOperation(WindowConstants.DISPOSE_ON_CLOSE);
        frame.setContentPane(content);
        frame.pack();
        frame.setVisible(true);
    }

    public static void main(String[] args) throws Exception {
        if (!GraphicsEnvironment.isHeadless()) {
            SwingUtilities.invokeLater(() -> showInWindow(createContent()));
            return;
        }
        SwingUtilities.invokeAndWait(LayoutTour::printLayouts);
    }

    // printLayouts lays out five panels at fixed sizes and prints the bounds

    static void printLayouts() {
        report("BorderLayout", createContent(), 300, 150);
        report("FlowLayout", flowPanel(), 300, 40);
        report("FlowLayout", flowPanel(), 150, 110);
        JPanel grid = new JPanel(new GridLayout(2, 3));
        for (int key = 1; key <= 6; key++) {
            grid.add(new JButton(String.valueOf(key)));
        }
        report("GridLayout(2, 3)", grid, 300, 100);
        report("BoxLayout", boxPanel(), 200, 150);
    }

    static JPanel flowPanel() {
        JPanel flow = new JPanel();          // a JPanel starts with a FlowLayout
        flow.add(new JButton("Borrow"));
        flow.add(new JButton("Return"));
        flow.add(new JButton("Renew"));
        return flow;
    }

    static JPanel boxPanel() {
        JPanel box = new JPanel();
        box.setLayout(new BoxLayout(box, BoxLayout.Y_AXIS));
        box.add(new JButton("Search"));
        box.add(Box.createVerticalStrut(10));
        box.add(new JButton("Advanced search"));
        box.add(Box.createVerticalGlue());
        box.add(new JButton("Help"));
        return box;
    }

    static void report(String title, JPanel panel, int width, int height) {
        Dimension preferred = panel.getPreferredSize();
        panel.setSize(width, height);
        panel.doLayout();
        System.out.printf("%s in %dx%d, preferred %dx%d%n",
                title, width, height, preferred.width, preferred.height);
        for (Component child : panel.getComponents()) {
            if (child instanceof AbstractButton button) {
                Rectangle r = child.getBounds();
                System.out.printf("  %-15s x=%3d y=%3d w=%3d h=%3d%n",
                        button.getText(), r.x, r.y, r.width, r.height);
            }
        }
    }
}
```

</details>

### The content pane {#content-pane}

A `JFrame` does not hold your components directly. Figure 1 shows what is inside it. The frame holds a `JRootPane`. The root pane holds a **glass pane**, an invisible panel that lies over everything and can catch mouse clicks (to block input during a long task, for example), and a **layered pane**. The layered pane holds the optional menu bar and the **content pane**, and the content pane holds the components.

![A tree. At the top, JFrame, marked as a heavyweight native window. Below it, JRootPane. The root pane has two children: the glass pane, an invisible JPanel on top, and the JLayeredPane. The layered pane has two children: the optional JMenuBar and the content pane, a Container that is a JPanel with BorderLayout by default or the panel passed to setContentPane. Below the content pane, the program's panels, and below them the buttons, labels and fields.](figures/containment.svg)

*Figure 1. Containment inside a JFrame. Only the frame is a native window; everything below it is drawn by Swing.*

Since Java 5, `frame.add(c)` forwards to `frame.getContentPane().add(c)`, and `setLayout` and `remove` forward likewise. `getContentPane()` is declared to return a `Container`. By default it happens to be a `JPanel` with a `BorderLayout`, so a cast such as `(JPanel) frame.getContentPane()` relies on an implementation detail and fails with a `ClassCastException` once another kind of content pane is installed. When you want a `JPanel` with its own layout and border, build one and install it with `setContentPane`, as `showInWindow` does.

### Closing a window {#close-operations}

What happens when the user clicks the close button is set with `setDefaultCloseOperation`, using a constant from `WindowConstants`:

- `HIDE_ON_CLOSE` is the default for `JFrame` and `JDialog`. The window is only hidden: it still exists and holds its native resources, and while any window is displayable the AWT keeps its event thread running, so the JVM does not exit. A program that never sets a close operation keeps running after its only window disappears.
- `DISPOSE_ON_CLOSE` hides the window and releases its native resources. When the last window has been disposed and no events are waiting, the AWT stops its threads, and the JVM exits as soon as no other [non-daemon threads](/introduction-to-multithreading-in-java#daemon) remain.
- `EXIT_ON_CLOSE` calls `System.exit(0)`. The JVM ends at once, which closes every other window and stops every thread, including one that is still saving a file.
- `DO_NOTHING_ON_CLOSE` ignores the click. The program handles `windowClosing` in a `WindowListener`, asks something like "Save changes?" and calls `dispose()` itself.

`DISPOSE_ON_CLOSE` is the safe choice for a main window, and every program in this chapter uses it.

<Quiz id="q2" />

## Layout managers {#layouts}

Buttons at fixed pixel positions break as soon as the font, the language of the labels or the window size changes. Swing gives every container a **layout manager** instead, an object that computes the position and size of each child.

The sizes start with the components. Every component reports a **preferred size**, a minimum size and a maximum size. A `JButton` computes its preferred size from its text in its font, plus its icon, margins and border. A container's preferred size comes from its layout manager, which adds up the preferred sizes of the children according to its rules, plus gaps and the container's insets. `pack()` asks the content pane for exactly this size.

When the container has its real size, the layout manager gives each child a rectangle, using the preferred sizes where its rules allow and stretching or shrinking children where they do not. This happens when the container is validated. A program that adds or removes components after the window is visible calls `revalidate()` on the container, which schedules a new layout, and then `repaint()`. The tour sets each panel's size and calls `doLayout()` directly, which is the step that validation performs.

`printLayouts` lays out five panels and prints, for each, the size it was given, its preferred size and each button's rectangle: its top-left corner relative to the panel, then its width and height.

```text id="layout-out" output-of="LayoutTour"
BorderLayout in 300x150, preferred 197x81
  North           x=  0 y=  0 w=300 h= 27
  South           x=  0 y=123 w=300 h= 27
  West            x=  0 y= 27 w= 64 h= 96
  East            x=241 y= 27 w= 59 h= 96
  Center          x= 64 y= 27 w=177 h= 96
FlowLayout in 300x40, preferred 245x37
  Borrow          x= 32 y=  5 w= 76 h= 27
  Return          x=113 y=  5 w= 75 h= 27
  Renew           x=193 y=  5 w= 74 h= 27
FlowLayout in 150x110, preferred 245x37
  Borrow          x= 37 y=  5 w= 76 h= 27
  Return          x= 37 y= 37 w= 75 h= 27
  Renew           x= 38 y= 69 w= 74 h= 27
GridLayout(2, 3) in 300x100, preferred 123x54
  1               x=  0 y=  0 w=100 h= 50
  2               x=100 y=  0 w=100 h= 50
  3               x=200 y=  0 w=100 h= 50
  4               x=  0 y= 50 w=100 h= 50
  5               x=100 y= 50 w=100 h= 50
  6               x=200 y= 50 w=100 h= 50
BoxLayout in 200x150, preferred 135x91
  Search          x=  0 y=  0 w= 74 h= 27
  Advanced search x=  0 y= 37 w=135 h= 27
  Help            x=  0 y=123 w= 62 h= 27
```

With the fonts on that machine a button is 27 pixels tall; other fonts shift the numbers by a few pixels under the same rules.

### BorderLayout {#border-layout}

`BorderLayout` has five regions. North and South get the full width at their preferred height: 300 by 27 here. West and East keep their preferred widths, 64 and 59 pixels, and share the height that is left, $150 - 27 - 27 = 96$. Center gets everything else, $300 - 64 - 59 = 177$ pixels wide. When the window grows, only Center grows in both directions.

The preferred size follows the same rules in reverse. The width is the larger of the North and South preferred widths and the middle row of West, Center and East side by side; here the middle row is wider, $64 + 74 + 59 = 197$, where 74 is the preferred width of the Center button, and the height is North, the middle row and South stacked, $27 + 27 + 27 = 81$.

An empty region takes no space. Each region holds one component: adding a second component to the same region makes the layout forget the first, which stays in the container but is no longer laid out. `add(c)` without a region means Center, so three calls to `frame.add` without regions leave only the last component visible. `BorderLayout` is the default for the content pane of a frame.

<Quiz id="q3" />

### FlowLayout {#flow-layout}

`FlowLayout` is the default for a `JPanel`. It gives every child its preferred size and places the children left to right in rows, with a gap of 5 pixels between them and around the edges, and it centres each row. In the 300-pixel panel the row is $76 + 5 + 75 + 5 + 74 = 235$ pixels wide. The usable width is $300 - 2 \times 5 = 290$, which leaves 55 pixels, and half of that, rounded down to 27, goes before the first button, so Borrow starts at $5 + 27 = 32$.

At 150 pixels only one button fits in each row, so the panel wraps into three rows starting at y = 5, 37 and 69. The preferred size, however, is 245 by 37 in both cases: $5 + 76 + 5 + 75 + 5 + 74 + 5 = 245$ wide and $5 + 27 + 5 = 37$ high. `FlowLayout` always reports the size of a single row. A wrapping `FlowLayout` panel placed in the North region of a `BorderLayout` therefore gets a height of 37, and its second and third rows are cut off. When the children must wrap, a `GridLayout` or `BoxLayout` is the better choice.

![Left: the BorderLayout panel drawn to scale, with North and South across the full width, West and East at the sides and Center filling the middle. Right, top: the FlowLayout panel at full width, with Borrow, Return and Renew in one centred row. Right, bottom: the same three buttons in a panel half as wide, each on its own row.](figures/border-flow.svg)

*Figure 2. The BorderLayout and FlowLayout panels, drawn from the printed rectangles.*

### GridLayout and BoxLayout {#grid-box}

`new GridLayout(2, 3)` divides the panel into 2 rows and 3 columns of equal cells and stretches every child to fill its cell, ignoring the preferred sizes: each cell is $300 / 3 = 100$ by $100 / 2 = 50$ pixels. The preferred size is the widest preferred width times the number of columns and the tallest preferred height times the number of rows, $41 \times 3 = 123$ by $27 \times 2 = 54$. With gaps, `new GridLayout(rows, cols, hgap, vgap)` makes each cell

$$
\text{cell width} = \frac{W - (\text{cols} - 1)\,\text{hgap}}{\text{cols}}
$$

wide, and a row count of 0 means "as many rows as the children need", which suits a form of labels and fields in two columns. When the row count is not zero, `GridLayout` ignores the column count and derives the columns from the number of children, so eight buttons in `new GridLayout(2, 3)` make 2 rows of 4.

`BoxLayout` places the children in a single column (`Y_AXIS`) or row (`X_AXIS`) and respects their maximum sizes as well as their preferred sizes. A `JButton`'s maximum size equals its preferred size, so the buttons keep their widths and line up on the left, which is their default alignment. An invisible **strut** made by `Box.createVerticalStrut(10)` adds a fixed gap, which puts Advanced search at $27 + 10 = 37$. **Glue** from `Box.createVerticalGlue()` takes all the extra space, which pushes Help to the bottom, at $150 - 27 = 123$. The `BoxLayout` constructor takes the panel it lays out, so each panel needs its own `BoxLayout` object.

![Left: the GridLayout panel as six equal cells in two rows, labelled 1 to 6. Right: the BoxLayout column with Search at the top, a strut gap, Advanced search, a glue area filling the empty middle, and Help at the bottom.](figures/grid-box.svg)

*Figure 3. The GridLayout and BoxLayout panels, drawn from the printed rectangles.*

The JDK also has `GridBagLayout`, a grid whose rows and columns can differ in size, controlled by per-child constraints, and `GroupLayout`, which GUI builders generate.

<Quiz id="q4" />

### Nesting panels {#nesting}

Real windows nest panels. Each panel lays out its own children, and a child's position is relative to its parent. The loan form below puts a two-column `GridLayout` of labels and fields in the North region of a `BorderLayout`, with a list in West, a text area in Center and a status label in South. Figure 5 shows the exact rectangles of another nested layout, the library desk.

## Common components {#components}

Each Swing component holds one kind of value and fires one main kind of event when the user changes it. The loan form uses these:

| Component | Holds | Main event |
|---|---|---|
| `JLabel` | text or an icon | mouse events |
| `JButton` | a push button | `ActionEvent` |
| `JTextField` | one line of text | `ActionEvent` on Enter |
| `JTextArea` | several lines of text | document events |
| `JCheckBox` | on or off | `ItemEvent` |
| `JRadioButton` | one of a group | `ItemEvent` |
| `JComboBox<E>` | a drop-down list | `ItemEvent` |
| `JList<E>` | a list of rows | selection events |

The text components return their text with `getText()`, check boxes and radio buttons answer `isSelected()`, a combo box gives `getSelectedItem()` and a list `getSelectedValue()`. In the loan form, `new JTextField(12)` asks for a field about 12 columns wide and `new JTextArea(3, 20)` for 3 rows of 20 columns.

- `JTextArea`, `JList` and `JTable` do not scroll by themselves. Wrap them in a `JScrollPane`, which shows a viewport onto the component and adds scroll bars when the component is larger than the viewport: `new JScrollPane(notes)`. For a text area, `setLineWrap(true)` and `setWrapStyleWord(true)` wrap long lines at word boundaries.
- A `ButtonGroup` makes radio buttons exclusive, so selecting one deselects the others. The group is not a component: each button is still added to a panel on its own. No button is selected until one is selected in code or by the user, and `clearSelection()` returns the group to that state.
- To react to every change in a text field, add a `DocumentListener` to `getDocument()`. A `KeyListener` misses text that is pasted or set by the program.
- A `JList` allows multiple selection by default. The selection mode `SINGLE_SELECTION` limits it to one row, and `getSelectedValuesList()` returns all selected values.
- Images for labels and buttons are best loaded from the class path with `getClass().getResource(...)`, so that they travel inside the jar.

## Events and listeners {#events}

Swing uses the **delegation event model**, introduced in JDK 1.1. It has three roles. The **event source** is the component the user acted on. The **event object** describes what happened: an `ActionEvent` has `getSource()`, `getActionCommand()` (for a button, its text unless set otherwise) and `getWhen()`. The **listener** is an object that implements a listener interface, such as `ActionListener`, and has been registered with the source by a method such as `addActionListener`. The source keeps a list of its listeners and calls each one when the event happens. A source can have several listeners, and one listener can serve several sources by checking `getSource()`. This is the [observer pattern](/functional-design-patterns#observer), with the components as subjects and the listeners as observers.

A listener interface with a single method, such as `ActionListener`, `ItemListener` or `ListSelectionListener`, can be implemented with a lambda. `MouseListener` has five methods (clicked, pressed, released, entered and exited), and a lambda cannot implement it. For such interfaces Swing provides **adapter** classes, such as `MouseAdapter`, `KeyAdapter` and `WindowAdapter`, which implement every method with an empty body. An [anonymous subclass](/packages-nested-classes-and-access-control-in-java#local-anonymous) of the adapter overrides only the methods it needs. A named listener class is worth writing when the same logic is reused or tested on its own.

The loan form registers its listeners in one method:

```java id="loan-form-listeners" title="LoanForm.java"
    private void wireListeners() {
        checkOut.addActionListener(e -> status.setText(member.getText() + " borrows "
                + books.getSelectedValue() + " for " + (oneWeek.isSelected() ? 7 : 14) + " days"));
        twoWeeks.addActionListener(e -> System.out.println("action: " + e.getActionCommand()));
        twoWeeks.addItemListener(e -> System.out.println("item:   14 days " + stateName(e)));
        oneWeek.addItemListener(e -> System.out.println("item:   7 days " + stateName(e)));
        books.addListSelectionListener(e -> {
            if (e.getValueIsAdjusting()) {
                System.out.println("list:   still adjusting");
            } else {
                System.out.println("list:   picked " + books.getSelectedValue());
            }
        });
        status.addMouseListener(new MouseAdapter() {
            @Override
            public void mouseClicked(MouseEvent e) {
                System.out.println("label clicked " + e.getClickCount() + " times");
            }
        });
        // the member field and the genre box get their listeners the same way
    }
```

In place of a user, the program types a name and presses Enter with `postActionEvent()`, clicks "14 days" twice with `doClick()`, picks a genre, imitates a mouse drag over the list by marking the selection as adjusting while it changes, sends a double-click `MouseEvent` to the status label and clicks Check out:

```text id="loan-form-out" output-of="LoanForm"
Enter pressed in member field
-- click 14 days twice
item:   7 days DESELECTED
item:   14 days SELECTED
action: 14 days
action: 14 days
-- choose History
genre:  History
-- drag from Dune to Emma
list:   still adjusting
list:   still adjusting
list:   picked Emma
-- double-click the status label
label clicked 2 times
status: Asha borrows Emma for 14 days
```

The two clicks on "14 days" show the difference between the two listeners. The first click changes the selection, so the item listeners report that "7 days" was deselected and "14 days" selected, and then the action listener reports the click. The second click hits a button that is already selected: the action listener runs again, but no item event arrives because nothing changed. An `ActionListener` on a radio button reports clicks; an `ItemListener` reports changes of the choice, which is usually what a program needs. A `JComboBox` sends two item events for each change, one `DESELECTED` for the old item and one `SELECTED` for the new one, so the genre listener checks `getStateChange()`.

While the user drags the mouse over a list, the selection changes at every row the pointer crosses, and each change fires an event with `getValueIsAdjusting()` true. Only the last event, when the mouse button is released, has it false. A listener that does real work, such as loading the details of a book, should act only on that last event. A real double click delivers two `MOUSE_CLICKED` events, first one with a click count of 1 and then one with a click count of 2, so a listener that handles double clicks checks `getClickCount() == 2`. The program sends only the second event.

`doClick()` and the other calls fire the listeners at once, on the thread that makes the call, here the EDT, because `main` runs the whole drive inside `invokeAndWait`.

<details><summary>Full program</summary>

```java id="loan-form-full" title="LoanForm.java"
import java.awt.BorderLayout;
import java.awt.GraphicsEnvironment;
import java.awt.GridLayout;
import java.awt.event.ItemEvent;
import java.awt.event.MouseAdapter;
import java.awt.event.MouseEvent;
import javax.swing.ButtonGroup;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JPanel;
import javax.swing.JRadioButton;
import javax.swing.JScrollPane;
import javax.swing.JTextArea;
import javax.swing.JTextField;
import javax.swing.SwingUtilities;
import javax.swing.WindowConstants;

public class LoanForm {
    private final JTextField member = new JTextField(12);
    private final JCheckBox reminder = new JCheckBox("Email a reminder");
    private final JRadioButton oneWeek = new JRadioButton("7 days", true);
    private final JRadioButton twoWeeks = new JRadioButton("14 days");
    private final JComboBox<String> genre = new JComboBox<>(new String[] {"Fiction", "History", "Science"});
    private final JList<String> books = new JList<>(new String[] {"Dune", "Emma", "Ivanhoe"});
    private final JTextArea notes = new JTextArea(3, 20);
    private final JButton checkOut = new JButton("Check out");
    private final JLabel status = new JLabel("Ready");

    LoanForm() {
        ButtonGroup period = new ButtonGroup();
        period.add(oneWeek);
        period.add(twoWeeks);
        wireListeners();
    }

    private void wireListeners() {
        checkOut.addActionListener(e -> status.setText(member.getText() + " borrows "
                + books.getSelectedValue() + " for " + (oneWeek.isSelected() ? 7 : 14) + " days"));
        twoWeeks.addActionListener(e -> System.out.println("action: " + e.getActionCommand()));
        twoWeeks.addItemListener(e -> System.out.println("item:   14 days " + stateName(e)));
        oneWeek.addItemListener(e -> System.out.println("item:   7 days " + stateName(e)));
        books.addListSelectionListener(e -> {
            if (e.getValueIsAdjusting()) {
                System.out.println("list:   still adjusting");
            } else {
                System.out.println("list:   picked " + books.getSelectedValue());
            }
        });
        status.addMouseListener(new MouseAdapter() {
            @Override
            public void mouseClicked(MouseEvent e) {
                System.out.println("label clicked " + e.getClickCount() + " times");
            }
        });
        // the member field and the genre box get their listeners the same way
        member.addActionListener(e -> System.out.println("Enter pressed in member field"));
        genre.addItemListener(e -> {
            if (e.getStateChange() == ItemEvent.SELECTED) {
                System.out.println("genre:  " + e.getItem());
            }
        });
    }

    private static String stateName(ItemEvent e) {
        return e.getStateChange() == ItemEvent.SELECTED ? "SELECTED" : "DESELECTED";
    }

    JPanel createContent() {
        JPanel fields = new JPanel(new GridLayout(0, 2, 5, 5));
        fields.add(new JLabel("Member"));
        fields.add(member);
        fields.add(new JLabel("Genre"));
        fields.add(genre);
        fields.add(oneWeek);
        fields.add(twoWeeks);
        fields.add(reminder);
        fields.add(checkOut);
        JPanel content = new JPanel(new BorderLayout(5, 5));
        content.add(fields, BorderLayout.NORTH);
        content.add(new JScrollPane(books), BorderLayout.WEST);
        content.add(new JScrollPane(notes), BorderLayout.CENTER);
        content.add(status, BorderLayout.SOUTH);
        return content;
    }

    static void showInWindow(JPanel content) {
        JFrame frame = new JFrame("Loan form");
        frame.setDefaultCloseOperation(WindowConstants.DISPOSE_ON_CLOSE);
        frame.setContentPane(content);
        frame.pack();
        frame.setVisible(true);
    }

    public static void main(String[] args) throws Exception {
        if (!GraphicsEnvironment.isHeadless()) {
            SwingUtilities.invokeLater(() -> showInWindow(new LoanForm().createContent()));
            return;
        }
        SwingUtilities.invokeAndWait(() -> new LoanForm().drive());
    }

    private void drive() {
        createContent();
        member.setText("Asha");
        member.postActionEvent();                  // what pressing Enter does
        System.out.println("-- click 14 days twice");
        twoWeeks.doClick();
        twoWeeks.doClick();
        System.out.println("-- choose History");
        genre.setSelectedIndex(1);
        System.out.println("-- drag from Dune to Emma");
        books.setValueIsAdjusting(true);
        books.setSelectedIndex(0);
        books.setSelectedIndex(1);
        books.setValueIsAdjusting(false);
        System.out.println("-- double-click the status label");
        status.dispatchEvent(new MouseEvent(status, MouseEvent.MOUSE_CLICKED,
                0L, 0, 5, 5, 2, false));
        checkOut.doClick();
        System.out.println("status: " + status.getText());
    }
}
```

</details>

<Quiz id="q5" />

## The Event Dispatch Thread {#edt}

Mouse clicks, key presses and repaint requests go into one queue, the AWT event queue. A single thread, the **Event Dispatch Thread** (EDT), takes them out one at a time, calls the listeners and paints the components. Every listener in the previous section ran on the EDT.

Swing components are not thread-safe, and Swing has one rule: create, change and read Swing components only on the EDT. Only a few methods, such as `repaint()` and `revalidate()`, are documented as safe to call from any thread. The rule covers models too, because a model fires events that the views handle.

Swing is single-threaded by design. A toolkit that let any thread touch components would need locks on them. Events travel upward, from the operating system through the toolkit to the application's listeners, while the application's calls travel downward into the toolkit, so the two directions would take the same locks in opposite orders, which is the classic recipe for [deadlock](/deadlock). Locks would also slow down every component and force every application to reason about them. Most GUI toolkits, including JavaFX, Android and the browser's page model, make the same choice.

The rule has two consequences.

- A listener must return quickly. While it runs, the EDT cannot paint or handle clicks, so a listener that reads a large file or waits for a database freezes the window until it returns.
- Another thread that wants to change the user interface must ask the EDT to do it.

`SwingUtilities.invokeLater(task)` puts a `Runnable` into the event queue and returns at once; the EDT runs it after the events already waiting. `SwingUtilities.invokeAndWait(task)` puts it in the queue and blocks the calling thread until the EDT has run it, rethrowing an exception from the task wrapped in an `InvocationTargetException`. Called on the EDT itself, `invokeAndWait` would wait for its own thread forever, so it throws an `Error` instead, as the next program shows. `SwingUtilities.isEventDispatchThread()` tells code which thread it is on.

`main` runs on the main thread, which is a different thread from the EDT. A program that builds its window directly in `main` usually works, which is why so much old Swing code does it, but it breaks the rule: once the window is visible, the EDT paints components that the main thread may still be changing.

> [!DEEPER] Going deeper
> In practice, handing a task to the EDT also publishes the caller's earlier writes: the event queue passes the task between threads under a lock, so everything the calling thread did before `invokeLater` is visible to the task. The API documentation does not promise this, so data that other threads keep changing still needs its own [synchronization](/introduction-to-multithreading-in-java#happens-before). `invokeAndWait` adds a deadlock risk of its own: if the calling thread holds a lock and the code on the EDT needs the same lock, each waits for the other. Code that runs while holding locks should use `invokeLater`.

<Quiz id="q6" />

### SwingWorker {#swingworker}

`javax.swing.SwingWorker`, added in Java 6, packages the usual pattern: do slow work on a background thread, then update the components on the EDT. `SwingWorker<T, V>` has a result type `T` and a type `V` for the intermediate values that `doInBackground` passes to `publish` and `process` receives. You override `doInBackground()`, which runs on a worker thread and returns the result, and usually `done()`, which runs on the EDT after `doInBackground` has finished. `execute()` starts the worker, and `get()` returns the result, waiting for it if necessary. A worker runs only once, so each new task needs a new worker object. The catalog loader starts one when the Load catalog button is clicked:

```java id="catalog-worker" title="CatalogLoader.java"
    private void startLoading() {
        load.setEnabled(false);
        status.setText("Loading...");
        worker = new SwingWorker<>() {
            @Override
            protected Integer doInBackground() throws InterruptedException {
                workedOnEdt = SwingUtilities.isEventDispatchThread();
                Thread.sleep(300);                     // stands in for a slow query
                return List.of("Dune", "Emma", "Ivanhoe").size();
            }

            @Override
            protected void done() {
                doneOnEdt = SwingUtilities.isEventDispatchThread();
                try {
                    status.setText("Loaded " + get() + " books");
                } catch (InterruptedException | ExecutionException ex) {
                    status.setText("Loading failed: " + ex.getMessage());
                }
                load.setEnabled(true);
                finished.countDown();
            }
        };
        worker.execute();
    }
```

The program clicks the button on the EDT and prints the label at once. The main thread then waits for the result with `get()` and on a [latch](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) that `done()` releases. At the end, code on the EDT tries `invokeAndWait`:

```text id="catalog-out" output-of="CatalogLoader"
right after the click: Loading...
get() returned 3
after done(): Loaded 3 books
createContent on the EDT: true
doInBackground on the EDT: false
done on the EDT: true
main on the EDT: false
java.lang.Error: Cannot call invokeAndWait from the event dispatcher thread
```

<details><summary>Full program</summary>

```java id="catalog-full" title="CatalogLoader.java"
import java.awt.GraphicsEnvironment;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutionException;
import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.SwingUtilities;
import javax.swing.SwingWorker;
import javax.swing.WindowConstants;

public class CatalogLoader {
    private static volatile boolean builtOnEdt;
    private static volatile boolean workedOnEdt;
    private static volatile boolean doneOnEdt;

    private final JButton load = new JButton("Load catalog");
    private final JLabel status = new JLabel("Not loaded");
    private final CountDownLatch finished = new CountDownLatch(1);
    private SwingWorker<Integer, Void> worker;

    JPanel createContent() {
        builtOnEdt = SwingUtilities.isEventDispatchThread();
        load.addActionListener(e -> startLoading());
        JPanel content = new JPanel();
        content.add(load);
        content.add(status);
        return content;
    }

    private void startLoading() {
        load.setEnabled(false);
        status.setText("Loading...");
        worker = new SwingWorker<>() {
            @Override
            protected Integer doInBackground() throws InterruptedException {
                workedOnEdt = SwingUtilities.isEventDispatchThread();
                Thread.sleep(300);                     // stands in for a slow query
                return List.of("Dune", "Emma", "Ivanhoe").size();
            }

            @Override
            protected void done() {
                doneOnEdt = SwingUtilities.isEventDispatchThread();
                try {
                    status.setText("Loaded " + get() + " books");
                } catch (InterruptedException | ExecutionException ex) {
                    status.setText("Loading failed: " + ex.getMessage());
                }
                load.setEnabled(true);
                finished.countDown();
            }
        };
        worker.execute();
    }

    static void showInWindow(JPanel content) {
        JFrame frame = new JFrame("Catalog");
        frame.setDefaultCloseOperation(WindowConstants.DISPOSE_ON_CLOSE);
        frame.setContentPane(content);
        frame.pack();
        frame.setVisible(true);
    }

    public static void main(String[] args) throws Exception {
        if (!GraphicsEnvironment.isHeadless()) {
            SwingUtilities.invokeLater(() -> showInWindow(new CatalogLoader().createContent()));
            return;
        }
        CatalogLoader app = new CatalogLoader();
        SwingUtilities.invokeAndWait(() -> {
            app.createContent();
            app.load.doClick();
            System.out.println("right after the click: " + app.status.getText());
        });
        int count = app.worker.get();                  // the main thread waits here
        app.finished.await();                          // and until done() has run
        System.out.println("get() returned " + count);
        SwingUtilities.invokeAndWait(() ->
                System.out.println("after done(): " + app.status.getText()));
        System.out.println("createContent on the EDT: " + builtOnEdt);
        System.out.println("doInBackground on the EDT: " + workedOnEdt);
        System.out.println("done on the EDT: " + doneOnEdt);
        System.out.println("main on the EDT: " + SwingUtilities.isEventDispatchThread());
        SwingUtilities.invokeAndWait(() -> {
            try {
                SwingUtilities.invokeAndWait(() -> { });
            } catch (Error | Exception e) {            // invokeAndWait refuses to run on the EDT
                System.out.println(e.getClass().getName() + ": " + e.getMessage());
            }
        });
    }
}
```

</details>

The click handler returns while the work is still going on, so the window stays responsive, and the disabled button prevents a second load. `doInBackground` ran on a worker thread and touched no components. `done()` ran on the EDT, where it may set the label, and calling `get()` inside `done()` does not block because the result is ready. `get()` also rethrows an exception from `doInBackground`, wrapped in an `ExecutionException`. A worker whose code never calls `get()` loses such an exception without a trace, which is a common reason for a task that seems to stop silently.

![A sequence diagram with three lifelines: the main thread, the EDT and a worker thread. The main thread calls invokeAndWait, and the EDT builds the panel and handles the click on Load catalog: it sets the label to Loading... and calls execute, which starts doInBackground on the worker thread. The click handler returns at once and the EDT stays free. The worker sleeps 300 ms and returns 3. The EDT then runs done(), which sets the label to Loaded 3 books. Meanwhile the main thread is blocked in get() until the result is ready.](figures/edt-sequence.svg)

*Figure 4. The catalog loader across three threads. Only the EDT touches the components.*

For progress, `doInBackground` calls `publish(value)`, and Swing calls `process(List<V>)` on the EDT. Swing may gather several `publish` calls into one `process` call, so `process` receives a list, and the final result belongs in `done()`. `setProgress(int)` reports a percentage to `PropertyChangeListener`s, also on the EDT.

> [!DEEPER] Going deeper
> `cancel(true)` [interrupts](/introduction-to-multithreading-in-java#interruption) the worker thread. `doInBackground` should check `isCancelled()` in its loops and return early, and a blocking call such as `Thread.sleep` ends with an `InterruptedException`. After a cancel, `done()` still runs on the EDT, and `get()` throws a `CancellationException`, so `done()` should check `isCancelled()` first. `execute()` runs the workers on a small shared pool of daemon threads; a program that needs more control can pass the worker, which is a `Runnable` and a [`Future`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#futures), to its own executor.

<Quiz id="q7" />

## Menus and dialogs {#menus-dialogs}

A menu bar is a `JMenuBar` that holds `JMenu`s, and a `JMenu` holds `JMenuItem`s, separators made by `addSeparator()`, and submenus, which are `JMenu`s added to a menu. `JCheckBoxMenuItem` and `JRadioButtonMenuItem` give menu entries a check mark. `frame.setJMenuBar(bar)` installs the bar in the layered pane above the content pane, as Figure 1 shows. Menu items are buttons, so they fire `ActionEvent`s. `setMnemonic(KeyEvent.VK_F)` lets the user open the File menu with Alt+F, and `setAccelerator` gives an item a shortcut such as Ctrl+N. When a menu item and a toolbar button do the same thing, one `Action` object (usually a subclass of `AbstractAction`) can serve both, and disabling the action disables both.

`JOptionPane` shows the standard dialogs with static methods. `showMessageDialog` shows a message, `showConfirmDialog` returns `YES_OPTION`, `NO_OPTION` or another option constant, and `showInputDialog` returns the typed text, or `null` when the user cancels. These dialogs are **modal**: the call does not return until the user closes the dialog. The EDT keeps dispatching events meanwhile, because the dialog runs its own [event loop](/reactive-programming-in-java#event-loop), so the windows behind it still repaint. Passing the frame as the first argument centres the dialog on it and keeps it in front. `JDialog` builds custom dialogs, and `JFileChooser` picks files.

A dialog needs a display and a person to answer it, so code that shows one cannot be tested automatically. The library desk therefore keeps the decision in a plain method and passes in the way a message is shown:

- `greeting(String name)` returns "Hello, Asha!" for the name Asha, and "Please enter your name first." for a blank name. It knows nothing about windows.
- The desk takes a `Consumer<String>` called `messages`, and the Greet button's listener passes `greeting(member.getText())` to it.
- On a desktop, `messages` shows a `JOptionPane` message dialog on the frame. In the test it prints the text.

The Exit item works the same way: it runs a `Runnable` that is `frame::dispose` on a desktop. Disposing the frame lets the JVM end normally once nothing else is running, while `System.exit` would stop it at once.

## Models behind the components {#mvc}

The model-view-controller pattern separates the data (model) from the code that draws it (view) and the code that turns input into changes (controller). Swing uses a variant, the **separable model architecture**: each component is view and controller together, its look and feel does the drawing, and the data lives in a separate model object.

Every component has a model. A `JButton` has a `ButtonModel` with flags for pressed, armed and selected; a `ButtonGroup` works by changing these flags. A `JList` has a `ListModel` for the items and a `ListSelectionModel` for the selection. A `JComboBox` has a `ComboBoxModel`, a `JTable` has a `TableModel`, and the text components keep their text in a `Document`.

`new JList<>(array)` builds a read-only model from the array. A list whose items change uses a `DefaultListModel`, which stores the items and fires an event on every change, so that the list repaints itself. A `JTable` asks its `TableModel` for the number of rows and columns, the column names and the value in each cell, and it asks only for the cells it draws, so a table over a million rows paints only the rows on screen. `AbstractTableModel` supplies the listener bookkeeping, and the model calls one of its `fireTable...` methods after every change. Without that call the table keeps showing the old data. Several views can share one model, and a model can be tested without any view.

The desk's table model wraps a list of loans:

```java id="desk-model" title="LibraryDesk.java"
    record Loan(String book, String member) { }

    static class LoanTableModel extends AbstractTableModel {
        private final List<Loan> loans = new ArrayList<>();

        @Override public int getRowCount() { return loans.size(); }
        @Override public int getColumnCount() { return 2; }
        @Override public String getColumnName(int column) {
            return column == 0 ? "Book" : "Member";
        }
        @Override public Object getValueAt(int row, int column) {
            Loan loan = loans.get(row);
            return column == 0 ? loan.book() : loan.member();
        }

        void add(Loan loan) {
            loans.add(loan);
            fireTableRowsInserted(loans.size() - 1, loans.size() - 1);
        }

        void clear() {
            loans.clear();
            fireTableDataChanged();
        }
    }
```

<Quiz id="q8" />

## A library desk {#library-desk}

The desk puts the pieces together: a File menu with New day and Exit, a bar with a member field and the Greet and Check out buttons, the shelf as a `JList` over a `DefaultListModel`, the loans as a `JTable` over the `LoanTableModel`, and a status label. Check out removes the selected book from the shelf model and adds a `Loan` to the table model, and the list and the table update themselves from their models.

When no display is available, the program lays the desk out at 420 by 200 pixels, prints the rectangles (the bar's children indented under it), presses Greet with an empty name and again with "  Asha ", checks out the second book, chooses New day from the menu and finally Exit:

```text id="desk-out" output-of="LibraryDesk"
JPanel        x=  0 y=  0 w=420 h= 37
  "Member"    x= 51 y= 10 w= 50 h= 17
  JTextField  x=106 y=  8 w= 92 h= 21
  Greet       x=203 y=  5 w= 67 h= 27
  Check out   x=275 y=  5 w= 93 h= 27
JList         x=  0 y= 37 w= 54 h=146
JTable        x= 54 y= 37 w=366 h=146
"Ready"       x=  0 y=183 w=420 h= 17
dialog: Please enter your name first.
dialog: Hello, Asha!
status: Emma lent to Asha
shelf model 2, table rows 1, row 0 = Emma/Asha
after New day: shelf model 3, table rows 0
exit requested
```

The bar is a `FlowLayout` panel in the North region, $5 + 27 + 5 = 37$ pixels high. Inside it the rectangles are relative to the bar, and `FlowLayout` centres each child vertically in the row, so the 17-pixel label starts at $5 + (27 - 17)/2 = 10$. The scroll pane around the list takes its preferred width in West, 54 pixels, the table's scroll pane gets the remaining $420 - 54 = 366$ in Center, and the status label sits at $200 - 17 = 183$. The remaining lines come from the greeting logic and from the two models.

![The library desk drawn to scale from the printed rectangles. Across the top, the bar with the Member label, the text field and the Greet and Check out buttons centred in it. Below it on the left, a narrow list of books; on the right, the table with the columns Book and Member; at the bottom, the status label Ready across the full width.](figures/library-desk.svg)

*Figure 5. The library desk: a FlowLayout bar nested in the North region of a BorderLayout.*

<details><summary>Full program</summary>

```java id="desk-full" title="LibraryDesk.java"
import java.awt.BorderLayout;
import java.awt.Component;
import java.awt.Container;
import java.awt.GraphicsEnvironment;
import java.awt.Rectangle;
import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;
import javax.swing.DefaultListModel;
import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JMenu;
import javax.swing.JMenuBar;
import javax.swing.JMenuItem;
import javax.swing.JOptionPane;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.SwingUtilities;
import javax.swing.WindowConstants;
import javax.swing.table.AbstractTableModel;

public class LibraryDesk {
    record Loan(String book, String member) { }

    static class LoanTableModel extends AbstractTableModel {
        private final List<Loan> loans = new ArrayList<>();

        @Override public int getRowCount() { return loans.size(); }
        @Override public int getColumnCount() { return 2; }
        @Override public String getColumnName(int column) {
            return column == 0 ? "Book" : "Member";
        }
        @Override public Object getValueAt(int row, int column) {
            Loan loan = loans.get(row);
            return column == 0 ? loan.book() : loan.member();
        }

        void add(Loan loan) {
            loans.add(loan);
            fireTableRowsInserted(loans.size() - 1, loans.size() - 1);
        }

        void clear() {
            loans.clear();
            fireTableDataChanged();
        }
    }

    static String greeting(String name) {
        String trimmed = name.strip();
        return trimmed.isEmpty() ? "Please enter your name first." : "Hello, " + trimmed + "!";
    }

    private static final List<String> CATALOG = List.of("Dune", "Emma", "Ivanhoe");
    private final DefaultListModel<String> shelf = new DefaultListModel<>();
    private final LoanTableModel loans = new LoanTableModel();
    private final JList<String> shelfList = new JList<>(shelf);
    private final JTable loanTable = new JTable(loans);
    private final JTextField member = new JTextField(8);
    private final JButton greet = new JButton("Greet");
    private final JButton checkOut = new JButton("Check out");
    private final JLabel status = new JLabel("Ready");
    private final Consumer<String> messages;   // a dialog on a desktop

    LibraryDesk(Consumer<String> messages) {
        this.messages = messages;
        shelf.addAll(CATALOG);
        greet.addActionListener(e -> messages.accept(greeting(member.getText())));
        checkOut.addActionListener(e -> checkOutSelected());
    }

    void checkOutSelected() {
        String book = shelfList.getSelectedValue();
        String name = member.getText().strip();
        if (book == null || name.isEmpty()) {
            status.setText("Pick a book and type a member name");
            return;
        }
        shelf.removeElement(book);
        loans.add(new Loan(book, name));
        status.setText(book + " lent to " + name);
    }

    void newDay() {
        loans.clear();
        shelf.clear();
        shelf.addAll(CATALOG);
        status.setText("Ready");
    }

    JMenuBar createMenuBar(Runnable exit) {
        JMenuItem newDayItem = new JMenuItem("New day");
        newDayItem.addActionListener(e -> newDay());
        JMenuItem exitItem = new JMenuItem("Exit");
        exitItem.addActionListener(e -> exit.run());
        JMenu file = new JMenu("File");
        file.add(newDayItem);
        file.addSeparator();
        file.add(exitItem);
        JMenuBar bar = new JMenuBar();
        bar.add(file);
        return bar;
    }

    JPanel createContent() {
        JPanel top = new JPanel();                     // FlowLayout
        top.add(new JLabel("Member"));
        top.add(member);
        top.add(greet);
        top.add(checkOut);
        JPanel content = new JPanel(new BorderLayout());
        content.add(top, BorderLayout.NORTH);
        content.add(new JScrollPane(shelfList), BorderLayout.WEST);
        content.add(new JScrollPane(loanTable), BorderLayout.CENTER);
        content.add(status, BorderLayout.SOUTH);
        return content;
    }

    static void showInWindow() {
        JFrame frame = new JFrame("Library desk");
        LibraryDesk desk = new LibraryDesk(text -> JOptionPane.showMessageDialog(frame, text));
        frame.setDefaultCloseOperation(WindowConstants.DISPOSE_ON_CLOSE);
        frame.setJMenuBar(desk.createMenuBar(frame::dispose));
        frame.setContentPane(desk.createContent());
        frame.pack();
        frame.setVisible(true);
    }

    public static void main(String[] args) throws Exception {
        if (!GraphicsEnvironment.isHeadless()) {
            SwingUtilities.invokeLater(LibraryDesk::showInWindow);
            return;
        }
        SwingUtilities.invokeAndWait(LibraryDesk::drive);
    }

    private static void drive() {
        LibraryDesk desk = new LibraryDesk(text -> System.out.println("dialog: " + text));
        JMenuBar bar = desk.createMenuBar(() -> System.out.println("exit requested"));
        JPanel content = desk.createContent();
        content.setSize(420, 200);
        layoutAll(content);
        printBounds(content, "");
        desk.greet.doClick();
        desk.member.setText("  Asha ");
        desk.greet.doClick();
        desk.shelfList.setSelectedIndex(1);
        desk.checkOut.doClick();
        System.out.println("status: " + desk.status.getText());
        System.out.println("shelf model " + desk.shelf.size() + ", table rows "
                + desk.loanTable.getRowCount() + ", row 0 = " + desk.loanTable.getValueAt(0, 0)
                + "/" + desk.loanTable.getValueAt(0, 1));
        JMenu file = bar.getMenu(0);
        file.getItem(0).doClick();
        System.out.println("after New day: shelf model " + desk.shelf.size()
                + ", table rows " + desk.loanTable.getRowCount());
        file.getItem(2).doClick();
    }

    static void layoutAll(Container container) {
        container.doLayout();
        for (Component child : container.getComponents()) {
            if (child instanceof JPanel panel) {
                layoutAll(panel);
            }
        }
    }

    static void printBounds(Container container, String indent) {
        for (Component child : container.getComponents()) {
            Rectangle r = child.getBounds();
            System.out.printf("%-13s x=%3d y=%3d w=%3d h=%3d%n", indent + describe(child),
                    r.x, r.y, r.width, r.height);
            if (child instanceof JPanel panel) {
                printBounds(panel, indent + "  ");
            }
        }
    }

    static String describe(Component c) {
        return switch (c) {
            case JButton b -> b.getText();
            case JLabel l -> "\"" + l.getText() + "\"";
            case JScrollPane s -> s.getViewport().getView().getClass().getSimpleName();
            default -> c.getClass().getSimpleName();
        };
    }
}
```

</details>

### Testing and debugging event code {#testing}

The programs in this chapter follow a testable pattern.

- Build the user interface in a method that returns a panel, and keep the window code in a separate method.
- In a test, run everything on the EDT with `invokeAndWait`, and drive the components as a user would: `doClick()`, `setText`, `setSelectedIndex`, `postActionEvent()` and `dispatchEvent` with a `MouseEvent`.
- Afterwards, check the models and the texts of the components.
- Keep dialogs and the end of the program behind a `Consumer` or a `Runnable`, so that a test can replace them.
- On a build server, run the tests in headless mode, which Java picks automatically on Linux when no display is set and which `-Djava.awt.headless=true` forces.

Event bugs have a few common causes. A listener that never runs was often added to a different object from the one on screen. A listener that runs twice was registered twice, since every `addActionListener` call adds one more. A frozen window has a listener doing slow work on the EDT; a `jstack` thread dump shows what the thread `AWT-EventQueue-0` is doing. A change that never appears usually means a missing `revalidate()` or a model that changed without calling a `fire` method.

## JavaFX, the newer toolkit {#javafx}

JavaFX is the other desktop toolkit for Java. It draws a hardware-accelerated scene graph, styles it with CSS, describes screens in FXML and binds properties to each other. It has its own single UI thread, with `Platform.runLater` in the role of `invokeLater`. Since Java 11 it is developed separately from the JDK as OpenJFX and added to a project as a library, and `JFXPanel` and `SwingNode` let the two toolkits share a window. Swing remains in the JDK and is maintained. Both toolkits follow the rules of this chapter: one UI thread, slow work in the background and data in models.

The next chapter leaves the desktop for the network, starting with [UDP sockets](/socket-programming-in-java-understanding-udp-communication).
