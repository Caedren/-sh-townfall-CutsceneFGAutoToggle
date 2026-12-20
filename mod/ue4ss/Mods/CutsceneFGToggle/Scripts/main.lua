-- Cutscene FG Auto Toggle for Silent Hill: Townfall (UE4SS Lua part)
-- Detects cutscenes and writes "cut" or "game" to state.txt in this folder.
-- The OptiScaler plugin (plugins\CutsceneFGAutoToggle.asi) reads that file and toggles frame generation.
-- Detection: a Level Sequence from /Game/Townfall/Animation/Cinematics/ is playing.
-- Log: [CutsceneFG] lines in ue4ss\UE4SS.log.
-- To disable the mod: delete enabled.txt in this folder.

local TAG = "[CutsceneFG] "
local POLL_MS = 500
local CINEMATIC_PATH = "/Game/Townfall/Animation/Cinematics/"

local function log(msg)
    print(TAG .. os.date("%H:%M:%S") .. " " .. msg .. "\n")
end

-- Mod folder
local modDir = "ue4ss\\Mods\\CutsceneFGToggle"
pcall(function()
    local src = debug.getinfo(1, "S").source
    src = src:gsub("^@", "")
    local dir = src:gsub("[/\\]Scripts[/\\]main%.lua$", "")
    if dir ~= src then modDir = dir end
end)
local stateFile = modDir .. "\\state.txt"

local function writeState(s)
    local f = io.open(stateFile, "w")
    if f then
        f:write(s)
        f:close()
        return true
    end
    log("cannot write " .. stateFile)
    return false
end

writeState("game")
log("loaded, state file: " .. stateFile)

local function sequenceName(p)
    local ok, n = pcall(function()
        local seq = p:GetSequence()
        if seq ~= nil and seq:IsValid() then return seq:GetFullName() end
        return ""
    end)
    if ok and n ~= nil then return n end
    return ""
end

local inCutscene = false

local function poll()
    local playingName = nil
    local players = FindAllOf("LevelSequencePlayer")
    if players ~= nil then
        for _, p in ipairs(players) do
            if p:IsValid() then
                local ok, isPlaying = pcall(function() return p:IsPlaying() end)
                if ok and isPlaying then
                    local name = sequenceName(p)
                    if string.find(name, CINEMATIC_PATH, 1, true) then
                        playingName = name
                        break
                    end
                end
            end
        end
    end

    if playingName ~= nil and not inCutscene then
        inCutscene = true
        writeState("cut")
        log("cutscene START -> FG off | " .. playingName)
    elseif playingName == nil and inCutscene then
        inCutscene = false
        writeState("game")
        log("cutscene END -> FG on")
    end
end

LoopAsync(POLL_MS, function()
    ExecuteInGameThread(function()
        local ok, err = pcall(poll)
        if not ok then log("error: " .. tostring(err)) end
    end)
    return false
end)
