// Headless variant of dsd-ghidra's SyncDsd.java (https://github.com/AetiasHax/dsd-ghidra, MIT, by Aetias).
// Only change: the config chooser dialog is replaced by a script argument, so it runs under analyzeHeadless.
// Usage: -postScript SyncDsdHeadless.java <path/to/dsd/arm9/config.yaml> [--dry]
//
// Original license:
// MIT License
//
// Copyright (c) 2025 Aetias
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

//Imports symbols and relocations from dsd into this Ghidra project (headless).
//@author Aetias
//@category dsd
//@keybinding
//@menupath Analysis.Sync DSD
//@toolbar sync.png

import dsdghidra.DsdGhidra;
import dsdghidra.DsdGhidraPlugin;
import dsdghidra.sync.*;
import dsdghidra.util.DsdError;
import ghidra.app.script.GhidraScript;
import ghidra.app.script.GhidraState;
import ghidra.framework.model.Project;
import ghidra.framework.model.ProjectData;
import ghidra.framework.model.ProjectLocator;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.BookmarkManager;
import ghidra.program.model.listing.BookmarkType;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.ProgramContext;
import ghidra.program.model.mem.Memory;
import ghidra.util.exception.CancelledException;
import org.jetbrains.annotations.NotNull;

import java.io.*;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.Properties;

@SuppressWarnings("unused")
public class SyncDsdHeadless extends GhidraScript {
    private boolean dryRun = false;

    private Properties properties;

    private Register thumbRegister;
    private DsModules dsModules;

    @Override
    public AnalysisMode getScriptAnalysisMode() {
        return AnalysisMode.SUSPENDED;
    }

    @Override
    protected void run() throws Exception {
        Memory memory = currentProgram.getMemory();
        ProgramContext programContext = currentProgram.getProgramContext();
        this.thumbRegister = programContext.getRegister("TMode");
        this.dsModules = new DsModules(memory);

        loadProperties();

        String[] args = getScriptArgs();
        if (args.length < 1) {
            throw new IllegalArgumentException("usage: SyncDsdHeadless.java <path/to/dsd/arm9/config.yaml> [--dry]");
        }
        File file = new File(args[0]).getAbsoluteFile();
        if (!file.isFile()) {
            throw new FileNotFoundException("dsd config not found: " + file);
        }
        dryRun = args.length > 1 && args[1].equals("--dry");

        DsdError dsdError = new DsdError();
        DsdSyncData dsdSyncData = new DsdSyncData();
        if (!DsdGhidra.INSTANCE.get_dsd_sync_data(file.getPath(), dsdSyncData, dsdError.memory)) {
            String errorMessage = "Failed to get sync data from dsd-ghidra:\n\n" + dsdError.getString() + "\n";
            DsdGhidra.INSTANCE.free_error(dsdError.memory);
            throw new IOException(errorMessage);
        }

        try {
            this.doSync(dsdSyncData);
        } finally {
            if (!DsdGhidra.INSTANCE.free_dsd_sync_data(dsdSyncData, dsdError.memory)) {
                this.printerr("Failed to free sync data from dsd-ghidra:\n" + dsdError.getString());
            }
            DsdGhidra.INSTANCE.free_error(dsdError.memory);
        }
    }

    private File getProjectLocation() {
        GhidraState state = this.getState();
        Project project = state.getProject();
        ProjectData projectData = project.getProjectData();
        ProjectLocator projectLocator = projectData.getProjectLocator();
        return projectLocator.getProjectDir();
    }

    private File getPropertiesFile() {
        File projectLocation = getProjectLocation();
        Path propertiesPath = Paths.get(projectLocation.getAbsolutePath(), "SyncDsd.properties");
        return propertiesPath.toFile();
    }

    private void loadProperties() {
        File propertiesFile = getPropertiesFile();
        this.properties = new Properties();
        try {
            this.properties.load(new FileInputStream(propertiesFile));
        } catch (IOException ignored) {
        }
    }

    private void saveProperties() throws IOException {
        File propertiesFile = getPropertiesFile();
        this.properties.store(
            new FileOutputStream(propertiesFile),
            "Properties for the SyncDsd.java script"
        );
    }

