---
title: "Reflection, Annotations and Class Loaders: Building a Plugin System"
slug: "dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection"
date: "2024-11-18T10:48:31.196Z"
updated: "2026-12-14"
description: "How a Java program can load code it has never seen: reflection, custom annotations, class loaders and their delegation, plugin jars with URLClassLoader, ServiceLoader, unloading, a small annotation-driven injector and module layers."
tags: [java, reflection, annotations, classloader, urlclassloader, serviceloader, plugins, dependency-injection, modules]
series: "Java"
series_order: 71
teaches: [reflection-class-forname, reflective-instantiation, custom-annotations-retention-target, classloader-delegation-model, urlclassloader, parent-first-vs-child-first, shared-api-classloader, serviceloader-spi, classloader-leaks-and-unloading, annotation-driven-injection, jpms-layers-overview]
mentions: [record-reflection, sealed-reflection, class-loading-linking-initialization, class-initialization-timing, gc-roots-and-reachability, reference-types-soft-weak-phantom, dependency-injection-styles, jpms-modules-overview, service-loader-driver-registration, try-with-resources]
prerequisites: [java-interfaces-and-abstract-classes, jpms-modules-overview, class-loading-linking-initialization, method-references]
merged_from: [dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection]
---

An editor that accepts language plugins, a payment service with one adapter per bank, and a build tool with third-party tasks all have the same shape. The core program is compiled once and knows only an interface. The classes that implement it arrive later, as jar files, and the program finds out their names from a configuration file or by searching. The `new` operator cannot help here, because `new UpperFilter()` needs the class at compile time.

Java solves this with three mechanisms that this chapter builds up one at a time. **Reflection** lets a program handle classes, constructors, methods and fields as objects and use them by name. **Annotations** attach labels to code that a program can read through reflection. **Class loaders** decide where the bytes of a class come from, and a new loader can read classes from a jar the program has never seen. With these three a short host program can load plugins, and a few dozen lines give a dependency injector that works the way Spring's does.

