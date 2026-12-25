package io.github.pablocpas.opencmr2

import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class SceneryPackTest {
    @get:Rule val folder = TemporaryFolder()

    @Test
    fun parseManifestCountsValidEntries() {
        val manifest = folder.newFile("manifest.tsv")
        manifest.writeText(
            "tree\tfin01hi.bfl\ttree01.dds\ttrees/a.obj\t\t5\n" +
            "spectator\tfin01hi.bfl\tspec.tga\tspec/a.tga\ta1.tga,a2.tga\t10\n" +
            "bush\tignored.kind\tbad\tbad\tbad\tbad\n" +
            "tree\tmissing-columns\n" +
            "\n",
        )
        assertEquals(2, SceneryPack.parseManifest(manifest))
    }

    @Test
    fun parseManifestMissingFileIsZero() {
        assertEquals(0, SceneryPack.parseManifest(File(folder.root, "absent.tsv")))
    }

    @Test
    fun manifestReferencesFlagEscapesOnly() {
        val manifest = folder.newFile("manifest.tsv")
        manifest.writeText(
            "tree\tfin01hi.bfl\ttree01.dds\ttrees/a.obj\t\t5\n" +
            "spectator\tfin01hi.bfl\tspec.tga\tspec/a.tga\ta1.tga,a2.tga\t10\n" +
            "spectator\tfin01hi.bfl\tspec.tga\t../escape.tga\ta.tga\t10\n" +
            "spectator\tfin01hi.bfl\tspec.tga\tspec/a.tga\t/abs.tga\t10\n" +
            "spectator\tfin01hi.bfl\tspec.tga\tspec/a.tga\tC:\\win.tga\t10\n",
        )
        assertEquals(listOf("../escape.tga", "/abs.tga", "C:\\win.tga"),
            SceneryPack.manifestReferences(manifest).sorted())
    }

    @Test
    fun manifestReferencesFlagNestedDotDot() {
        val manifest = folder.newFile("manifest.tsv")
        manifest.writeText(
            "tree\tfin01hi.bfl\ttree01.dds\ttrees/a.obj\t\t5\n" +
            "tree\tfin01hi.bfl\ttree01.dds\ttrees/../../escape.obj\t\t5\n" +
            "tree\tfin01hi.bfl\ttree01.dds\ttrees/./a.obj\t\t5\n",
        )
        assertEquals(listOf("trees/../../escape.obj", "trees/./a.obj"),
            SceneryPack.manifestReferences(manifest).sorted())
    }

    // The same text as in tests/prepared_packs.cpp, where the game writes it.
    private val list = "OPENCMR2-PACKS-1\noption\tvideo.tree_wind\t1\n" +
        "file\t41\t6bf56579208c52b7ffbf9ccf0c3456d08c810f48c9d5daeccbdb938cc4c9bf20\tscenery/manifest.tsv\n" +
        "file\t6\t3772490f916f9552aaf44abb1c0046039eaa558e619f9d8ad48ac9c9af5e49b8\tscenery/trees/a.obj\n" +
        "sha256\tfaa4e288caeb03927bc79b99c52c29a85871d08224c090ae844b28cdb37e5afe\n"

    private fun signed(body: String) = body + "sha256\t" + SceneryPack.sha256(body.toByteArray()) + "\n"

    @Test
    fun parsePacksReadsTheListTheGameWrites() {
        val files = SceneryPack.parsePacks(list)!!
        assertEquals(setOf("scenery/manifest.tsv", "scenery/trees/a.obj"), files.keys)
        assertEquals(SceneryPack.Listed(6, SceneryPack.sha256("a tree".toByteArray())), files["scenery/trees/a.obj"])
    }

    @Test
    fun parsePacksRefusesDamageAndOtherVersions() {
        assertNull(SceneryPack.parsePacks(""))
        assertNull(SceneryPack.parsePacks(list.dropLast(30)))
        assertNull(SceneryPack.parsePacks(list.replace("\t6\t", "\t7\t")))
        val body = list.substringBefore("sha256\t")
        assertEquals(2, SceneryPack.parsePacks(signed(body))!!.size)
        assertNull(SceneryPack.parsePacks(signed(body.replace("PACKS-1", "PACKS-2"))))
        assertNull(SceneryPack.parsePacks(signed(body + "file\tmany\tx\tscenery/b.tga\n")))
    }

    @Test
    fun parsePacksRefusesPathsThatLeaveTheFolder() {
        for (path in listOf("../game/x", "scenery/../../x", "/sdcard/x", "scenery\\x", "C:x")) {
            val bad = signed(list.substringBefore("sha256\t") + "file\t1\tx\t$path\n")
            try {
                SceneryPack.parsePacks(bad)
                throw AssertionError("accepted $path")
            } catch (e: SceneryPack.ImportException.Unsafe) {
                assertEquals(path, e.reference)
            }
        }
    }

    @Test
    fun symlinksBelowFindsLinksOnly() {
        val pack = folder.newFolder("pack")
        File(pack, "real.tga").writeText("x")
        java.nio.file.Files.createSymbolicLink(File(pack, "link.tga").toPath(), File("/etc/hostname").toPath())
        assertEquals(listOf("link.tga"), SceneryPack.symlinksBelow(pack))
    }

    @Test
    fun swapInRestoresInstalledPackWhenMoveFails() {
        val target = folder.newFolder("scenery")
        File(target, "manifest.tsv").writeText("tree\told\told\told.obj\t\t5\n")
        val missing = File(folder.root, "does-not-exist")
        try {
            SceneryPack.swapIn(missing, target)
            throw AssertionError("swapIn should have failed")
        } catch (_: java.io.IOException) {
            // expected
        }
        assertEquals("tree\told\told\told.obj\t\t5\n", File(target, "manifest.tsv").readText())
    }

    @Test
    fun swapInReplacesInstalledPack() {
        val target = folder.newFolder("scenery")
        File(target, "old.txt").writeText("old")
        val incoming = folder.newFolder("incoming")
        File(incoming, "manifest.tsv").writeText("tree\tnew\tnew\tnew.obj\t\t5\n")
        SceneryPack.swapIn(incoming, target)
        assertEquals("tree\tnew\tnew\tnew.obj\t\t5\n", File(target, "manifest.tsv").readText())
        assertEquals(false, File(target, "old.txt").exists())
        assertEquals(false, incoming.exists())
    }
}
