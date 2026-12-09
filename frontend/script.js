const RequestType = {
    SetUsername: 0x01,
    ListRooms: 0x02,
    CreateRoom: 0x03,
    JoinRoom: 0x04,
    SendText: 0x05,
    SendImage: 0x06,
    ListOnlineUsers: 0x07
};

const ResponseType = {
    Success: 0x80,
    Error: 0x81,
    RoomList: 0x82,
    UserList: 0x83,
    TextMessage: 0x84,
    ImageMessage: 0x85,
    RoomHistory: 0x86
};

const socket = new WebSocket("ws://127.0.0.1:8080/");
socket.binaryType = "arraybuffer";

const encoder = new TextEncoder();
const decoder = new TextDecoder();
const get = id => document.getElementById(id);

let username = "";
let currentRoom = "";
let rooms = [];
let pending = null;
let busy = false;
let refreshing = false;
let imageURLs = [];

const sessionKey = "chatServerSession";

function readSession()
{
    try
    {
        return JSON.parse(sessionStorage.getItem(sessionKey)) || {};
    }
    catch(error)
    {
        return {};
    }
}

function saveSession(name, room)
{
    try
    {
        sessionStorage.setItem(sessionKey, JSON.stringify({username: name, room}));
    }
    catch(error)
    {
        // Browser storage may be unavailable; normal chat still works.
        console.warn("Unable to save chat session.", error);
    }
}

function showNotice(message, error = false)
{
    const element = username ? get("chatNotice") : get("response");
    element.textContent = message;
    element.style.color = error ? "#f87171" : "#aeb5c3";
}

function setConnectionStatus(message, connected)
{
    for(const id of ["status", "connectionStatus"])
    {
        get(id).textContent = message;
        get(id).style.color = connected ? "#4ade80" : "#f87171";
    }
}

function updateControls()
{
    const available = socket.readyState === WebSocket.OPEN && !busy && !pending;
    get("usernameButton").disabled = !available;
    get("createButton").disabled = !available || !username;
    for(const button of get("roomList").querySelectorAll("button"))
        button.disabled = !available;
    const canMessage = available && Boolean(currentRoom);
    get("messageInput").disabled = socket.readyState !== WebSocket.OPEN || !currentRoom || busy;
    get("sendButton").disabled = !canMessage;
    get("imageInput").disabled = !canMessage;
}

function sendRequest(opcode, payload = "")
{
    const bytes = typeof payload === "string" ? encoder.encode(payload) : payload;
    const packet = new Uint8Array(1 + bytes.length);
    packet[0] = opcode;
    packet.set(bytes, 1);
    socket.send(packet);
}

// Only one request is outstanding because success/error packets have no request ID.
function request(opcode, payload, expected = ResponseType.Success)
{
    if(socket.readyState !== WebSocket.OPEN || pending)
        return Promise.reject(new Error("Server is not ready."));

    return new Promise((resolve, reject) =>
    {
        pending = {opcode, expected, resolve, reject, history: []};
        updateControls();
        try
        {
            sendRequest(opcode, payload);
        }
        catch(error)
        {
            pending = null;
            updateControls();
            reject(error);
        }
    });
}

function finishRequest(payload, error = false)
{
    if(!pending)
        return;

    const task = pending;
    pending = null;
    updateControls();
    if(error)
        task.reject(new Error(payload));
    else
        task.resolve(task.opcode === RequestType.JoinRoom ? task.history : payload);
}

function decodeList(payload)
{
    const names = [];
    let offset = 0;

    while(offset < payload.length)
    {
        const length = payload[offset++];
        if(length === 0 || offset + length > payload.length)
            throw new Error("Invalid list packet.");

        names.push(decoder.decode(payload.slice(offset, offset + length)));
        offset += length;
    }
    return names.sort((a, b) => a.localeCompare(b));
}

