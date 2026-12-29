const fs = require('fs');
const path = require('path');

const WAITING_TIME_MAX = 10000;
const ROOT = path.join(__dirname, 'sandbox');

// Testing functions from editor.html:
//   testing_visible(id)        - Returns true if element is visible
//   testing_value(id)          - Returns element value: '1'/'0' for checkbox, "'a' 'b'" for list and node tree, false if element is missing
//   testing_action(id, value)  - Clicks element with onclick, otherwise sets value and dispatches 'change'. Returns false if element is missing
//   testing_scene_stat()       - Returns scene counters: { arrowsCount, lineSetsCount, boundingSpheresCount, boundingBoxesCount, voxelMeshesCount, groundMeshesCount, vegetationsCount, particleEmittersCount }
//   testing_mtool_position()   - Returns moving tool position { x, y, z }, fields are undefined if there is no moving tool

async function waitUntil(condition) {
    const timeout = Date.now() + WAITING_TIME_MAX;
    while (await condition() == false) {
        if (Date.now() > timeout) {
            return false;
        }
        await new Promise(resolve => setTimeout(resolve, 20));
    }
    return true;
}
async function expect(page, fn, expected, name) {
    const where = new Error().stack.split('\n')[3].trim();
    if (await waitUntil(async () => await page.evaluate(`(${fn})()`) === expected) == false) {
        throw new Error(name + ' failed: ' + where);
    }
}
function EXPECT_TRUE(page, fn) {
    return expect(page, fn, true, 'EXPECT_TRUE');
}
function EXPECT_FALSE(page, fn) {
    return expect(page, fn, false, 'EXPECT_FALSE');
}
function EXPECT_VISIBLE(page, id) {
    return expect(page, `() => testing_visible('${id}')`, true, 'EXPECT_VISIBLE');
}
function EXPECT_HIDDEN(page, id) {
    return expect(page, `() => testing_visible('${id}')`, false, 'EXPECT_HIDDEN');
}
async function expectFiles(paths, expected, name) {
    const where = new Error().stack.split('\n')[3].trim();
    const unexpected = () => paths.filter(p => fs.existsSync(path.join(ROOT, p)) != expected);
    if (await waitUntil(() => unexpected().length == 0) == false) {
        throw new Error(name + ' failed: ' + where + '\n' + unexpected().join('\n'));
    }
}
function EXPECT_FILES_EXIST(...paths) {
    return expectFiles(paths, true, 'EXPECT_FILES_EXIST');
}
function EXPECT_FILES_NOT_EXIST(...paths) {
    return expectFiles(paths, false, 'EXPECT_FILES_NOT_EXIST');
}
async function ACTION(page, id, value) {
    const where = new Error().stack.split('\n')[2].trim();
    const clickable = await page.evaluate(id => document.getElementById(id)?.onclick != null, id);
    const done = clickable
        ? page.click('#' + id, { timeout: WAITING_TIME_MAX }).then(() => true)
        : page.evaluate(([id, value]) => testing_action(id, value), [id, value]);
    if (await done.catch(e => { throw new Error('ACTION failed: ' + id + ' ' + where + '\n' + e.message); }) == false) {
        throw new Error('ACTION failed: ' + id + ' ' + where);
    }
}

function enableNode(page, id, value) {
    return page.evaluate(([id, value]) => {
        const e = utility.nodeTreeItem(id).querySelector('input');
        if (e.checked != value) {
            e.click();
        }
    }, [id, value]);
}
function nodeState(id) {
    const item = utility.nodeTreeItem(id);
    return (item.querySelector('input').checked ? 'on' : 'off') + (item.closest('.editor_nodes_off') ? ' dimmed' : '');
}

async function addVoxelMesh(page) {
    await ACTION(page, 'button_node_new');
    await EXPECT_VISIBLE(page, 'add_node_menu');
    await ACTION(page, 'new_node_10');
    await EXPECT_HIDDEN(page, 'add_node_menu');
    await EXPECT_VISIBLE(page, 'node_1_resource_list');
    await EXPECT_TRUE(page, () => document.getElementById('node_resource_list').options.length > 0);
    const model = await page.evaluate(() => document.getElementById('node_resource_list').options[0].value);
    await ACTION(page, 'node_resource_list', model);
}

