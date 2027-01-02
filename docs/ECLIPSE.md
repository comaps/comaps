# Eclipse

This guide explains how to use the Eclipse IDE for several contexts:   
* C/C++ : navigate the code and debug
* Python: navigate the code and debug
* Java: only (partially) navigate the code. For Building and Debugging, you  can use AndroidStudio

Note that for C/C++,  building the Desktop (QT ) application and various tools is very easy (just launch a shell script)   
So two solutions are possible depending on your preference:   
* Run the build script from a shell windows
* Launch the build from Eclipse, using "external commands".

This guide is based on Eclipse sept2026 on a Linux machine.

## Basic concepts


### Eclipse Install

Eclipse exists in many flavors depending on the target development language. If you do not pay attention, you may be redirected to an installer or to the default Java target.

We will use "Eclipse IDE for C/C++ Developers" as a base solution, and then update it with Python or Java support.

You just need to download a .tar.gz and uncompress it to a specific directory. No need for root access. Then run `eclipse` file 

### Eclipse notions (for beginners)

#### Workspace     
This is a working environment, containing projects and settings. If you work on other subjects than CoMaps, it is a good idea to create one workspace per subject. (By default the search feature proposes to search on all files inside the current workspace).

#### Project      
You may decide to create one project per CoMaps C++ application/tool. Or a single project for all.   
For technical reasons, (a project may use a creation template adapted to a specific language) we will create 3 different projects for C++, Python, Java)

#### Configuration    
For a project, you will have a Release and a Debug configuration, defining specific parameters.   
If the project contains several target application/tool, you need to define several Debug configurations

#### Perspective    
This is a specific way to show menus, buttons, parameters, adapted to a language ( C++, Java, Python...) or a usage (Debug...)   
When you create a Java project, Eclipse may propose to switch to a Java "perspective". This will, for example, replace the "Project Explorer" view by a "Package Explorer" view. Don't panic: you can switch perspective with menu **"Window > Perspectives > Open Perspective > Other"**

#### Search      
CTRL-F  allows to search in the current file. But due to this strange fashion of making things "not too much prominent", it opens a small window on the upper right corner, which is almost invisible...

Menu Search allows advanced searching inside different scope levels:  Workspace, Selected project, opened files ...

### CoMaps C/C++ include files

There are many directives like `#include "geometry/screenbase.hpp"` . The true target is rather  `libs/geometry/screenbase.hpp` This means that the `libs` directory must be added in the list of include directories.

The CoMaps root dir contains header files (at the time of this writing, `defines.hpp`, `omim_config.h`, `precompiled_headers.hpp` , `private.h`). Since they are used like `#include "defines.hpp"` we will declare them as if they were inside the `libs` directory.

`#include <gflags/gflags.h>` is relative to a funny path:  `build_skin_generator_tool/3party/gflags/include` 

## C/C++ components: simple method (navigate/build/debug)

This simplified method gathers all components in a single project. (Components are included as links)

Thus, it brings some benefits:   
* One project
* Do not "pollute" comaps directory with Eclipse project/config files
* Standard C/C++ include files are automatically provided
* Declare comaps include files only once

And some drawbacks:   
* Path to comaps directory is more often hardcoded. If this is a problem, you might define it as a link to the true directory.
* Must create different debug configuration files (one per executable component)


Another (more classical) method with one project per component is described later.

You need "**Eclipse with CDT (C/C++ developer tools)**". Should be installed by default.

### Import the code

**Do not** import the entire source directory – the code indexer will choke on `3party`. Instead, import the following directories as links:

* `libs` : this should be the first dir to import
* `qt` : if you want to work on the desktop app
* `generator` : if you want to work on the map generator tool (only C++ code so far)
* `tools` : if you want to work on tools that are not part of the main app

#### Create project
- Create a project:   **File > New > Project** using wizard **"C/C++ Project"** .  Choose type **"Classic C++ Project"** 
- Choose **"Empty project"** and **"Toolchain = Linux GCC"**
- Let it in its default location inside workspace (seems to work better)

#### Import components

Repeat the following  steps for each subdir you want to work with (`libs`, `qt`,  `tools` , `android` ...).

Select the project, and from the menu, choose **File > Import**.

In the dialog that opens, select the import wizard **File System"**.

In the next dialog:   
* "**From directory**" : browse to select the component's directory 
* Click **Advanced** :
* Select **"Create links in workspace"**
* Keep selected:   **"Create virtual folders"**  and  **"link relative to PROJECT_LOC"**
* Select **"Create top level folder"**


#### Import headers   

Select the `libs` component, and from the menu, choose **File > Import**.

In the dialog that opens, select the import wizard **File System"**.

In the next dialog:
* "**From directory**" : browse to select the comaps subdir, then tick the files `defines.hpp`, `omim_config.h`, `precompiled_headers.hpp` , `private.h`
* Click **Advanced** :
* Select "**Create links in workspace"**
* Keep selected:   **"Create virtual folders"**  and  **"link relative to PROJECT_LOC"**
* DO NOT select "Create top level folder"

The header files will now appear at the root of `libs`. These are links that point to the files in their original location.