function renderRooms()
{
    const list = get("roomList");
    list.replaceChildren();
    for(const room of rooms)
    {
        const item = document.createElement("li");
        const button = document.createElement("button");
        button.type = "button";
        button.className = "room-button";
        button.textContent = "# " + room;
        if(room.toLowerCase() === currentRoom.toLowerCase())
            button.classList.add("active");
        button.addEventListener("click", () => joinRoom(room));
        item.append(button);
        list.append(item);
    }
    updateControls();
}

function renderUsers(users)
{
    const list = get("userList");
    list.replaceChildren();
    get("userCount").textContent = users.length;
    for(const user of users)
    {
        const item = document.createElement("li");
        item.textContent = user;
        list.append(item);
    }
}

async function refreshLists()
{
    if(!username || pending || busy || refreshing || socket.readyState !== WebSocket.OPEN)
        return;

    refreshing = true;
    try
    {
        rooms = decodeList(await request(RequestType.ListRooms, "", ResponseType.RoomList));
        renderRooms();
        renderUsers(decodeList(await request(RequestType.ListOnlineUsers, "", ResponseType.UserList)));
    }
    catch(error)
    {
        showNotice(error.message, true);
    }
    finally
    {
        refreshing = false;
    }
}

function clearMessages()
{
    get("messages").replaceChildren();
    for(const url of imageURLs)
        URL.revokeObjectURL(url);
    imageURLs = [];
}

function addMessage(sender, data, isImage)
{
    if(!currentRoom)
        return;

    const messages = get("messages");
    const message = document.createElement("article");
    message.className = sender === username ? "message own" : "message";
    const name = document.createElement("strong");
    name.textContent = sender;
    message.append(name);

    if(isImage)
    {
        const png = data[0] === 0x89 && data[1] === 0x50;
        const blob = new Blob([data], {type: png ? "image/png" : "image/jpeg"});
        const url = URL.createObjectURL(blob);
        imageURLs.push(url);
        const image = document.createElement("img");
        image.src = url;
        image.alt = "Image from " + sender;
        image.addEventListener("load", () => messages.scrollTop = messages.scrollHeight);
        message.append(image);
    }
    else
    {
        const text = document.createElement("p");
        text.textContent = decoder.decode(data);
        message.append(text);
    }
    messages.append(message);
    messages.scrollTop = messages.scrollHeight;
}

function displayMessage(opcode, payload)
{
    if(opcode !== ResponseType.TextMessage && opcode !== ResponseType.ImageMessage)
        return null;

    const length = payload[0];
    if(!length || length > payload.length - 1)
        return null;

    const sender = decoder.decode(payload.subarray(1, 1 + length));
    addMessage(sender, payload.subarray(1 + length), opcode === ResponseType.ImageMessage);
    return sender;
}

socket.onopen = () =>
{
    setConnectionStatus("Connected", true);
    const saved = readSession();

    if(typeof saved.username === "string" && saved.username)
    {
        get("usernameInput").value = saved.username;
        runAction(async () =>
        {
            showNotice("Restoring session...");

            // The previous connection may still be closing after a refresh.
            for(let attempt = 0; ; attempt++)
            {
                try
                {
                    await login(saved.username, saved.room || "");
                    break;
                }
                catch(error)
                {
                    if(attempt >= 3 || !/username already taken/i.test(error.message))
                        throw error;

                    await new Promise(resolve => setTimeout(resolve, 1000));
                }
            }

            if(typeof saved.room === "string" && saved.room)
            {
                try
                {
                    await enterRoom(saved.room);
                }
                catch(error)
                {
                    // A room may no longer exist after a server restart.
                    if(/room does not exist/i.test(error.message))
                        saveSession(username, "");
                    showNotice("Could not restore room: " + error.message, true);
                }
            }
        }, true);
    }
    else
    {
        updateControls();
    }
};