// Editor testing scenarios
module.exports = {
    scenario_voxel_mesh_is_added_moved_and_removed: async page => {
        const deleteNode = async id => {
            await page.evaluate(id => utility.selectNode(id), id);
            await ACTION(page, 'button_node_delete');
        };
        await ACTION(page, 'button_node_new');
        await EXPECT_VISIBLE(page, 'add_node_menu');
        await ACTION(page, 'node_tree');
        await EXPECT_HIDDEN(page, 'add_node_menu');
        await addVoxelMesh(page);
        await addVoxelMesh(page);
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 2);
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new0' 'new1'");
        await deleteNode('new0');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new1'");
        await deleteNode('new1');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 0);
        await EXPECT_TRUE(page, () => testing_value('node_tree') == '');
        await addVoxelMesh(page);
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
        await ACTION(page, 'inspect_node_x', '5');
        await EXPECT_TRUE(page, () => testing_mtool_position().x == 5);
        for (const icon of ['axis_off.svg', 'axis.svg', 'axis_off.svg']) {
            await ACTION(page, 'button_axis_switch');
            await EXPECT_TRUE(page, `() => document.querySelector('#button_axis_switch img').src.endsWith('/${icon}')`);
        }
    },
    scenario_wireframe_is_switched: async page => {
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await ACTION(page, 'node_resource_list', 'meshes/ruins');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
        await page.evaluate(() => uiBindings.spaceClick(null));
        for (const icon of ['wireframe.svg', 'wireframe_off.svg', 'wireframe.svg']) {
            await ACTION(page, 'button_wireframe_switch');
            await EXPECT_TRUE(page, `() => document.querySelector('#button_wireframe_switch img').src.endsWith('/${icon}')`);
        }
    },
    scenario_nodes_are_renamed: async page => {
        for (const name of ['new0', 'new1', 'new2', 'new3']) {
            await ACTION(page, 'button_node_new');
            await ACTION(page, 'new_node_10');
            await EXPECT_TRUE(page, `() => testing_value('inspect_node_name') == '${name}'`);
        }
        const rename = async (old, nv) => {
            await page.evaluate(id => utility.selectNode(id), old);
            await EXPECT_TRUE(page, `() => testing_value('inspect_node_name') == '${old}'`);
            await ACTION(page, 'inspect_node_name', nv);
        };
        await rename('new1', 'new0.new1');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new0' 'new0.new1' 'new2' 'new3'");
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0.new1');
        await rename('new2', 'new0.new1.new2');
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0.new1.new2');
        await rename('new0', 'root');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new3' 'root' 'root.new1' 'root.new1.new2'");
        await rename('root', 'new3.root');
        const tree = "'new3' 'new3.root' 'new3.root.new1' 'new3.root.new1.new2'";
        await EXPECT_TRUE(page, `() => testing_value('node_tree') == "${tree}"`);
        for (const name of ['new3', 'missing.new3.root', 'new3.root.new1.root']) {
            await ACTION(page, 'inspect_node_name', name);
            await EXPECT_VISIBLE(page, 'editor_message');
            await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new3.root');
            await EXPECT_TRUE(page, `() => testing_value('node_tree') == "${tree}"`);
        }
    },
    scenario_complex_node_tree: async page => {
        const shape = [
            [[[[[]]], []], [[], []]],
            [[[], []], [[]]],
            [[[]], []],
        ];
        const expected = [];
        const build = async (parent, children) => {
            for (const child of children) {
                await ACTION(page, 'button_node_new');
                await ACTION(page, 'new_node_10');
                await EXPECT_TRUE(page, `() => !['', '${expected.at(-1) ?? ''}'].includes(testing_value('inspect_node_name'))`);
                const name = await page.evaluate(() => testing_value('inspect_node_name'));
                const path = parent ? parent + '.' + name : name;
                if (parent) {
                    await ACTION(page, 'inspect_node_name', path);
                    await EXPECT_TRUE(page, `() => testing_value('inspect_node_name') == '${path}'`);
                }
                expected.push(path);
                await build(path, child);
            }
        };
        await build('', shape);
        const deepest = expected.reduce((a, b) => b.split('.').length > a.split('.').length ? b : a);
        await EXPECT_TRUE(page, `() => testing_value('node_tree') == "${expected.map(p => `'${p}'`).join(' ')}"`);
        await EXPECT_TRUE(page, `() => document.querySelector('[data-id="${deepest}"]').checkVisibility({ visibilityProperty: true })`);
    },
    scenario_voxel_mesh_resource_is_cloned_and_deleted: async page => {
        const clone = ['resources/meshes/knight_clone.vox', 'resources/meshes/knight_clone.txt', 'binary_editor/data/meshes/knight_clone.vxm'];
        await EXPECT_FILES_EXIST('resources/meshes/knight.vox', 'resources/meshes/knight.txt');
        await EXPECT_FILES_NOT_EXIST(...clone);
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await EXPECT_TRUE(page, () => testing_value('node_resource_list').includes("'meshes/knight'"));
        await ACTION(page, 'node_resource_list', 'meshes/knight');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
        page.once('dialog', dialog => dialog.accept('meshes/knight_clone'));
        await ACTION(page, 'button_resource_clone');
        await EXPECT_TRUE(page, () => testing_value('node_resource_list').includes("'meshes/knight_clone'"));
        await EXPECT_HIDDEN(page, 'processing_popup');
        await EXPECT_FILES_EXIST(...clone);
        await EXPECT_TRUE(page, async () => {
            const [a, b] = await Promise.all(['knight', 'knight_clone'].map(name => fetch('/fs/resources/meshes/' + name + '.vox').then(r => r.arrayBuffer())));
            return a.byteLength > 0 && String(new Uint8Array(a)) == String(new Uint8Array(b));
        });
        const loaded = page.waitForResponse(r => r.url().endsWith('/knight_clone.vxm') && r.ok(), { timeout: WAITING_TIME_MAX });
        await ACTION(page, 'node_resource_list', 'meshes/knight_clone');
        await loaded.then(response => response.finished());
        await page.evaluate(() => utility.selectNode('new0'));
        await EXPECT_TRUE(page, () => document.getElementById('node_resource_list').value == 'meshes/knight_clone');
        await ACTION(page, 'button_resource_delete');
        await EXPECT_TRUE(page, () => !testing_value('node_resource_list').includes("'meshes/knight_clone'"));
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 0);
        await EXPECT_FILES_NOT_EXIST(...clone);
        await ACTION(page, 'node_resource_list', 'meshes/knight');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
    },
    scenario_prefab_and_voxel_mesh_center_offset_are_saved: async page => {
        await EXPECT_FILES_NOT_EXIST('resources/prefabs/prefab.txt');
        for (const [name, mesh] of [['new0', 'meshes/1x1x1'], ['new1', 'meshes/ruins']]) {
            await ACTION(page, 'button_node_new');
            await ACTION(page, 'new_node_10');
            await EXPECT_TRUE(page, `() => testing_value('inspect_node_name') == '${name}'`);
            await ACTION(page, 'node_resource_list', mesh);
        }
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 2);
        await ACTION(page, 'inspect_node_name', 'new0.new1');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new0' 'new0.new1'");
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0.new1');
        await ACTION(page, 'inspect_node_x', '20');
        await EXPECT_TRUE(page, () => testing_mtool_position().x == 20);
        const selectNode = async id => {
            await page.evaluate(id => utility.selectNode(id), id);
            await EXPECT_TRUE(page, `() => testing_value('inspect_node_name') == '${id}'`);
        };
        await selectNode('new0');
        await EXPECT_TRUE(page, () => testing_mtool_position().x == 0);
        await ACTION(page, 'button_prefab_save');
        await EXPECT_FILES_EXIST('resources/prefabs/prefab.txt');
        await EXPECT_HIDDEN(page, 'processing_popup');
        await EXPECT_TRUE(page, async () => {
            const text = await fetch('/fs/resources/prefabs/prefab.txt').then(r => r.text());
            const nodes = [...text.matchAll(/([\w.]+) \{\s*([^}]*?)\s*\}/g)].map(([, name, body]) => name + ': ' + body.split(/\s*\n\s*/).join(', '));
            return nodes.join('\n') == [
                'new0: enabled : bool = true, resourcePath : string = "meshes/1x1x1", transform : vector4f[4] = 1.0000 0.0000 0.0000 0.0000  0.0000 1.0000 0.0000 0.0000  0.0000 0.0000 1.0000 0.0000  0.0000 0.0000 0.0000 1.0000, type : integer = 10',
                'new0.new1: enabled : bool = true, parentIndex : integer = 0, resourcePath : string = "meshes/ruins", transform : vector4f[4] = 1.0000 0.0000 0.0000 0.0000  0.0000 1.0000 0.0000 0.0000  0.0000 0.0000 1.0000 0.0000  20.0000 0.0000 0.0000 1.0000, type : integer = 10',
            ].join('\n');
        });
        await EXPECT_TRUE(page, async () => (await fetch('/data/prefabs.bin').then(r => r.text())).includes('prefabs/prefab\0'));
        const offset = { inspect_mesh_cx: 1, inspect_mesh_cy: 2, inspect_mesh_cz: 0.5 };
        const editNew0 = async () => {
            await selectNode('new0');
            await ACTION(page, 'button_resource_edit');
            await EXPECT_VISIBLE(page, 'voxel_mesh_edit_0');
        };
        await editNew0();
        for (const [id, value] of Object.entries(offset)) {
            await ACTION(page, id, String(value));
        }
        await ACTION(page, 'button_resource_save');
        await EXPECT_HIDDEN(page, 'processing_popup');
        await EXPECT_FILES_EXIST('resources/meshes/1x1x1.txt');
        await selectNode('new0.new1');
        await editNew0();
        for (const [id, value] of Object.entries(offset)) {
            await EXPECT_TRUE(page, `() => Number(testing_value('${id}')) == ${value}`);
        }
    },
    scenario_nodes_are_enabled_and_disabled: async page => {
        await addVoxelMesh(page);
        await addVoxelMesh(page);
        await ACTION(page, 'inspect_node_name', 'new0.new1');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'new0' 'new0.new1'");
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 2);
        await enableNode(page, 'new0.new1', false);
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 1);
        await EXPECT_TRUE(page, `() => (${nodeState})('new0.new1') == 'off dimmed'`);
        await enableNode(page, 'new0', false);
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 0);
        await enableNode(page, 'new0.new1', true);
        await EXPECT_TRUE(page, `() => (${nodeState})('new0.new1') == 'on dimmed'`);
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 0);
        await page.evaluate(() => utility.selectNode('new0'));
        await ACTION(page, 'inspect_node_x', '5');
        await EXPECT_TRUE(page, () => testing_mtool_position().x == 5);
        await ACTION(page, 'inspect_node_name', 'root');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'root' 'root.new1'");
        await EXPECT_TRUE(page, `() => (${nodeState})('root') == 'off dimmed'`);
        await enableNode(page, 'root', true);
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 2);
        await EXPECT_TRUE(page, `() => (${nodeState})('root.new1') == 'on'`);
    },
    scenario_node_is_selected_by_row_click: async page => {
        await addVoxelMesh(page);
        await addVoxelMesh(page);
        await ACTION(page, 'inspect_node_name', 'new0.new1');
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0.new1');
        const row = page.locator('.editor_nodes_item[data-id="new0"] > .editor_nodes_row');
        await row.locator('.editor_nodes_toggle').click();
        await EXPECT_TRUE(page, () => utility.nodeTreeItem('new0').classList.contains('editor_nodes_closed'));
        await row.locator('.editor_nodes_toggle').click();
        await row.locator('input').click();
        await EXPECT_TRUE(page, `() => (${nodeState})('new0') == 'off dimmed'`);
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0.new1');
        const box = await row.boundingBox();
        await row.click({ position: { x: box.width - 4, y: box.height / 2 } });
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0');
    },
    scenario_prefab_disabled_node_is_saved_and_loaded: async page => {
        await addVoxelMesh(page);
        await addVoxelMesh(page);
        await ACTION(page, 'inspect_node_name', 'new0.new1');
        await enableNode(page, 'new0.new1', false);
        await page.evaluate(() => utility.selectNode('new0'));
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0');
        await ACTION(page, 'button_prefab_save');
        await EXPECT_FILES_EXIST('resources/prefabs/prefab.txt');
        await EXPECT_HIDDEN(page, 'processing_popup');
        await EXPECT_TRUE(page, async () => (await fetch('/fs/resources/prefabs/prefab.txt').then(r => r.text())).includes('enabled : bool = false'));
        await ACTION(page, 'button_node_delete');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == '');
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_0');
        await EXPECT_TRUE(page, () => testing_value('node_resource_list').includes("'prefabs/prefab'"));
        await ACTION(page, 'node_resource_list', 'prefabs/prefab');
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 2);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_TRUE(page, () => testing_value('node_tree') == "'p0' 'new0' 'new0.new1'");
        await EXPECT_TRUE(page, `() => (${nodeState})('new0') == 'on'`);
        await EXPECT_TRUE(page, `() => (${nodeState})('new0.new1') == 'off dimmed'`);
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 4);
        await EXPECT_TRUE(page, () => testing_scene_stat().enabledVoxelMeshesCount == 3);
    },
    scenario_voxel_mesh_inspector_values: async page => {
        const position = { inspect_node_x: 1, inspect_node_y: 2, inspect_node_z: 3 };
        const meshes = {
            'meshes/knight': { offset: [7, 0, 7], animations: { attack: [7, 13, 700], death: [14, 23, 1200], idle: [0, 0, 1000], walk: [1, 6, 1000] } },
            'meshes/1x1x1': { offset: [0, 0, 0], animations: {} },
            'meshes/ruins': { offset: [0, 0, 0], animations: {} },
        };
        const expectNode = async mesh => {
            await EXPECT_TRUE(page, `() => document.getElementById('node_resource_list').value == '${mesh}'`);
            await EXPECT_VISIBLE(page, 'node_1_resource_list');
            await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0');
            for (const [id, value] of Object.entries(position)) {
                await EXPECT_TRUE(page, `() => Number(testing_value('${id}')) == ${value}`);
            }
            await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
        };
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await EXPECT_TRUE(page, () => testing_value('inspect_node_name') == 'new0');
        for (const [id, value] of Object.entries(position)) {
            await ACTION(page, id, String(value));
        }
        for (const [mesh, { offset, animations }] of Object.entries(meshes)) {
            await ACTION(page, 'node_resource_list', mesh);
            await expectNode(mesh);
            await ACTION(page, 'button_resource_edit');
            await EXPECT_VISIBLE(page, 'voxel_mesh_edit_0');
            for (const [i, id] of ['inspect_mesh_cx', 'inspect_mesh_cy', 'inspect_mesh_cz'].entries()) {
                await EXPECT_TRUE(page, `() => Number(testing_value('${id}')) == ${offset[i]}`);
            }
            await EXPECT_TRUE(page, `() => [...document.getElementById('inspect_mesh_anim_list').options].map(o => o.value).sort().join() == '${Object.keys(animations)}'`);
            await EXPECT_TRUE(page, () => testing_value('inspect_mesh_anim_name') == document.getElementById('inspect_mesh_anim_list').value);
            for (const [name, [first, last, time]] of Object.entries(animations)) {
                await ACTION(page, 'inspect_mesh_anim_list', name);
                await EXPECT_TRUE(page, `() => testing_value('inspect_mesh_anim_name') == '${name}'`);
                await EXPECT_TRUE(page, `() => [${first}, ${last}, ${time}].join() == ['first', 'last', 'time'].map(k => Number(testing_value('inspect_mesh_anim_' + k))).join()`);
            }
            await ACTION(page, 'button_resource_discard');
            await EXPECT_HIDDEN(page, 'voxel_mesh_edit_0');
            await expectNode(mesh);
        }
        await page.evaluate(() => uiBindings.spaceClick(null));
        await EXPECT_HIDDEN(page, 'node_1_resource_list');
        await page.evaluate(() => utility.selectNode('new0'));
        await expectNode('meshes/ruins');
    },
    scenario_voxel_mesh_frame_slider: async page => {
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await ACTION(page, 'node_resource_list', 'meshes/knight');
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'voxel_mesh_edit_1');
        await ACTION(page, 'inspect_mesh_anim_list', 'death');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_frame').min == '14' && document.getElementById('inspect_mesh_frame').max == '23');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_mesh_frame');
            slider.value = slider.max;
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, () => testing_value('inspect_mesh_frame') == '23');
    },
    scenario_voxel_mesh_animation_is_deleted: async page => {
        const animations = () => [...document.getElementById('inspect_mesh_anim_list').options].map(o => o.value).sort().join();
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await ACTION(page, 'node_resource_list', 'meshes/knight');
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'voxel_mesh_edit_1');
        await EXPECT_TRUE(page, `() => (${animations})() == 'attack,death,idle,walk'`);
        await ACTION(page, 'inspect_mesh_anim_list', 'idle');
        await EXPECT_TRUE(page, () => testing_value('inspect_mesh_anim_name') == 'idle');
        await ACTION(page, 'button_mesh_anim_delete');
        await EXPECT_TRUE(page, `() => (${animations})() == 'attack,death,walk'`);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_mesh_anim_last')) > 0);
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_anim_list').selectedIndex == 0);
        await EXPECT_TRUE(page, () => testing_value('inspect_mesh_anim_name') == document.getElementById('inspect_mesh_anim_list').value);
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_frame').min == testing_value('inspect_mesh_anim_first'));
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_frame').max == testing_value('inspect_mesh_anim_last'));
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_mesh_frame');
            slider.value = slider.max;
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, () => testing_value('inspect_mesh_frame') == testing_value('inspect_mesh_anim_last'));
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
    },
    scenario_voxel_mesh_animation_is_added: async page => {
        const animations = () => [...document.getElementById('inspect_mesh_anim_list').options].map(o => o.value).sort().join();
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_10');
        await ACTION(page, 'node_resource_list', 'meshes/knight');
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'voxel_mesh_edit_1');
        await EXPECT_TRUE(page, `() => (${animations})() == 'attack,death,idle,walk'`);
        await ACTION(page, 'button_mesh_anim_add');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_anim_list').options.length == 5);
        const name = await page.evaluate(() => document.getElementById('inspect_mesh_anim_list').value);
        await EXPECT_FALSE(page, `() => ['', 'attack', 'death', 'idle', 'walk'].includes('${name}')`);
        await EXPECT_TRUE(page, `() => testing_value('inspect_mesh_anim_name') == '${name}'`);
        await EXPECT_TRUE(page, () => ['first', 'last', 'time'].map(k => Number(testing_value('inspect_mesh_anim_' + k))).join() == '0,0,100');
        await ACTION(page, 'inspect_mesh_anim_last', '9');
        await ACTION(page, 'inspect_mesh_anim_first', '5');
        await EXPECT_TRUE(page, () => ['first', 'last', 'time'].map(k => Number(testing_value('inspect_mesh_anim_' + k))).join() == '5,9,100');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_mesh_frame').min == '5' && document.getElementById('inspect_mesh_frame').max == '9');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_mesh_frame');
            slider.value = slider.max;
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, () => testing_value('inspect_mesh_frame') == '9');
        await EXPECT_TRUE(page, () => testing_scene_stat().voxelMeshesCount == 1);
    },
    scenario_particles_emission_time: async page => {
        const slide = value => page.evaluate(value => {
            const slider = document.getElementById('inspect_ptc_time_offset');
            slider.value = value;
            slider.dispatchEvent(new Event('input'));
        }, value);
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_20');
        await ACTION(page, 'node_resource_list', 'emitters/basic');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'inspect_ptc_emission_time');
        await ACTION(page, 'inspect_ptc_emission_time', '2000');
        await ACTION(page, 'button_ptc_restart');
        await slide('0.5');
        await EXPECT_TRUE(page, () => testing_value('inspect_ptc_emission_time') == '2000');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
    },
    scenario_particles_count_is_changed: async page => {
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_20');
        await ACTION(page, 'node_resource_list', 'emitters/basic');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'inspect_ptc_count');
        await EXPECT_TRUE(page, () => testing_value('inspect_ptc_count') == '3');
        await ACTION(page, 'inspect_ptc_count', '12');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_ptc_time_offset');
            slider.value = '0.5';
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, () => testing_value('inspect_ptc_count') == '12');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
    },
    scenario_particles_end_shape_offset_is_changed: async page => {
        const offset = () => ['x', 'y', 'z'].map(k => Number(testing_value('inspect_ptc_end_offset_' + k))).join();
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_20');
        await ACTION(page, 'node_resource_list', 'emitters/basic');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'inspect_ptc_end_offset_x');
        await EXPECT_TRUE(page, `() => (${offset})() == '0,10,0'`);
        await ACTION(page, 'inspect_ptc_end_offset_x', '10');
        await ACTION(page, 'inspect_ptc_end_offset_y', '5');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_ptc_time_offset');
            slider.value = '0.5';
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, `() => (${offset})() == '10,5,0'`);
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
    },
    scenario_particles_color_graph: async page => {
        const stripColor = kx => `() => {
            const c = document.querySelectorAll('#inspect_ptc_color_graph canvas')[2];
            return String(c.getContext('2d').getImageData(Math.floor(c.width * ${kx}), c.height >> 1, 1, 1).data.slice(0, 3));
        }`;
        const editEmitter = async (emitter, color) => {
            await ACTION(page, 'node_resource_list', emitter);
            await ACTION(page, 'button_resource_edit');
            await EXPECT_VISIBLE(page, 'inspect_ptc_color_graph');
            await EXPECT_TRUE(page, `() => (${stripColor(0.75)})() == '${color}'`);
        };
        const drag = async (index, from, to) => {
            const rect = await page.evaluate(index => {
                const c = document.querySelectorAll('#inspect_ptc_color_graph canvas')[index];
                c.scrollIntoView({ block: 'center' });
                const r = c.getBoundingClientRect();
                return { x: r.x, y: r.y, w: r.width, h: r.height };
            }, index);
            await page.mouse.move(rect.x + rect.w * from[0], rect.y + rect.h * from[1]);
            await page.mouse.down();
            await page.mouse.move(rect.x + rect.w * to[0], rect.y + rect.h * to[1]);
            await page.mouse.up();
        };
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_20');
        await editEmitter('emitters/basic', '255,255,255');
        await drag(2, [0.5, 0.5], [0.5, 0.5]);
        await drag(0, [0.5, 0.5], [2.0, -1.0]);
        await drag(1, [0.5, 0.5], [0.5, 2.0]);
        await EXPECT_TRUE(page, `() => (${stripColor(0.75)})() == '255,0,0'`);
        await drag(2, [0.9, 0.5], [0.9, 0.5]);
        await drag(0, [0.5, 0.5], [-1.0, 2.0]);
        await EXPECT_TRUE(page, `() => (${stripColor(0.95)})() == '0,0,0'`);
        await page.click('#inspect_ptc_color_graph button');
        await EXPECT_TRUE(page, `() => (${stripColor(0.95)})() == '255,0,0'`);
        await ACTION(page, 'button_resource_save');
        await EXPECT_HIDDEN(page, 'processing_popup');
        await EXPECT_TRUE(page, async () => /colorGraphData : string = "0\.0000 0xffffff 0\.\d{4} 0xff0000"/.test(await fetch('/fs/resources/emitters/basic.txt').then(r => r.text())));
        await editEmitter('emitters/test', '255,255,255');
        await ACTION(page, 'button_resource_discard');
        await editEmitter('emitters/basic', '255,0,0');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_ptc_time_offset');
            slider.value = '0.5';
            slider.dispatchEvent(new Event('input'));
        });
    },
    scenario_particles_start_shape_type_is_changed: async page => {
        const args = () => [0, 1, 2].map(i => Number(testing_value('inspect_ptc_sshape_arg' + i))).join();
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount) + 3;
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_20');
        await ACTION(page, 'node_resource_list', 'emitters/basic');
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'inspect_ptc_sshape_type');
        await EXPECT_TRUE(page, () => testing_value('inspect_ptc_sshape_type') == '1');
        for (const i of [0, 1, 2]) {
            await ACTION(page, 'inspect_ptc_sshape_arg' + i, '8');
        }
        await ACTION(page, 'inspect_ptc_sshape_type', '2');
        await page.evaluate(() => {
            const slider = document.getElementById('inspect_ptc_time_offset');
            slider.value = '0.5';
            slider.dispatchEvent(new Event('input'));
        });
        await EXPECT_TRUE(page, () => testing_value('inspect_ptc_sshape_type') == '2');
        await EXPECT_TRUE(page, `() => (${args})() == '8,8,8'`);
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
        await EXPECT_TRUE(page, () => testing_scene_stat().particleEmittersCount == 1);
    },
    scenario_raycast_shape_point_is_added: async page => {
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_30');
        await ACTION(page, 'node_resource_list', 'raycast/test_sphere');
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 2);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'raycast_edit_0');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 2);
        await ACTION(page, 'button_raycast_point_add');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 3);
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 3);
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').selectedOptions[0].text == '0.0000 0.0000 0.0000');
        await ACTION(page, 'inspect_raycast_shape_point_x', '15');
        await ACTION(page, 'inspect_raycast_shape_arg_x', '3');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').selectedOptions[0].text == '15.0000 0.0000 0.0000');
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_raycast_shape_arg_x')) == 3);
    },
    scenario_raycast_shape_point_is_deleted: async page => {
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_30');
        await ACTION(page, 'node_resource_list', 'raycast/test_sphere');
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 2);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'raycast_edit_0');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 2);
        const origin = await page.evaluate(() => [...document.getElementById('inspect_raycast_shape_pointlist').options].find(o => o.text == '0.0000 0.0000 0.0000').value);
        await ACTION(page, 'inspect_raycast_shape_pointlist', origin);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_raycast_shape_arg_x')) == 10);
        await ACTION(page, 'button_raycast_point_delete');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 1);
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 1);
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').selectedOptions[0].text == '0.0000 10.1319 0.0000');
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_raycast_shape_arg_x')) == 5);
    },
    scenario_raycast_shape_type_is_changed: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingBoxesCount != null);
        const boxes = await page.evaluate(() => testing_scene_stat().boundingBoxesCount);
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_30');
        await ACTION(page, 'node_resource_list', 'raycast/test_sphere');
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 2);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'raycast_edit_0');
        await EXPECT_TRUE(page, () => testing_value('inspect_raycast_shape_type') == '1');
        await ACTION(page, 'inspect_raycast_shape_type', '2');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 0);
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 0);
        await ACTION(page, 'button_raycast_point_add');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 1);
        await EXPECT_TRUE(page, `() => testing_scene_stat().boundingBoxesCount == ${boxes + 1}`);
        await EXPECT_TRUE(page, () => testing_scene_stat().boundingSpheresCount == 0);
        await ACTION(page, 'inspect_raycast_shape_arg_x', '10');
        await ACTION(page, 'inspect_raycast_shape_arg_y', '5');
        await ACTION(page, 'inspect_raycast_shape_arg_z', '15');
        await EXPECT_TRUE(page, () => ['x', 'y', 'z'].map(k => Number(testing_value('inspect_raycast_shape_arg_' + k))).join() == '10,5,15');
    },
    scenario_raycast_cylinder_point_is_added: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount);
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_30');
        await ACTION(page, 'node_resource_list', 'raycast/test_cylinder');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets + 2}`);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'raycast_edit_0');
        await EXPECT_TRUE(page, () => testing_value('inspect_raycast_shape_type') == '3');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 2);
        await ACTION(page, 'button_raycast_point_add');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_raycast_shape_pointlist').options.length == 3);
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets + 3}`);
        await EXPECT_TRUE(page, () => ['x', 'y'].map(k => Number(testing_value('inspect_raycast_shape_arg_' + k))).join() == '1,1');
        await ACTION(page, 'inspect_raycast_shape_arg_x', '3');
        await ACTION(page, 'inspect_raycast_shape_arg_y', '7');
        await EXPECT_TRUE(page, () => ['x', 'y'].map(k => Number(testing_value('inspect_raycast_shape_arg_' + k))).join() == '3,7');
    },
    scenario_collision_shape_point_is_added: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount) + 1;
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_31');
        await ACTION(page, 'node_resource_list', 'collision/test_polygon_xz');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'collision_edit_0_obstacle');
        await EXPECT_HIDDEN(page, 'collision_edit_0_actor');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 6);
        await ACTION(page, 'button_collision_point_add');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 7);
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').selectedOptions[0].text == '-13.3836 -3.6055');
        await ACTION(page, 'inspect_collision_shape_p1', '-5');
        await ACTION(page, 'inspect_collision_shape_p2', '-15');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').selectedOptions[0].text == '-5.0000 -15.0000');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
    },
    scenario_collision_shape_point_is_deleted: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount) + 1;
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_31');
        await ACTION(page, 'node_resource_list', 'collision/test_polygon_xz');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'collision_edit_0_obstacle');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 6);
        const point = await page.evaluate(() => [...document.getElementById('inspect_collision_shape_pointlist').options].find(o => o.text == '10.0000 0.0000').value);
        await ACTION(page, 'inspect_collision_shape_pointlist', point);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_p1')) == 10);
        await ACTION(page, 'button_collision_point_delete');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 5);
        await EXPECT_FALSE(page, () => [...document.getElementById('inspect_collision_shape_pointlist').options].some(o => o.text == '10.0000 0.0000'));
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').selectedOptions[0].text == '0.0000 -2.7633');
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_p2')) == -2.7633);
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
    },
    scenario_collision_circle_radius_is_changed: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount) + 1;
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_31');
        await ACTION(page, 'node_resource_list', 'collision/test_circle_xz');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'collision_edit_0_actor');
        await EXPECT_HIDDEN(page, 'collision_edit_0_obstacle');
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_mass')) == 100);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_radius')) == 5);
        await ACTION(page, 'inspect_collision_shape_radius', '15');
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_radius')) == 15);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_mass')) == 100);
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
    },
    scenario_collision_shape_type_is_changed: async page => {
        await EXPECT_TRUE(page, () => testing_scene_stat().lineSetsCount != null);
        const lineSets = await page.evaluate(() => testing_scene_stat().lineSetsCount) + 1;
        await ACTION(page, 'button_node_new');
        await ACTION(page, 'new_node_31');
        await ACTION(page, 'node_resource_list', 'collision/test_polygon_xz');
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
        await ACTION(page, 'button_resource_edit');
        await EXPECT_VISIBLE(page, 'collision_edit_0_obstacle');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 6);
        await ACTION(page, 'inspect_collision_shape_type', '1');
        await EXPECT_VISIBLE(page, 'collision_edit_0_actor');
        await EXPECT_HIDDEN(page, 'collision_edit_0_obstacle');
        await EXPECT_TRUE(page, () => document.getElementById('inspect_collision_shape_pointlist').options.length == 0);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_mass')) == 100);
        await EXPECT_TRUE(page, () => Number(testing_value('inspect_collision_shape_radius')) == 1);
        await EXPECT_TRUE(page, `() => testing_scene_stat().lineSetsCount == ${lineSets}`);
    },
};