Should any additional header files ever get added to the root dir, you will have to repeat this step.

#### Declare include directories

Right click  project, then select context menu **"Properties"** 

In the dialog that opens, select **C/C++ General > Paths and Symbols** from the tree on the left.

Click the **Includes** tab and add the following paths:

* The `libs` directory : **click on "Workspace"** to find it

* The following comaps subdirs: **click on "File system"** to find them
  * `3party/boost`
  * `3party/pugixml/pugixml/src`
  * For other dependencies, figure out where the header files are and how they are included – for example, if one of the source files includes `<foo/foo_base.hpp>` and you find the file in `3party/libfoo/headers/foo/foo_base.hpp`, include `3party/libfo/headers`
  
* Qt6 headers : ( they are only needed for the Desktop (Qt) application, or for `tools` if you’re working on GUI tools.). On Debian13, Ubuntu 24.04, they are found in `/usr/include/x86_64-linux-gnu/qt6`. Click on "File system" to find them
  * `Qt6`
  * `Qt6/QtCore`
  * `Qt6/QtGui`
  * `Qt6/QtOpenGL`
  * `Qt6/QtOpenGLWidgets`
  * `Qt6/QtWidgets`
* This list may be incomplete – if you spot anything missing and know how to add it, please add it here

For each of those includes, select:   
* "**Add to all configurations**"  ( so that it works for both Release and Debug)
* "**Add to all languages**"  (so that it works for both C and C++)

Once all includes are defined, click button **"Apply and close"**. It will suggest restarting indexation. Accept, be patient, and notice the almost invisible notification at the lower-right corner giving a % of completion. Wait for 100%. At that moment, Eclipse will propose to restart.


### Build: Configure the build command as an external command

This is only if you want to launch build from Eclipse. This needs to use an "external command".

This example is for the Desktop application, in debug version

From the menu, choose **Run > External Tools > External Tools Configurations...**

Right-click **Program** in the left pane and select **New configuration**. (One blank configuration may already have been created, which you can adapt to your needs.)