**Prerequisites:** [interfaces](/java-interfaces-and-abstract-classes), [packages and modules](/packages-nested-classes-and-access-control-in-java#modules), and how the JVM [loads, links and initializes a class](/inside-the-jvm-memory-class-loading-and-gc#class-loading).

## Reflection: using a class by its name {#reflection}

Every class the JVM has loaded is described by one object of type `Class`. You can get it from a class literal (`String.class`), from an object (`text.getClass()`), or from a name held in a string with `Class.forName`. The last one is what a plugin host needs, since the name comes from a file at run time. From a `Class` object you can reach its constructors, methods and fields, each again as an object (`Constructor`, `Method`, `Field` in `java.lang.reflect`), and call or set them.

The program below never mentions `Counter` in its code. It receives the name as its first command-line argument, here `Counter`, and does everything through reflection. `Counter` has a static initializer that prints a line, so the output shows exactly when the class is initialized.

```java title="Reflect.java"
import java.lang.reflect.Field;
import java.lang.reflect.Method;

class Counter {
    static { System.out.println("Counter initialized"); }
    private int count = 40;
    public void add(int amount) { count += amount; }
    @Override public String toString() { return "Counter[" + count + "]"; }
}

public class Reflect {
    public static void main(String[] args) throws Exception {
        ClassLoader loader = Reflect.class.getClassLoader();
        Class<?> type = loader.loadClass(args[0]);
        System.out.println("loaded " + type.getName());
        type = Class.forName(args[0], true, loader);

        Object counter = type.getDeclaredConstructor().newInstance();
        Method add = type.getMethod("add", int.class);
        add.invoke(counter, 2);
        System.out.println(counter);

        Field count = type.getDeclaredField("count");
        count.setAccessible(true);
        count.setInt(counter, 100);
        System.out.println("count = " + count.getInt(counter));
    }
}
```

```text id="reflect-out" output-of="Reflect"
loaded Counter
Counter initialized
Counter[42]
count = 100
```

The first two lines answer a classic interview question about `Class.forName` and `ClassLoader.loadClass`. Both find the class and load it if needed, but `loadClass` stops there: the class is loaded and its static initializer has not run, so "loaded Counter" appears without "Counter initialized". `Class.forName(name, true, loader)` also initializes the class, which runs the static initializer. The one-argument `Class.forName(name)` initializes too and uses the loader of the class that calls it. Initialization matters for plugins because a class may register itself in a static initializer ([JDBC drivers](/introduction-to-jdbc#finding-a-driver) register themselves with `DriverManager` this way, which is why older code called `Class.forName` on the driver class), and such a class does nothing until it is initialized.

The rest of the program creates and uses an object:

- `type.getDeclaredConstructor()` finds the constructor with no parameters, and `newInstance()` calls it. The older `Class.newInstance()` is deprecated since Java 9 because it can throw checked exceptions that its signature does not declare.
- `getMethod("add", int.class)` finds a public method by name and parameter types, including methods inherited from superclasses. `getDeclaredMethod` finds any method declared in the class itself, private ones included, and no inherited ones. The same pair exists for fields and constructors.
- `invoke(counter, 2)` calls the method on `counter` with the argument 2, so the count goes from 40 to 42. If the method itself throws, `invoke` wraps that exception in an `InvocationTargetException`, and `getCause()` returns the original.
- `count` is private. Reading it reflectively without `setAccessible(true)` throws `IllegalAccessException`; with it, the program reads and writes the field directly.

Reflection costs something in return for this freedom. A misspelled method name compiles and fails only at run time with `NoSuchMethodException`, every argument and result travels as `Object`, and a reflective call is slower than a direct one unless the JIT can optimize it.

**`setAccessible` and modules.** `setAccessible(true)` works on `Counter` because both classes sit in the same unnamed module. It does not open the JDK's own internals. Calling it on the private field `value` of `String` throws `InaccessibleObjectException`, because the module `java.base` does not open the package `java.lang` to other modules. Since Java 17 this strong encapsulation can no longer be switched off globally; what remains is the launch option `--add-opens` (or the `Add-Opens` attribute in an executable jar's manifest), which whoever starts the JVM gives for one package at a time and names who may reach in, for example `java.base/java.lang=ALL-UNNAMED` for class-path code. A module of your own can open a package to reflection with [`opens`](/packages-nested-classes-and-access-control-in-java#modules) in its `module-info.java`, which is how frameworks reach private fields in application code.

> [!DEEPER] Going deeper
> Reflection also describes the newer kinds of classes. A record's components come back in declaration order from `getRecordComponents()`, which [the records chapter](/java-records#reflection) uses to rebuild a record generically, and a sealed class lists its permitted subclasses with `getPermittedSubclasses()`, covered in [sealed types](/sealed-types). Arrays have classes too: `Class.forName("[Ljava.lang.String;")` returns the class of `String[]`, while `ClassLoader.loadClass` with the same name throws `ClassNotFoundException`, because array classes are created by the JVM and never loaded from a file.

<Quiz id="q1" />

## Annotations: labels a program can read {#annotations}

An annotation is a label attached to a declaration, such as `@Override` on a method. Labels by themselves do nothing. Something has to read them: the compiler (for `@Override`), a build-time tool, or the running program through reflection. For plugins and injection we need the third kind, so the label must survive until run time.

You declare an annotation type with `@interface`. Here are the two annotations of the injector built in the next section, followed by a class that uses them:

```java id="annotations-java"
@Retention(RetentionPolicy.RUNTIME)
@Target(ElementType.TYPE)
@interface Component {
    String value();
}

@Retention(RetentionPolicy.RUNTIME)
@Target(ElementType.FIELD)
@interface Inject {
    String value() default "";
}

@Component("orders")
class OrderService {
    @Inject("sms") private Notifier notifier;
    @Inject private PriceList prices;

    void order(int item) {
        notifier.send("Asha", "item " + item + " costs " + prices.priceOf(item));
    }
}
```

The parts of a declaration:

- **Elements** look like methods without parameters. `Component` has one element, `value`, that every use must supply. `Inject` gives its element a default, so `@Inject` alone means `@Inject("")`. An element named `value` can be set without writing its name, as in `@Component("orders")`; any other element is written as `name = ...`. Element types are limited to primitives, `String`, `Class`, enums, annotations and arrays of these, and `null` is not a legal value, which is why an empty string is the usual way to say "not given".
- **`@Retention`** says how long the label lives. `SOURCE` labels are dropped by the compiler (`@Override` is one). `CLASS` labels are written into the class file but are not visible to reflection. `RUNTIME` labels can be read while the program runs. The default, when `@Retention` is missing, is `CLASS`, and this is a common bug: an annotation declared without `@Retention` compiles and can be placed everywhere, but `getAnnotation` returns `null` for it at run time.
- **`@Target`** says where the label may appear: `TYPE` for classes and interfaces, `FIELD`, `METHOD`, `PARAMETER`, `CONSTRUCTOR` and a few more. Putting `@Inject` on a method is then a compile error. Without `@Target`, an annotation is allowed on any declaration.

To read an annotation, ask the reflective object for it. `type.getAnnotation(Component.class)` returns the `Component` label of a class, or `null` if it has none, and `field.isAnnotationPresent(Inject.class)` gives a yes or no. The returned object implements the annotation type, so `component.value()` is an ordinary method call that returns `"orders"`.

<Quiz id="q2" />

## A small dependency injector {#injector}

`OrderService` above needs a `Notifier` and a `PriceList` but does not create them. **Dependency injection** moves that job to a container: the container creates every component, finds the fields marked `@Inject`, and fills them with the right objects. `OrderService` then depends only on the two interfaces, and the choice of implementation lives in one place.

The container receives the component classes as an explicit list. Frameworks such as Spring find them instead by scanning packages on the class path: they list the class files under a package, read each file's annotations without loading the class, and load only the annotated ones. That needs a class-file reader and a lot of file handling, so an explicit list keeps the reflection visible here. Its constructor does all the work:

```java id="container-java"
    Container(List<Class<?>> classes) throws ReflectiveOperationException {
        for (Class<?> type : classes) {
            Component component = type.getAnnotation(Component.class);
            if (component == null) throw new IllegalArgumentException(type + " is not a @Component");
            components.put(component.value(), type.getDeclaredConstructor().newInstance());
        }
        for (Object target : components.values()) {
            for (Field field : target.getClass().getDeclaredFields()) {
                Inject inject = field.getAnnotation(Inject.class);
                if (inject == null) continue;
                Object value = inject.value().isEmpty()
                        ? findByType(field.getType())
                        : components.get(inject.value());
                if (!field.getType().isInstance(value)) throw new IllegalStateException("cannot inject " + field);
                field.setAccessible(true);
                field.set(target, value);
            }
        }
    }
```

The first loop creates one instance of each class and stores it in the map `components` under its `@Component` name. The second loop visits every field of every component. A field with `@Inject("sms")` receives the component named `sms`. A field with a plain `@Inject` is matched by type: `findByType` collects the components that are instances of the field's type and accepts the result only if there is exactly one. The `isInstance` check rejects a name that is missing or names a component of the wrong type, before `field.set` could fail with a less helpful message.

Given `EmailNotifier`, `SmsNotifier`, `FixedPrices` and `OrderService`, the program asks the container for `orders` and calls `order(101)`. It prints `SMS to Asha: item 101 costs 40`: the notifier was chosen by name and the price list, the only `PriceList`, by type. A second container holds both notifiers and an `AuditLog` whose notifier field has a plain `@Inject`. Construction fails with `2 candidates for Notifier`, because the type alone does not say which notifier is meant.

<details><summary>Full program</summary>

```java title="Injector.java"
import java.lang.annotation.ElementType;
import java.lang.annotation.Retention;
import java.lang.annotation.RetentionPolicy;
import java.lang.annotation.Target;
import java.lang.reflect.Field;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

@Retention(RetentionPolicy.RUNTIME)
@Target(ElementType.TYPE)
@interface Component {
    String value();
}

@Retention(RetentionPolicy.RUNTIME)
@Target(ElementType.FIELD)
@interface Inject {
    String value() default "";
}

@Component("orders")
class OrderService {
    @Inject("sms") private Notifier notifier;
    @Inject private PriceList prices;

    void order(int item) {
        notifier.send("Asha", "item " + item + " costs " + prices.priceOf(item));
    }
}

interface Notifier {
    void send(String to, String text);
}

interface PriceList {
    int priceOf(int item);
}

@Component("email")
class EmailNotifier implements Notifier {
    public void send(String to, String text) {
        System.out.println("email to " + to + ": " + text);
    }
}

@Component("sms")
class SmsNotifier implements Notifier {
    public void send(String to, String text) {
        System.out.println("SMS to " + to + ": " + text);
    }
}

@Component("prices")
class FixedPrices implements PriceList {
    public int priceOf(int item) {
        return item == 101 ? 40 : 25;
    }
}

@Component("audit")
class AuditLog {
    @Inject private Notifier notifier;
}

class Container {
    private final Map<String, Object> components = new LinkedHashMap<>();

    Container(List<Class<?>> classes) throws ReflectiveOperationException {
        for (Class<?> type : classes) {
            Component component = type.getAnnotation(Component.class);
            if (component == null) throw new IllegalArgumentException(type + " is not a @Component");
            components.put(component.value(), type.getDeclaredConstructor().newInstance());
        }
        for (Object target : components.values()) {
            for (Field field : target.getClass().getDeclaredFields()) {
                Inject inject = field.getAnnotation(Inject.class);
                if (inject == null) continue;
                Object value = inject.value().isEmpty()
                        ? findByType(field.getType())
                        : components.get(inject.value());
                if (!field.getType().isInstance(value)) throw new IllegalStateException("cannot inject " + field);
                field.setAccessible(true);
                field.set(target, value);
            }
        }
    }

    private Object findByType(Class<?> type) {
        List<Object> found = components.values().stream().filter(type::isInstance).toList();
        if (found.size() != 1) throw new IllegalStateException(found.size() + " candidates for " + type.getSimpleName());
        return found.get(0);
    }

    <T> T get(String name, Class<T> type) {
        return type.cast(components.get(name));
    }
}

public class Injector {
    public static void main(String[] args) throws ReflectiveOperationException {
        Container container = new Container(List.of(
                EmailNotifier.class, SmsNotifier.class, FixedPrices.class, OrderService.class));
        container.get("orders", OrderService.class).order(101);

        try {
            new Container(List.of(EmailNotifier.class, SmsNotifier.class, AuditLog.class));
        } catch (IllegalStateException e) {
            System.out.println("error: " + e.getMessage());
        }
    }
}
```

```text id="injector-out" output-of="Injector"
SMS to Asha: item 101 costs 40
error: 2 candidates for Notifier
```

</details>

Switching `OrderService` to e-mail means editing `@Inject("sms")` and recompiling `OrderService`, because the name sits in its source. The container gives a single place to decide, which is all injection promises. To choose without touching any source, the name must come from outside the code, from a configuration file, a command-line option or an environment variable, and Spring offers all three.

Spring's container follows the same plan with more care. `@Component` marks a class, `@Autowired` (or the standard `@Inject`) marks what to fill, and `@Qualifier("sms")` picks among several candidates, which is exactly the ambiguity seen above. Spring also creates its components eagerly at start-up by default and recommends **[constructor injection](/functional-architecture#di)**: the dependencies become constructor parameters stored in final fields, so an object cannot exist half-wired and a test can construct it without the container. The [Spring Boot chapter](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) continues from here.

<Quiz id="q3" />

## Class loaders and delegation {#class-loaders}

So far every class came from the program's own class path. A plugin's classes live elsewhere, and a **class loader** is the object that finds the bytes of a class and turns them into a `Class`. Every JVM starts with three:

- The **bootstrap loader** is built into the JVM and loads the core modules such as `java.base` (`String`, `List`, `Object`). Java represents it as `null`, so `String.class.getClassLoader()` returns `null`.
- The **platform loader** loads the Java SE modules that the bootstrap loader does not, such as `java.sql`, and some JDK modules. It replaced the older extension loader in Java 9.
- The **application loader**, also called the system loader, loads the classes on the class path and the module path: your program and its libraries, and also the JDK's tool modules such as `jdk.compiler`.

Each loader has a parent: application to platform to bootstrap. When a loader is asked for a class, it follows **parent-first delegation**:

1. If this loader has already loaded the class, it returns the same `Class` object.
2. Otherwise it asks its parent, which applies the same steps.
3. Only if the parent cannot find the class does the loader search its own locations, in the method `findClass`.

![A vertical chain of four boxes. At the top the bootstrap loader, labelled java.base, with String and Object. Below it the platform loader, java.sql, with java.sql.Date. Below it the application loader, the class path, with Host, TextFilter and Loaders. At the bottom a plugin loader, plugin jars, with UpperFilter and ReverseFilter. Arrows on the left go upward, labelled 1. ask the parent first. Arrows on the right go downward, labelled 2. search own locations if the parent fails.](figures/loader-tree.svg)

*Figure 1. The built-in loaders and a plugin loader below them. A request travels up to the bootstrap loader first; each loader searches its own locations only after its parents have failed.*

Delegation has two purposes. Core classes cannot be replaced: if a jar contains its own `java/lang/String.class`, that copy is not used, because the bootstrap loader answers first. An attempt to define a class in a package whose name starts with `java.` from an ordinary loader fails with a `SecurityException` whose message is "Prohibited package name". And a class that several loaders can see is loaded only once, by the highest loader that has it, so everyone shares the same copy.

That second point matters because of a rule that surprises many programmers. **At run time a class is identified by its name together with the loader that defined it.** The same class file defined by two loaders gives two different classes that happen to share a name, and an object of one cannot be cast to the other. The next program shows this:

```java title="Loaders.java"
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Path;

public class Loaders {
    public static void main(String[] args) throws Exception {
        System.out.println("String     " + name(String.class.getClassLoader()));
        System.out.println("sql.Date   " + name(java.sql.Date.class.getClassLoader()));
        System.out.println("Loaders    " + name(Loaders.class.getClassLoader()));
        System.out.println("its parent " + name(Loaders.class.getClassLoader().getParent()));

        URL[] here = {Path.of(".").toUri().toURL()};
        try (URLClassLoader other = new URLClassLoader("other", here, ClassLoader.getPlatformClassLoader())) {
            Class<?> twin = other.loadClass("Loaders");
            System.out.println("same name: " + twin.getName().equals(Loaders.class.getName()));
            System.out.println("same class: " + (twin == Loaders.class));
            Object instance = twin.getDeclaredConstructor().newInstance();
            Loaders cast = (Loaders) instance;
        } catch (ClassCastException e) {
            System.out.println(e.getMessage());
        }
    }

    static String name(ClassLoader loader) {
        return loader == null ? "bootstrap" : loader.getName();
    }
}
```

```text id="loaders-out" output-of="Loaders"
String     bootstrap
sql.Date   platform
Loaders    app
its parent platform
same name: true
same class: false
class Loaders cannot be cast to class Loaders (Loaders is in unnamed module of loader 'other' @18b4aac2; Loaders is in unnamed module of loader 'app')
```

The loader `other` reads classes from the current directory, where `Loaders.class` lies, and its parent is the platform loader. Asked for `Loaders`, it delegates, the platform and bootstrap loaders do not have it, so `other` defines a second `Loaders` from the same file. The cast then fails with a message that is worth learning to read: "class X cannot be cast to class X" always means two loaders defined X, and the text in parentheses names both of them.

> [!DEEPER] Going deeper
> Package-private access also depends on the loader. A **runtime package** is a package name together with a defining loader, so two classes in the package `com.example` loaded by different loaders are in different runtime packages and cannot use each other's package-private members. Reflection then fails with `IllegalAccessException` even though the source code compiled. Custom loaders should override `findClass` and leave `loadClass` alone, which keeps delegation intact; a loader that can load classes in parallel calls `registerAsParallelCapable()` in a static initializer, and `URLClassLoader` already does.

<Quiz id="q4" />

## Loading plugins from jars {#urlclassloader}

Now the plugin system itself. It is split into three jars:

- `api.jar` holds the contract, the interface `TextFilter` with one method, `String apply(String text)`.
- `host.jar` holds the host program, compiled against `api.jar` only.
- Each plugin jar in the folder `plugins` holds one implementation, compiled against `api.jar`: `upper.jar` has `UpperFilter`, and `reverse.jar` has `ReverseFilter`.

The host reads a properties file that lists the plugin jars and names the class to use. It creates a `URLClassLoader` over the jars, gives it a name and a parent, loads the class by name and casts the new object to `TextFilter`:

```java id="host-java"
        Properties config = new Properties();
        try (Reader in = Files.newBufferedReader(Path.of(args[0]))) {
            config.load(in);
        }
        List<URL> urls = new ArrayList<>();
        for (String jar : config.getProperty("plugin.jars").split(",")) {
            urls.add(Path.of(jar.trim()).toUri().toURL());
        }
        ClassLoader parent = Host.class.getClassLoader();
        URLClassLoader loader = new URLClassLoader("plugins", urls.toArray(new URL[0]), parent);

        ServiceLoader.load(TextFilter.class, loader).stream()
                .forEach(provider -> System.out.println("found " + provider.type().getName()));

        String className = config.getProperty("filter.class");
        try {
            Class<?> type = Class.forName(className, true, loader);
            TextFilter filter = type.asSubclass(TextFilter.class).getDeclaredConstructor().newInstance();
            System.out.println("using " + type.getName() + " from loader " + type.getClassLoader().getName());
            System.out.println(filter.apply("plugins at run time"));
        } catch (ClassNotFoundException e) {
            System.out.println("no such plugin class: " + e.getMessage());
        }
```

The two `ServiceLoader` lines are explained [two sections below](#serviceloader); they list every plugin the jars announce. Here is the host with three configuration files. The first names `UpperFilter`, the second names `ReverseFilter` and is otherwise the same, and the third contains a typo in the jar's file name:

```console id="plugin-session" output-of="plugins"
$ cat upper.properties
plugin.jars=plugins/reverse.jar, plugins/upper.jar
filter.class=com.example.upper.UpperFilter
$ java -cp api.jar:host.jar com.example.host.Host upper.properties
found com.example.reverse.ReverseFilter
found com.example.upper.UpperFilter
using com.example.upper.UpperFilter from loader plugins
PLUGINS AT RUN TIME
$ java -cp api.jar:host.jar com.example.host.Host reverse.properties
found com.example.reverse.ReverseFilter
found com.example.upper.UpperFilter
using com.example.reverse.ReverseFilter from loader plugins
emit nur ta snigulp
$ cat typo.properties
plugin.jars=plugins/uper.jar
filter.class=com.example.upper.UpperFilter
$ java -cp api.jar:host.jar com.example.host.Host typo.properties
no such plugin class: com.example.upper.UpperFilter
```

<details><summary>Full program: the API, a plugin and the build</summary>

```java id="api-java"
package com.example.api;

public interface TextFilter {
    String apply(String text);
}
```

```java id="upper-java"
package com.example.upper;

import com.example.api.TextFilter;

public class UpperFilter implements TextFilter {
    @Override
    public String apply(String text) {
        return text.toUpperCase();
    }
}
```

Inside `upper.jar`, the folder `META-INF/services` holds a file named `com.example.api.TextFilter` with one line:

```text id="services-file"
com.example.upper.UpperFilter
```

```java id="host-full"
package com.example.host;

import com.example.api.TextFilter;
import java.io.Reader;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Properties;
import java.util.ServiceLoader;

public class Host {
    public static void main(String[] args) throws Exception {
        Properties config = new Properties();
        try (Reader in = Files.newBufferedReader(Path.of(args[0]))) {
            config.load(in);
        }
        List<URL> urls = new ArrayList<>();
        for (String jar : config.getProperty("plugin.jars").split(",")) {
            urls.add(Path.of(jar.trim()).toUri().toURL());
        }
        ClassLoader parent = Host.class.getClassLoader();
        URLClassLoader loader = new URLClassLoader("plugins", urls.toArray(new URL[0]), parent);

        ServiceLoader.load(TextFilter.class, loader).stream()
                .forEach(provider -> System.out.println("found " + provider.type().getName()));

        String className = config.getProperty("filter.class");
        try {
            Class<?> type = Class.forName(className, true, loader);
            TextFilter filter = type.asSubclass(TextFilter.class).getDeclaredConstructor().newInstance();
            System.out.println("using " + type.getName() + " from loader " + type.getClassLoader().getName());
            System.out.println(filter.apply("plugins at run time"));
        } catch (ClassNotFoundException e) {
            System.out.println("no such plugin class: " + e.getMessage());
        }
    }
}
```

The build compiles each part against `api.jar` and packs it; `ReverseFilter` is built like `UpperFilter`:

```sh id="plugin-build"
javac -d build/api src/api/com/example/api/TextFilter.java
jar --create --file api.jar -C build/api .
javac -d build/host -cp api.jar src/host/com/example/host/Host.java
jar --create --file host.jar -C build/host .
javac -d build/upper -cp api.jar src/upper/com/example/upper/UpperFilter.java
jar --create --file plugins/upper.jar -C build/upper . -C src/upper META-INF/services
```

</details>

Switching from upper case to reversed text needed no recompilation and no change to the host, only a different line in a properties file, and adding a third filter would need only a new jar and a new line.

**The shared API must come from the parent.** The plugin loader's parent is the application loader, which has `api.jar` on its class path. When `UpperFilter` is defined, the JVM needs its interface `TextFilter`; the plugin loader delegates the request upward and receives the very `TextFilter` class that the host was compiled against. That is why the cast in the host succeeds. The plugin jars deliberately contain no copy of `TextFilter`. If a loader defined its own copy, the plugin would implement a different `TextFilter` and the host's cast would throw `ClassCastException`, exactly as in the `Loaders` program.

![Top panel, labelled works: the application loader holds TextFilter and Host; the plugin loader below it holds UpperFilter, with an arrow from UpperFilter up to the shared TextFilter labelled implements, and the host's cast marked as succeeding. Bottom panel, labelled fails: the application loader holds TextFilter and Host; a plugin loader with no parent holds UpperFilter and its own copy of TextFilter, UpperFilter implements the copy, and the host's cast to its TextFilter is marked ClassCastException.](figures/shared-api.svg)

*Figure 2. Top: the plugin loader gets `TextFilter` from its parent, so the plugin implements the host's interface. Bottom: a loader with its own copy of the interface produces a class the host cannot cast.*

The run with the typo shows another detail. A `URLClassLoader` does not check that its jar files exist: a missing jar is silently a location with no classes. The mistake therefore surfaces as a `ClassNotFoundException` for the plugin class, with no `FileNotFoundException` anywhere, and a careful host checks the paths itself and reports a clear message. Two more rules about the loader: it reads classes from jars and directories, but cannot read a jar nested inside another jar (frameworks such as Spring Boot ship their own loader for that), and it should stay open as long as any plugin class may still load further classes or resources. Closing it with `close()` releases the open jar files, and a later request for a class that was not loaded yet fails.

<Quiz id="q5" />

## Child-first loaders and version conflicts {#child-first}

Parent-first delegation has a cost. Suppose the host has version 1.0 of a library on its class path, and a plugin bundles version 2.0 of the same library inside its jar. When the plugin asks for the library class, its loader delegates to the application loader, which has version 1.0, so the plugin silently runs against the wrong version.

A **child-first** loader reverses the order for most classes: it searches its own jars first and asks the parent only when it does not have the class. Servlet containers such as Tomcat give each web application a loader of this kind. A child-first loader still has to send two kinds of class to the parent first:

- `java.*` classes, which only the bootstrap and platform loaders may define, and the other platform classes (`javax.*`, `jdk.*`), so that host and plugin share one copy of each;
- the shared API, here the package `com.example.api`, for the reason Figure 2 shows.

The loader below overrides `loadClass` (an exception to the "override `findClass`" rule, because the order itself is what changes). It looks for the class file in its own jars, defines it if found and not on the parent-first list, and otherwise delegates as usual:

<details><summary>Full program: a child-first loader compared with parent-first and no parent</summary>

```java id="child-first-java"
import java.net.URL;
import java.net.URLClassLoader;
import java.util.List;

public class ChildFirstLoader extends URLClassLoader {
    private final List<String> parentFirst;

    public ChildFirstLoader(URL[] urls, ClassLoader parent, List<String> parentFirst) {
        super(urls, parent);
        this.parentFirst = parentFirst;
    }

    @Override
    protected Class<?> loadClass(String name, boolean resolve) throws ClassNotFoundException {
        synchronized (getClassLoadingLock(name)) {
            Class<?> type = findLoadedClass(name);
            boolean mine = findResource(name.replace('.', '/') + ".class") != null;
            if (type == null && mine && !isParentFirst(name)) {
                type = findClass(name);
            }
            if (type == null) {
                type = super.loadClass(name, false);
            }
            if (resolve) {
                resolveClass(type);
            }
            return type;
        }
    }

    private boolean isParentFirst(String name) {
        return name.startsWith("java.") || parentFirst.stream().anyMatch(name::startsWith);
    }
}
```

The test loads the plugin `ShoutFilter`, which calls the library class `Version`, in four ways. `shout.jar` holds the plugin and version 2.0 of the library; `shout-with-api.jar` holds the same plus a copy of `TextFilter`. The application class path has `api.jar` and version 1.0 of the library. `OldIsolatedLoader` delegates only names that start with `java.` and searches its jar for everything else.

```java id="isolation-java"
    public static void main(String[] args) throws Exception {
        URL[] shout = {Path.of("shout.jar").toUri().toURL()};
        URL[] shoutWithApi = {Path.of("shout-with-api.jar").toUri().toURL()};
        ClassLoader app = Isolation.class.getClassLoader();

        run("parent-first:", new URLClassLoader(shout, app));
        run("child-first: ", new ChildFirstLoader(shout, app, List.of("com.example.api.")));
        run("null parent, API copy in jar:", new URLClassLoader(shoutWithApi, null));
        run("null parent, no API in jar:  ", new URLClassLoader(shout, null));
        try {
            new URLClassLoader(shout, null).loadClass("java.sql.Date");
        } catch (ClassNotFoundException e) {
            System.out.println("null parent, java.sql.Date:   " + e);
        }
        try {
            new OldIsolatedLoader(shout[0]).loadClass("javax.xml.parsers.DocumentBuilderFactory");
        } catch (ClassNotFoundException e) {
            System.out.println("only java.* delegated:        " + e);
        }
    }

    static void run(String label, ClassLoader loader) throws ReflectiveOperationException {
        try {
            Object plugin = Class.forName(PLUGIN, true, loader).getDeclaredConstructor().newInstance();
            TextFilter filter = (TextFilter) plugin;
            System.out.println(label + " " + filter.apply("shout"));
        } catch (ClassCastException | NoClassDefFoundError e) {
            System.out.println(label + " " + e);
        }
    }
```

```text id="isolation-out" output-of="isolation"
parent-first: SHOUT! (lib 1.0)
child-first:  SHOUT! (lib 2.0)
null parent, API copy in jar: java.lang.ClassCastException: class com.example.shout.ShoutFilter cannot be cast to class com.example.api.TextFilter (com.example.shout.ShoutFilter is in unnamed module of loader java.net.URLClassLoader @4b67cf4d; com.example.api.TextFilter is in unnamed module of loader 'app')
null parent, no API in jar:   java.lang.NoClassDefFoundError: com/example/api/TextFilter
null parent, java.sql.Date:   java.lang.ClassNotFoundException: java.sql.Date
only java.* delegated:        java.lang.ClassNotFoundException: javax.xml.parsers.DocumentBuilderFactory
```

</details>

Loaded parent-first, the plugin reports library version 1.0, the host's copy. Loaded child-first with `com.example.api.` on the parent-first list, it reports 2.0, its own, and the cast to `TextFilter` still works.

A tempting shortcut for "isolation" is a loader with a `null` parent, which delegates only to the bootstrap loader. It breaks in three ways. If the plugin jar contains no copy of the API, defining the plugin class fails with a `NoClassDefFoundError` for `TextFilter`. If the jar does contain a copy, the plugin implements that copy and the host's cast throws `ClassCastException`. And platform classes such as `java.sql.Date` are no longer visible, since the platform loader is skipped; a hand-written loader that delegates only names starting with `java.` misses `javax.xml` and `jdk.*` classes as well. Isolation between plugins comes from giving each plugin its own loader, all of them children of the loader that holds the API.

<Quiz id="q6" />

## ServiceLoader: finding plugins without naming them {#serviceloader}

Naming the class in a configuration file works, but the user must know the class name. Java's built-in **service provider** mechanism lets a jar announce its implementations instead. The interface is the *service*, an implementation is a *provider*, and a jar announces its providers in a text file in its folder `META-INF/services`. The file is named after the service, here `com.example.api.TextFilter`, and contains one fully qualified class name per line. `ServiceLoader` reads these files from every jar its loader can see.

The host above did exactly that: it passed its plugin loader to `ServiceLoader.load` together with `TextFilter.class`, and found both filters. Several details are worth knowing:

- **Which loader.** The one-argument `ServiceLoader.load(TextFilter.class)` searches the thread's *context class loader*, which in a plain program is the application loader. That loader cannot see the plugin jars, so in this host it finds no providers at all. Pass the plugin loader explicitly, or make it the context loader with `setContextClassLoader` on the current thread before calling code that uses the one-argument form.
- **Lazy creation.** Iterating over the `ServiceLoader` instantiates each provider through its public no-argument constructor. Its `stream()` method (Java 9) yields `Provider` objects instead, whose `type()` returns the class without creating an instance, which is how the host printed the names. Call `get()` on a provider to create it.
- **Order is not priority.** Providers on the class path come back in the order the loader finds the service files: the files its parents see come first, then its own jars in the order of its path, and within a file the lines in order. The host listed `ReverseFilter` first only because `reverse.jar` comes first in the configuration. To choose among plugins, use a rule of your own: a name from configuration, or a method such as `priority()` in the interface that the host compares.
- **A broken provider** (a listed class that is missing or does not implement the service) makes iteration throw `ServiceConfigurationError`, which a host should catch and report per plugin.

With modules, the text file is replaced by declarations. A plugin module declares `provides`, then the service, `with` and its class, in its `module-info.java`, and the module that calls `ServiceLoader.load` must declare `uses com.example.api.TextFilter`. The compiler then checks that the provider exists and implements the service. A provider in a module may also offer a public static `provider()` method instead of a constructor.

The JDK uses this mechanism itself. JDBC drivers are found by `ServiceLoader`, which is why modern JDBC code has no need to call `Class.forName` on a driver class, as [the JDBC chapter](/introduction-to-jdbc#finding-a-driver) shows.

<Quiz id="q7" />

## Unloading classes and class-loader leaks {#unloading}

A long-running host may want to replace a plugin with a newer version without restarting. Java cannot reload a class in place. The only way is to load the new version through a **new loader** and let the old loader, with every class it defined, be garbage collected.

A class can be unloaded only together with its defining loader, and only when all of these are unreachable from the [GC roots](/inside-the-jvm-memory-class-loading-and-gc#roots):

- the loader object itself;
- every `Class` object the loader defined (each class keeps a reference to its loader, and the loader keeps references to its classes);
- every instance of those classes, since each object points to its class.

A single strong reference to any of them keeps the whole group alive. Classes of the bootstrap, platform and application loaders are never unloaded, because those loaders stay reachable for the life of the JVM.

![Left, a GC root, the host's static list REGISTRY. An arrow from it to a plugin object, from the plugin object to its class Payload, and from Payload to the plugin loader. The loader points to its classes Payload and Helper and they point back to it. A dashed line marks the edge from REGISTRY to the plugin object as the one to cut. A note says: cut this edge and the whole group inside the dashed boundary becomes unreachable and can be collected, classes included.](figures/unload-graph.svg)

*Figure 3. The loader, its classes and their instances form one group. A single reference from outside, here a static list in the host, keeps all of them in memory.*

The program in the box below loads a class through its own loader, stores the new object in a static list of the host, closes the loader and drops the local reference to it. A weak reference watches whether the loader is collected (weak references let a program observe collection without preventing it; they are covered with the [JVM's memory](/inside-the-jvm-memory-class-loading-and-gc#references)). With the object still in the list, the program reports `loader still reachable`, so `close()` did not free anything. After the list is cleared, it reports `loader collected`.

<details><summary>Full program</summary>

The JVM does not promise when a collection happens, so `state` asks for one up to ten times.

```java title="Unload.java"
import java.lang.ref.WeakReference;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

public class Unload {
    public static class Payload { }

    static final List<Object> REGISTRY = new ArrayList<>();

    public static void main(String[] args) throws Exception {
        URL[] here = {Path.of(".").toUri().toURL()};
        URLClassLoader loader = new URLClassLoader("plugin", here, ClassLoader.getPlatformClassLoader());
        REGISTRY.add(loader.loadClass("Unload$Payload").getDeclaredConstructor().newInstance());
        WeakReference<ClassLoader> watch = new WeakReference<>(loader);
        loader.close();
        loader = null;
        System.out.println("closed, instance in registry: " + state(watch));
        REGISTRY.clear();
        System.out.println("registry cleared:             " + state(watch));
    }

    static String state(WeakReference<ClassLoader> watch) throws InterruptedException {
        for (int attempt = 0; attempt < 10 && watch.get() != null; attempt++) {
            System.gc();
            Thread.sleep(50);
        }
        return watch.get() == null ? "loader collected" : "loader still reachable";
    }
}
```

```text id="unload-out" output-of="Unload"
closed, instance in registry: loader still reachable
registry cleared:             loader collected
```

</details>

A leak in a real host is the same story with a less obvious reference. Typical ones are a static map or cache in the host keyed by plugin classes or holding plugin objects; a listener the plugin registered with the host and never removed; a thread the plugin started and never stopped, whose `Runnable` is a plugin object; [a `ThreadLocal` value](/scoped-values#threadlocal) set by plugin code on a pooled thread; [a JDBC driver registered with `DriverManager`](/introduction-to-jdbc#finding-a-driver); and a shutdown hook. Each one survives because it is reachable from something the host owns. A plugin system that supports unloading therefore gives plugins a `stop()` or `close()` method that undoes what `start()` did, closes the loader, and removes every reference the host holds. Leaks of this kind show up as class metadata (HotSpot calls this area [metaspace](/inside-the-jvm-memory-class-loading-and-gc#metaspace)) that grows each time a plugin is redeployed, until the JVM fails with `OutOfMemoryError: Metaspace` when a limit is set, or with `OutOfMemoryError: Compressed class space` when the class area's default 1 GB cap fills.

<Quiz id="q8" />

## Module layers {#layers}

The module system (Java 9) adds a structured version of what this chapter built by hand. A **module layer** is a set of modules, each mapped to a class loader, resolved against a parent layer. The JVM starts with the *boot layer*, which contains the JDK's own modules and the modules on the module path. A host can create further layers at run time:

1. `ModuleFinder.of(path)` finds the modules in a plugin folder.
2. `Configuration.resolve` (or `resolveAndBind`, which also pulls in service providers) checks their `requires` clauses against the parent layer, so a missing or duplicated dependency is reported at this point, before any plugin code runs.
3. `defineModulesWithOneLoader` creates the layer with one new loader for its modules (`defineModulesWithManyLoaders` gives each module its own).
4. `ServiceLoader.load`, given the layer and `TextFilter.class`, finds the providers declared with `provides` in that layer and its parents.

Layers keep the strong encapsulation of modules, a package that a module does not export stays hidden from other plugins, and two versions of the same module can run side by side in two layers. That is impossible on one class path, and it is the job that child-first loaders do less safely. Application servers and IDE platforms are the typical users. For most programs the class-path design above is enough, and the [packages and modules chapter](/packages-nested-classes-and-access-control-in-java#modules) covers the module basics.

## Isolation needs a separate process {#sandboxing}

Class loaders keep the names of different plugins apart, but they do not contain a plugin's failures. A plugin in the same JVM shares the heap, the threads and the process with the host. It can call `System.exit`, loop forever, allocate until an `OutOfMemoryError`, or read any file the host can read. Java once offered in-process protection, the Security Manager, which could restrict what loaded code was allowed to do. It was deprecated for removal in Java 17 and has been permanently disabled since Java 24, so a current JVM offers no way to restrict a plugin's permissions from inside the process.

Code you do not trust therefore belongs in its own process. The host starts the plugin as a separate JVM with `ProcessBuilder`, talks to it over its standard input and output or a local socket, and lets the operating system enforce limits: a separate user account, a container, memory and CPU limits, and a time-out after which the host kills the process. A crash or an endless loop in the plugin then costs one process, and the host carries on. Plugins you trust, such as your own modules or vetted extensions, can stay in-process with the loaders of this chapter.

**A last exercise.** Extend the host so that a plugin can be replaced while the host runs: give `TextFilter` a `close()` method, keep one loader per plugin jar in a map, and on reload call `close()` on the old plugin, close its loader, remove both from the map, and load the new jar through a fresh loader. Then add an `Unload`-style weak reference to check that the old loader is really collected, and find out which reference keeps it alive when it is not.
