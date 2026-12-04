
// få adgang til alle husene
const houses = document.querySelectorAll(".house");

// House index
const houseIndexControls = document.querySelectorAll(".house-index-controls button");
const houseIndexDisplay = document.getElementById("houseIndex");

// Send knap
const sendButton = document.getElementById("send-btn");

//Routing Knapper
const manualButton      = document.getElementById("manuel-btn");
const automatiskButton  = document.getElementById("auto-btn");
const terminalButton    = document.getElementById("terminal-btn");

// ArmKontrol knapper
const RotationP = document.getElementById("løftArm-btn");
const RotationN = document.getElementById("sænkArm-btn");
const LukArm    = document.getElementById("lukArm-btn");
const OopenArm  = document.getElementById("åbenArm-btn");
const RystContainer = document.getElementById("rystContainer-btn");

// manuelmode knap
const manuelModeButton  = document.getElementById("manuel-Mode-btn");

// clear knap
const clearbutton  = document.getElementById("clear-btn");

// popup knap
const LukPopup = document.getElementById("popup-btn");



//Internal Data
let houseStatus = [0, 0, 0, 0, 0];
let houseIndex = -1;
let polling_interval = 1000;


//Config
let TerminalSize = 40;


//Terminal Linjer
const terminallinjer = [];
let latestTerminalLine = null;


function resetHouseStatus()
{
    for (let i = 0; i < houses.length; i++)
    {
        houseStatus[i] = 0;
        const status = houses[i].querySelector(".status");
        status.className = "status gray";
    };
}


//Send kommand
function sendCommand(endpoint, command)
{
    fetch(endpoint, {
        method: "POST",
        headers: {
            "Content-Type": "application/json"
        },
        body: JSON.stringify({
            command: command
        })
    });
}

function setRFID(chipId)
{
    const rfid = document.getElementById("rfidText");

    if (!rfid)
        return;

    rfid.textContent = "Chip ID: " + chipId;
}

function setHouseIndex(houseIndexNR)
{
    const houseindex_ = document.getElementById("houseIndex");
    
    houseIndex = houseIndexNR;

    if (!houseindex_)
        return;

    houseindex_.textContent = "" + Math.max(0, houseIndexNR);
}

function setRouteActive(active, complete)
{
    houseIndexControls.forEach(control => {
        control.disabled = !active;
    });

    const routeStatus = document.getElementById("routeStatus");
    if (routeStatus) {
        routeStatus.textContent = complete
            ? "Rute færdig - bilen venter på en ny rute"
            : "Ingen rute valgt";
        routeStatus.hidden = active;
    }
}

function changeHouseIndex(endpoint)
{
    fetch(endpoint, { method: "POST" })
        .then(response => {
            if (!response.ok) {
                throw new Error(`House index update failed: ${response.status}`);
            }
            return response.text();
        })
        .then(index => setHouseIndex(Number(index)))
        .catch(error => console.error(error));
}



function setAfstand(cm)
{
    const text = document.getElementById("afstandText");
    const bar = document.getElementById("afstandBar");

    if (!text || !bar)
        return;

    const distance = Number(cm);
    if (!Number.isFinite(distance))
        return;

    text.textContent = distance + " cm";
    bar.style.width = `${Math.min(Math.max(distance, 0), 100)}%`;

}

function setIR(sensorId, active)
{
    const sensor = document.getElementById(sensorId);

    if (!sensor)
        return;

    if (active)
    {
        sensor.classList.remove("red");
        sensor.classList.add("green");
    }
    else
    {
        sensor.classList.remove("green");
        sensor.classList.add("red");
    }
}

function addTerminalLine(text) {
    terminallinjer.push(text);

    if (terminallinjer.length > TerminalSize) {
        terminallinjer.shift(); // fjern ældste linje
    }
    
    document.getElementById("terminal-output").textContent =
        terminallinjer.join("\n");
}

function clearTerminal() {
    terminallinjer.length = 0;
    document.getElementById("terminal-output").textContent = "Terminal Klar";
}

const popup = document.querySelector(".popup");


//Sender status til main ved klik på send knappen
if (sendButton) {
    // Send-knappen findes kun på dashboard-siden.
    sendButton.addEventListener("click", function () {    
        const selectedHouses = [...houseStatus];
        const popuptxt = document.getElementById("popupTXT");
        const hsStatus = selectedHouses.join(" ");
        popuptxt.textContent = "ruten er: " + hsStatus;
        popup.classList.remove("hide");
        popup.classList.add("show");
        fetch("/sendRoute", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({
                command: "sendRoute",
                houses: selectedHouses
            })
        })
            .then(response => {
                if (!response.ok) {
                    throw new Error(`Route submission failed: ${response.status}`);
                }
                resetHouseStatus();
            })
            .catch(error => console.error(error));
    });
}

//Registrer klik på manuel knappen
if (manualButton) {
    // Skifter til manuel-siden, når knappen findes.
    manualButton.addEventListener("click", function () {
        window.location.href = "/manuel/";
    });
}

//Registrer klik på terminal knappen
if (terminalButton) {
    // Skifter til terminal-siden, når knappen findes.
    terminalButton.addEventListener("click", function () {
        window.location.href = "/terminal/";
    });
}

