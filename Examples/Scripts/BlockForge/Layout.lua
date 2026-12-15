-- Shared world-space UI geometry, used by both drawing and hit testing.
local UI={TextBase=12,Ghost=10,Empty=11,Panel=48,Button=49,Disabled=50,Highlight=51}
function UI.Grid(c)
    return -5.5,1.0,7/c.Grid
end
function UI.Tile(index)
    return {x=3+((index-1)%4)*3.5,y=1.5-math.floor((index-1)/4)*3.6,w=3.2,h=3.3}
end
function UI.Contains(r,x,y)
    return x and x>=r.x and y>=r.y and x<r.x+r.w and y<r.y+r.h
end
function UI.Buttons(g,selected)
    local fabrication=g.phase=='fabrication'
    local valid=g:CheckDraft(g.draft,g.editing)
    local piece=g.collection[selected]~=nil
    return {
        {id=g.editing and 'save' or 'add',label=g.editing and 'SAVE CHANGES' or 'ADD PIECE',x=-5.5,y=-3.3,w=7,h=1.3,enabled=fabrication and valid},
        {id='clear',label='CLEAR BUILDER',x=-5.5,y=-4.9,w=7,h=1.3,enabled=fabrication and #g.draft>0},
        {id='cancel',label='CANCEL EDIT',x=-5.5,y=-6.5,w=7,h=1.3,enabled=fabrication and g.editing~=nil},
        {id='begin',label='BEGIN PROCESSING',x=-5.5,y=-8.3,w=7,h=1.5,enabled=fabrication and not g.editing and #g.collection>=g.c.MinBatch},
        {id='edit',label='EDIT SELECTED',x=3,y=7,w=6.7,h=1.3,enabled=fabrication and not g.editing and piece},
        {id='remove',label='REMOVE SELECTED',x=10,y=7,w=6.7,h=1.3,enabled=fabrication and not g.editing and piece}
    }
end
function UI.Hit(g,selected,x,y)
    if g.phase~='fabrication' or not x then return nil end
    for _,b in ipairs(UI.Buttons(g,selected)) do if UI.Contains(b,x,y) then return 'button',b end end
    local gx,gy,step=UI.Grid(g.c)
    if UI.Contains({x=gx,y=gy,w=7,h=7},x,y) then return 'grid',math.floor((x-gx)/step),math.floor((y-gy)/step) end
    for i=1,10 do
        if UI.Contains({x=-5.5+(i-1)*0.7,y=-1.4,w=0.64,h=0.65},x,y) then return 'color',i end
    end
    if not g.editing then
        for i=1,#g.collection do if UI.Contains(UI.Tile(i),x,y) then return 'piece',i end end
    end
end
