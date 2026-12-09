function Component() {}

Component.prototype.createOperations = function() {
    component.createOperations();
    component.addOperation("CreateShortcut", "@TargetDir@/app/Upskale.exe",
        "@StartMenuDir@/Upskale.lnk", "workingDirectory=@TargetDir@/app",
        "iconPath=@TargetDir@/app/Upskale.ico", "description=Upskale image upscaler");
    component.addOperation("CreateShortcut", "@TargetDir@/app/Upskale.exe",
        "@DesktopDir@/Upskale.lnk", "workingDirectory=@TargetDir@/app",
        "iconPath=@TargetDir@/app/Upskale.ico", "description=Upskale image upscaler");
    // Start search hides shortcuts matching the registered UninstallString, so
    // add a flag that has no effect on uninstall to keep this one listed
    component.addOperation("CreateShortcut", "@TargetDir@/UpskaleMaintenanceTool.exe",
        "@StartMenuDir@/Uninstall Upskale.lnk", "--start-uninstaller --no-size-checking",
        "workingDirectory=@TargetDir@", "description=Uninstall Upskale");
};