socket.onclose = () =>
{
    setConnectionStatus("Disconnected", false);
    finishRequest("Disconnected from server.", true);
    showNotice("Disconnected. Refresh the page to reconnect.", true);
    updateControls();
};

socket.onerror = () =>
{
    setConnectionStatus("Connection error", false);
    updateControls();
};

socket.onmessage = event =>
{
    const packet = new Uint8Array(event.data);
    if(packet.length === 0)
        return;

    const opcode = packet[0];
    const payload = packet.subarray(1);

    if(opcode === ResponseType.Error)
    {
        const error = decoder.decode(payload);
        if(pending)
            finishRequest(error, true);
        else
            showNotice(error, true);
    }
    else if(opcode === ResponseType.RoomHistory)
    {
        if(pending && pending.opcode === RequestType.JoinRoom && payload.length > 1)
            pending.history.push(payload);
    }
    else if(opcode === ResponseType.TextMessage || opcode === ResponseType.ImageMessage)
    {
        const sender = displayMessage(opcode, payload);
        if(sender === username && pending && pending.expected === opcode)
            finishRequest(payload);
    }
    else if(pending && pending.expected === opcode)
    {
        finishRequest(payload);
    }
};

async function runAction(action, refresh = false)
{
    if(busy || pending || socket.readyState !== WebSocket.OPEN)
        return;

    busy = true;
    updateControls();
    try
    {
        await action();
    }
    catch(error)
    {
        showNotice(error.message, true);
    }
    finally
    {
        busy = false;
        updateControls();
    }
    if(refresh)
        await refreshLists();
}

async function login(name, savedRoom = "")
{
    await request(RequestType.SetUsername, name);
    username = name;
    saveSession(username, savedRoom);
    get("displayName").textContent = username;
    get("login").hidden = true;
    get("chat").hidden = false;
}

get("usernameForm").addEventListener("submit", event =>
{
    event.preventDefault();
    const name = get("usernameInput").value;
    runAction(() => login(name), true);
});

get("roomForm").addEventListener("submit", event =>
{
    event.preventDefault();
    const room = get("roomInput").value;
    runAction(async () =>
    {
        const response = await request(RequestType.CreateRoom, room);
        get("roomInput").value = "";
        showNotice(decoder.decode(response));
    }, true);
});

async function enterRoom(room)
{
    const history = await request(RequestType.JoinRoom, room);
    currentRoom = room;
    saveSession(username, currentRoom);
    get("roomTitle").textContent = "# " + currentRoom;
    clearMessages();
    for(const message of history)
        displayMessage(message[0], message.subarray(1));
    renderRooms();
    showNotice("");
}

function joinRoom(room)
{
    if(room.toLowerCase() === currentRoom.toLowerCase())
        return;

    runAction(() => enterRoom(room));
}

get("messageForm").addEventListener("submit", event =>
{
    event.preventDefault();
    const text = get("messageInput").value;
    if(!currentRoom || !text)
        return;

    if(encoder.encode(text).length > 4096)
    {
        showNotice("Message exceeds 4096 bytes.", true);
        return;
    }

    runAction(async () =>
    {
        await request(RequestType.SendText, text, ResponseType.TextMessage);
        get("messageInput").value = "";
        showNotice("");
    });
});

get("imageInput").addEventListener("change", event =>
{
    const file = event.target.files[0];
    event.target.value = "";
    if(!file || !currentRoom)
        return;

    if(file.size === 0 || file.size > 5 * 1024 * 1024)
    {
        showNotice("Image must be between 1 byte and 5 MiB.", true);
        return;
    }
    if(!["image/png", "image/jpeg"].includes(file.type))
    {
        showNotice("Choose a PNG or JPEG image.", true);
        return;
    }

    runAction(async () =>
    {
        const bytes = new Uint8Array(await file.arrayBuffer());
        await request(RequestType.SendImage, bytes, ResponseType.ImageMessage);
        showNotice("");
    });
});

setInterval(refreshLists, 5000);
updateControls();
