-- A fixed, versioned text format. Loading never evaluates Lua code.
local Saves={}
local function count(value,maximum)
    return type(value)=='number' and value==math.floor(value) and value>=0 and value<=maximum
end
local function findOrder(id)
    for _,library in ipairs({WorkOrders.Training,WorkOrders.Jobs}) do
        for _,order in ipairs(library) do if order.Id==id then return order end end
    end
end
function Saves.EncodeCareer(c)
    return table.concat({'1',c.training,c.trainingComplete and 1 or 0,c.starterGranted and 1 or 0,
        c.credits,c.reserve,c.scrap,c.completed,c.failed,c.offerPage,c.serial,
        c.active and c.active.Order.Id or '-'},' ')
end
function Saves.DecodeCareer(line,settings)
    local version,training,complete,reward,credits,reserve,scrap,passed,failed,page,serial,id=
        line:match('^(%d+) (%d+) (%d+) (%d+) (%d+) (%d+) (%d+) (%d+) (%d+) (%d+) (%d+) ([%w%-]+)$')
    if version~='1' then return nil end
    training,complete,reward=tonumber(training),tonumber(complete),tonumber(reward)
    credits,reserve,scrap,passed,failed,page,serial=tonumber(credits),tonumber(reserve),tonumber(scrap),
        tonumber(passed),tonumber(failed),tonumber(page),tonumber(serial)
    if not (count(training,#WorkOrders.Training+1) and training>=1 and count(complete,1) and reward==complete
        and ((complete==1)==(training>#WorkOrders.Training))
        and count(credits,2147483647) and count(reserve,2147000000) and count(scrap,RecoveryScale-1)
        and count(passed,2147483647) and count(failed,2147483647) and count(page,2) and count(serial,2147483647)
        and serial>=passed+failed+training-1+(id=='-' and 0 or 1)
        and (complete==1 or (credits==0 and reserve==0 and scrap==0 and passed==0 and failed==0))) then
        return nil
    end
    local c=Career.New(settings)
    c.training,c.trainingComplete,c.starterGranted=training,complete==1,reward==1
    c.credits,c.reserve,c.scrap,c.completed,c.failed,c.offerPage,c.serial=credits,reserve,scrap,passed,failed,page,serial
    if id~='-' then
        local order=findOrder(id)
        if not order then return nil end
        c.serial=serial-1
        if not c:Start(order,order.Category=='TRAINING') then return nil end
    end
    return c
end
function Saves.Encode(profile)
    return table.concat({'BLOCKFORGE PROFILE 1',profile[1] or '-',profile[2] or '-',profile[3] or '-',''},'\n')
end
function Saves.Decode(data,settings)
    local one,two,three=data:match('^BLOCKFORGE PROFILE 1\n([^\n]+)\n([^\n]+)\n([^\n]+)\n$')
    if not one then return nil end
    local profile={one,two,three}
    for i,line in ipairs(profile) do
        if line=='-' then profile[i]=false
        elseif not Saves.DecodeCareer(line,settings) then return nil end
    end
    return profile
end