* Set a name for the external command (e.g. `Build Desktop-Debug)`
* On the **Main** tab:
  * **Location**: `path-to/comaps/tools/unix/build_omim.sh`
  * **Working Directory**: `path-to/comaps`
  * **Arguments**: `-d desktop` for a desktop debug build
* On the **Refresh** tab, uncheck **Refresh resources upon completion**.
* On the **Build** tab, uncheck **Build before launch**.

**Note:** You will see that the menu for managing external commands, also allows to define/organize favorites... You can then trigger those favorites from the toolbar.

> [!NOTE]
> So far, we haven’t found a way to configure our toolchain as a builder in Eclipse (which would allow us to have Eclipse build the artifact as needed before running it)  – if you know how to do this, your input is appreciated.



### Debug the Desktop (Qt) application

**Very important**.   
 When CoMaps is built in debug version, debug information contains references to files like `./qt/main.cpp` . The working directory for debug execution must be set so that such path definitions are valid. Otherwise, you may encounter a funny situation when the debugger stops at the first file, but all other breakpoints are ignored !  (in this case, look at the debug console for file not found errors)

We will create a "debug configuration" for this
* Select the project, then menu "**Run > Debug Configurations**"
* Select "**C/C++ Application**" and click the small icon "**New launch configuration**"
* Tab "**Main**"
   - Give it a name like "Comaps Qt-debug"
   - "**C/C++ application**":  browse to the debug build location: normally `path-to/omim-build-debug/CoMaps`
   - DO NOT select  automatic build
* Tab "**Arguments**"
   - "**Working directory**": browse to comaps directory

Launching debug : 2 methods
* Menu "**Run > Debug configurations**" , select the right one, and click Debug
* In the toolbar, select configuration as "Debug" , select the appropriate debug configuration name, then click the debug icon

### Debug the generator_tool tool

This is rather difficult:
- The generator_tool is executed several times from a python script, each time with a different complex set of parameters
- The solution is to identify which run step is interesting, see the log to understand the parameters, and then make a dedicated run of the tool, with those parameters

Do as for the Desktop application, with some differences:
* Create a new dedicated debug configuration
* Set "**C/C++ application**" to `path-to/omim-build-debug/generator_tool`
* Declare appropriate arguments in tab "**Arguments**"






## Python tools (navigate/debug)

Please refer to previous chapters for manipulations like:   
* Import components from filesystem as link
* Create a debug configuration



### Installation

This needs installation of the PyDev plugin

From menu "**Help > Eclipse Marketplace**" search and install "PyDev - Python IDE for Eclipse"

Comaps python tools need a specific version of the "protobuf" library, which is automatically installed in a Virtual Environment, by init configuration script `configure.sh`. The venv directory should be  `.venv` in comaps directory.

PyDev must be configured to use the python interpreter from this venv.   
* Menu "**Window > Preferences"
* Select "**PyDev > Interpreter > Python interpreter/Grammar**"
* Delete python and python3, then recreate them pointing to `python` and `python3` inside `path-to/comaps/.venv/bin` . Give them the right names `python` and `python3`   (do not try other names !)
* Finally, set the interpreter to "**python3**"
* Accept the list of components that is automatically proposed.



### Create the project

Menu "**File > New > Project**"

Choose "**PyDev > PyDev project**"   
* call it for example "Comaps-python"
* "**Project type**": "Python"
* "**Interpreter**":  python3

### Import python components

The example is for `tools/python/maps_generator`
* Select project, menu "**File > Import**"
* Import as a link `tools/python/maps_generator` from filesystem ( see previous chapter  "Import components" )

You can repeat this with other python tools

### Debug

The following example is still for `maps_generator`

The difficulty is that maps_generator is not executed through a python script, but by a specific command `python3 -m maps_generator options...`

So we must first build a script `zzzmaps_generator.py` in a directory, then import it as a link to the python project   

```   
# workaround python script for simulating  python -m maps_generator
import maps_generator
import maps_generator.__main__
```

Then create a "debug configuration" in the project 
 
Tab "**Main**"    
* "**Project**": choose the project
* "**Main module**": choose `zzzmaps_generator.py`

Tab "**Arguments**"
* "**Project arguments**": `--countries="France_Rhone-Alpes_Isere"  --skip="Coastline" --without_countries="World*" --config=../../../map_generator.ini`
* "**Working directory**": `path-to/comaps/tools/python`



## Java code (navigate)

This allows limited navigation and editing in Comaps java code for the Android platform. But it does not resolve android core classes. 


### Installation

This needs installation of the java language

From menu "**Help > Install New Software**" search and install "**Eclipse Java Development Tools**"

### Create the project

Menu "**File > New > Project**"

Choose "**Java > Java Project**"   
* Call it for example "ComapsJava"  It is wise to give a name compatible with a java module name !
* Let it in its default location inside workspace 

### Add Comaps java source code to the Java Build path

Inside android directory, there are 2 main sets of java sources, which correspond to java packages   
* `app.organicmaps.xxx` inside `android/app/src/main`
* `app.organicmaps.sdk.xxx` inside `android/sdk/src/main/java`

  
Select project, menu "**Properties**"
* In the dialog that opens, select **"Java Build Path"**, then click Tab "**Source**"
* Click button "**Link Source**"
* Using button "**Browse**"  select `android/app/src/main/java`
* Give it name "srcapp"

Repeat the same operation with `android/sdk/src/main/java` and give it name "srcsdk"

You can now navigate in Comaps java classes. Note that .java files are grouped by packages, so the vision is different from the filesystem tree.



## C/C++ components: classic method (navigate/build/debug)

Create one project per component. 

### Import the code

#### Import code dirs

Repeat these steps for each subdir you want to work with (`libs`, `qt`, `tools`, `android` ...).

From the menu, choose **File > Import**.

In the dialog that opens, select **C/C++ > Existing Code as Classic Makefile Project** and click **Next**.

In the next dialog:

* Set the **Project Name** (we recommend using the name of the subdir)
* Set the path for the **Existing Code Location** (a subdir of the CoMaps code dir, such as `libs`, `qt` or `tools`)
* Ensure both C and C++ are selected under **Languages**
* Under **Toolchain for Indexer Settings**, select **CMake driven**.
* Click **Finish**.

After you have imported the code and open the first source files, Eclipse will flag lots of errors in the code, as it cannot find any of the included header files outside the project. We will rectify that in the next steps.

#### Add Header files from project root 

Refer to chapter "Import headers" from C/C++ simple solution. The only difference is that `libs` is a project.

#### Declare include directories

For each C/C++ project in your workspace, right-click the project and select **Properties** from the context menu.

In the dialog that opens, select **C/C++ General > Paths and Symbols** from the tree on the left.

Click the **Includes** tab and add the following paths:

* The standard include paths of your system (these can be obtained by running `echo | g++ -v -x c++ -E -` and looking for the line that reads `#include <...> search starts here:`)
* The following subdirs of `3party` (in the CoMaps source dir):
  * `boost`
  * `pugixml/pugixml/src`
  * For other dependencies, figure out where the header files are and how they are included – for example, if one of the source files includes `<foo/foo_base.hpp>` and you find the file in `3party/libfoo/headers/foo/foo_base.hpp`, include `3party/libfo/headers`
* Qt6 headers – on Ubuntu 24.04, they are found in `/usr/include/x86_64-linux-gnu/qt6`. (Only needed for `qt`; also for `tools` if you’re working on GUI tools.) You will also need at least the following subdirs:
  * `QtCore`
  * `QtGui`
  * `QtOpenGL`
  * `QtOpenGLWidgets`
  * `QtWidgets`
* This list may be incomplete – if you spot anything missing and know how to add it, please add it here

You can export the include path settings to a file using the **Export Settings...** button. Then you can import them into other projects using the **Import Settings...** button. The quickest way is probably to configure imports for `libs` manually, export them, then import them into each other project and make project-specific settings there.)

On the **References** tab, check `libs` (except in the `libs` project itself, where this is not available and not needed).

### Build

Refer to C/C++ simple method

Create  external commands (build/debug) for each project that generates an executable.

### Debug

Refer to C/C++ simple method

Create a "debug configuration" for each project that generates an executable.