    private void doSync(DsdSyncData dsdSyncData) throws DsSection.Exception, DsModules.Exception {
        if (!dryRun) {
            this.removeBookmarks();
        }

        this.syncModule(dsdSyncData.arm9, dsModules.main);
        for (DsdSyncAutoload autoload : dsdSyncData.getAutoloads()) {
            switch (autoload.getKind()) {
                case Itcm -> this.syncModule(autoload.module, dsModules.itcm);
                case Dtcm -> this.syncModule(autoload.module, dsModules.dtcm);
                case Unknown -> {
                    DsModule dsModule = dsModules.getAutoload(autoload.index);
                    if (dsModule == null) {
                        printerr(String.format(
                            "No memory blocks for unknown autoload at %08x",
                            autoload.module.base_address
                        ));
                        return;
                    }
                    this.syncModule(autoload.module, dsModule);
                }
            }
        }
        for (DsdSyncOverlay overlay : dsdSyncData.getArm9Overlays()) {
            DsModule dsModule = dsModules.getOverlay(overlay.id);
            if (dsModule == null) {
                printerr(String.format("No memory blocks for overlay %d", overlay.id));
                return;
            }
            this.syncModule(overlay.module, dsModule);
        }
    }

    private void removeBookmarks() {
        BookmarkManager bookmarkManager = currentProgram.getBookmarkManager();
        BookmarkType sectionBookmark = DsdGhidraPlugin.getBookmarkTypeSection();
        BookmarkType delinkFileBookmark = DsdGhidraPlugin.getBookmarkTypeDelinkFile();

        if (sectionBookmark != null) {
            bookmarkManager.removeBookmarks(sectionBookmark.getTypeString());
        }
        if (delinkFileBookmark != null) {
            bookmarkManager.removeBookmarks(delinkFileBookmark.getTypeString());
        }
    }

    private void syncModule(DsdSyncModule dsdSyncModule, @NotNull DsModule dsModule)
        throws DsSection.Exception, DsModules.Exception {
        try {
            this.updateModule(dsdSyncModule, dsModule);
        } catch (Exception e) {
            printerr(String.format(
                "Failed to update module %s, see error:\n%s",
                dsModule.name,
                getExceptionStackTrace(e)
            ));
            return;
        }

        for (DsdSyncSection section : dsdSyncModule.getSections()) {
            if (section.base.isEmpty()) {
                continue;
            }

            DsSection dsSection;
            try {
                dsSection = dsModule.getRequiredSection(section.base);
            } catch (DsModule.Exception e) {
                printerr(e.toString());
                return;
            }

            this.updateSection(dsModule, dsSection);
            for (DsdSyncFunction function : section.getFunctions()) {
                this.updateFunction(function, dsSection);
            }
            for (DsdSyncDataSymbol dataSymbol : section.getSymbols()) {
                this.updateData(dataSymbol, dsSection);
            }
            for (DsdSyncRelocation relocation : section.getRelocations()) {
                this.updateReferences(relocation, dsSection);
            }
        }
        for (DsdSyncDelinkFile file : dsdSyncModule.getFiles()) {
            this.updateDelinkFile(file, dsModule);
        }
    }

    private void updateModule(DsdSyncModule module, DsModule dsModule) {
        SyncModule syncModule = new SyncModule(currentProgram, module, dsModule);

        if (syncModule.needsUpdate()) {
            this.println("Updating sections in module '" + dsModule.name + "'");
            if (!dryRun) {
                try {
                    syncModule.join();
                } catch (Exception e) {
                    printerr(String.format(
                        "Failed to join module %s, see error:\n%s",
                        dsModule.name,
                        getExceptionStackTrace(e)
                    ));
                    return;
                }
                try {
                    syncModule.split();
                } catch (Exception e) {
                    printerr(String.format(
                        "Failed to split module %s, see error:\n%s",
                        dsModule.name,
                        getExceptionStackTrace(e)
                    ));
                    return;
                }
            }
        }
    }

    private void updateSection(DsModule dsModule, DsSection dsSection) {
        SyncSection syncSection = new SyncSection(currentProgram, dsSection, dsModule);

        if (!dryRun) {
            syncSection.addBookmark();
        }
    }

    private void updateDelinkFile(DsdSyncDelinkFile delinkFile, DsModule dsModule) {
        SyncDelinkFile syncDelinkFile = new SyncDelinkFile(currentProgram, delinkFile, dsModule);
        if (!dryRun) {
            try {
                syncDelinkFile.addBookmarks();
            } catch (Exception e) {
                printerr(String.format(
                    "Failed to add bookmarks for delink files in %s",
                    dsModule.name
                ));
                return;
            }
        }
    }