//Registrer klik på automatisk knappen
if (automatiskButton) {
    // Skifter til automatisk-siden, når knappen findes.
    automatiskButton.addEventListener("click", function () {
        window.location.href = "/";
    });
}

//registrer klik på clear knappen på terminalen
if (clearbutton)
{
    clearbutton.addEventListener("click", function ()
    {
        clearTerminal();
    });
}

// kommandoer til arm kontrol knapperne
if (OopenArm)
{
    OopenArm.addEventListener("click", function ()
    {
        sendCommand("/Aabenarm", "Oopenarmene");
    });
}

if (RotationN)
{
    RotationN.addEventListener("click", function ()
    {
        sendCommand("/NegativRotation", "RotationN");
    });
}

if (RotationP)
{
    RotationP.addEventListener("click", function ()
    {
        sendCommand("/PositivRotation", "RotationP");
    });
}

if (RystContainer)
{
    RystContainer.addEventListener("click", function ()
    {
        sendCommand("/rystcontainer", "rystContainer");
    });
}

if (LukArm)
{
    LukArm.addEventListener("click", function ()
    {
        sendCommand("/Lukarm", "Lukarmene");
    });
}

if (LukPopup)
{
    LukPopup.addEventListener("click", function ()
    {
        popup.classList.remove("show");
        popup.classList.add("hide");
    });
}


// flip status ved klik samt hus status opdatering
for (let i = 0; i < houses.length; i++)
{
    houses[i].addEventListener("click", function ()
    {
        const status = houses[i].querySelector(".status");
        if (houseStatus[i] == 0)
        {
            houseStatus[i] = 1;
            status.className = "status green";
        }
        else
        {
            houseStatus[i] = 0;
            status.className = "status gray";
        }
    });
}


// House Index Controls
if (houseIndexControls.length >= 2 && houseIndexDisplay) {
    houseIndexControls[0].addEventListener("click", () => changeHouseIndex("/HouseindexMinus"));
    houseIndexControls[1].addEventListener("click", () => changeHouseIndex("/Houseindexplus"));
}


if (window.location.pathname === "/manuel/")
{
    enableUpdateSensor();
}
else if (window.location.pathname === "/terminal/")
{
    enableUpdateSensor();
}

let isManuelModeEnabled = false;
let lastDriveCommand = "stop";

const driveKeys = {
    w: false,
    a: false,
    s: false,
    d: false
};

function sendDriveCommand(command) {
    if (command === lastDriveCommand) return;

    lastDriveCommand = command;
    sendCommand("/drive", command);
}

if (manuelModeButton) {
    manuelModeButton.addEventListener("change", () => {

        isManuelModeEnabled = manuelModeButton.checked;
        command = isManuelModeEnabled ? "Manuel_on" : "Manuel_off";
        sendCommand("/manuelbtn", command);

        if (!isManuelModeEnabled) {
            Object.keys(driveKeys).forEach(key => {
                driveKeys[key] = false;
            });
            sendDriveCommand("stop");
        }

    });

    enableKeyboardDriving();
}


function enableKeyboardDriving() {
    function updateMovement() {
        let command = "stop";

        if (driveKeys.w && driveKeys.d)
            command = "forward_right";
        else if (driveKeys.w && driveKeys.a)
            command = "forward_left";
        else if (driveKeys.s && driveKeys.d)
            command = "backward_right";
        else if (driveKeys.s && driveKeys.a)
            command = "backward_left";
        else if (driveKeys.w)
            command = "forward";
        else if (driveKeys.s)
            command = "backward";
        else if (driveKeys.a)
            command = "left";
        else if (driveKeys.d)
            command = "right";

        sendDriveCommand(command);
    }

    document.addEventListener("keydown", event => {
        if (!isManuelModeEnabled) return;

        const key = event.key.toLowerCase();
        if (key in driveKeys) {
            driveKeys[key] = true;
            updateMovement();
        }
    });

    document.addEventListener("keyup", event => {
        const key = event.key.toLowerCase();
        if (!(key in driveKeys)) return;

        driveKeys[key] = false;
        if (isManuelModeEnabled) {
            updateMovement();
        }
    });
}

//Polling New Data
function enableUpdateSensor()
{
setTimeout(updateSensors, polling_interval);

async function updateSensors()
{
    try {
        const response = await fetch("/sensorData");
        if (!response.ok) {
            throw new Error(`Sensor update failed: ${response.status}`);
        }
        const data = await response.json();
        setIR("leftIR", data.IRStatus & (1 << 2));
        setIR("centerIR", data.IRStatus & (1 << 1));
        setIR("rightIR", data.IRStatus & (1 << 0));
        if (data.terminalLinje !== latestTerminalLine) {
            latestTerminalLine = data.terminalLinje;
            addTerminalLine(data.terminalLinje);
        }
        setAfstand(data.afstand);
        setRFID(data.rfid);
        setHouseIndex(data.houseindex_);
        setRouteActive(data.routeActive, data.routeComplete);
    } catch (error) {
        console.error(error);
    } finally {
        setTimeout(updateSensors, polling_interval);
    }
}
}