    private void updateFunction(DsdSyncFunction function, DsSection dsSection) {

        SyncFunction syncFunction;
        try {
            syncFunction = new SyncFunction(currentProgram, dsSection, function);
        } catch (Exception e) {
            printerr(String.format(
                "Failed to get function '%s' at %08x in %s, see error:\n%s",
                function.name.getString(),
                function.start,
                dsSection.getModule().name,
                getExceptionStackTrace(e)
            ));
            return;
        }

        Function ghidraFunction = syncFunction.getExistingGhidraFunction();
        if (ghidraFunction == null) {
            String mode = function.thumb ? "thumb" : "arm";
            println("Adding function " + syncFunction.symbolName.symbol + " (" + mode + ") at " + syncFunction.start);

            if (!dryRun) {
                try {
                    ghidraFunction = syncFunction.createGhidraFunction(monitor);
                } catch (Exception e) {
                    printerr(String.format(
                        "Failed to create Ghidra function '%s' at %s in %s, see error:\n%s",
                        syncFunction.symbolName.name,
                        syncFunction.start,
                        dsSection.getModule().name,
                        getExceptionStackTrace(e)
                    ));
                    return;
                }
            }
        } else if (syncFunction.ghidraFunctionNeedsUpdate(ghidraFunction)) {
            println("Updating function " + syncFunction.symbolName.symbol + " at " + syncFunction.start);
            if (!dryRun) {
                try {
                    syncFunction.updateGhidraFunction(ghidraFunction);
                } catch (Exception e) {
                    printerr(String.format(
                        "Failed to update Ghidra function '%s' at %s in %s, see error:\n%s",
                        ghidraFunction.getName(),
                        syncFunction.start,
                        dsSection.getModule().name,
                        getExceptionStackTrace(e)
                    ));
                    return;
                }
            }
        }

        if (!dryRun) {
            try {
                syncFunction.definePoolConstants(this);
            } catch (Exception e) {
                printerr(String.format(
                    "Failed to define pool constants in function '%s' at %s in %s, see error:\n%s",
                    ghidraFunction.getName(),
                    syncFunction.start,
                    dsSection.getModule().name,
                    getExceptionStackTrace(e)
                ));
                return;
            }
            syncFunction.disassemble(thumbRegister, monitor);
            syncFunction.referPoolConstants(this);
        }
    }

    private void updateData(DsdSyncDataSymbol dataSymbol, DsSection dsSection) {
        SyncDataSymbol syncDataSymbol;
        try {
            syncDataSymbol = new SyncDataSymbol(currentProgram, dsSection, dataSymbol);
        } catch (Exception e) {
            printerr(String.format(
                "Failed to get data symbol '%s' at %08x in %s of %s, see error:\n%s",
                dataSymbol.name.getString(),
                dataSymbol.address,
                dsSection.getName(),
                dsSection.getModule().name,
                getExceptionStackTrace(e)
            ));
            return;
        }

        boolean needsUpdate = syncDataSymbol.checkNeedsUpdate();
        String currentName = syncDataSymbol.getCurrentLabel();
        boolean exists = currentName != null;

        if (exists) {
            if (needsUpdate) {
                if (!dryRun) {
                    syncDataSymbol.deleteExistingLabels();
                }
                println("Updating data " + currentName + " at " + syncDataSymbol.address + " to name " + syncDataSymbol.symbolName.symbol);
            } else {
                return;
            }
        } else {
            println("Adding data " + syncDataSymbol.symbolName.symbol + " at " + syncDataSymbol.address);
        }

        if (!dryRun) {
            try {
                syncDataSymbol.createLabel();
            } catch (Exception e) {
                printerr(String.format(
                    "Failed to create data symbol label '%s' at %s in section %s of %s, see error:\n%s",
                    syncDataSymbol.symbolName.name,
                    syncDataSymbol.address,
                    dsSection.getName(),
                    dsSection.getModule().name,
                    getExceptionStackTrace(e)
                ));
            }
            syncDataSymbol.defineData(this);
        }
    }

    private void updateReferences(DsdSyncRelocation relocation, DsSection dsSection) {
        SyncRelocation syncRelocation;
        try {
            syncRelocation = new SyncRelocation(currentProgram, dsSection, relocation);
        } catch (DsSection.Exception e) {
            printerr(String.format(
                "Failed to get relocation from %08x in section %s of %s, see error:\n%s",
                relocation.from,
                dsSection.getName(),
                dsSection.getModule().name,
                getExceptionStackTrace(e)
            ));
            return;
        }

        String updateReason = syncRelocation.getUpdateReason();
        if (updateReason != null) {
            println("Updating references from " + syncRelocation.from + " : " + updateReason);
            if (!dryRun) {
                syncRelocation.deleteExistingReferences();
            }
        } else if (!syncRelocation.existsInGhidra()) {
            println("Adding references from " + syncRelocation.from);
        } else {
            return;
        }

        if (!dryRun) {
            try {
                syncRelocation.addReferences(this, dsModules);
            } catch (Exception e) {
                printerr(String.format(
                    "Failed to add reference from %08x in section %s of %s, see error:\n%s",
                    relocation.from,
                    dsSection.getName(),
                    dsSection.getModule().name,
                    getExceptionStackTrace(e)
                ));
                return;
            }
        }
    }

    public static String getExceptionStackTrace(Exception e) {
        StringWriter writer = new StringWriter();
        e.printStackTrace(new PrintWriter(writer));
        return writer.toString();
    }
}
