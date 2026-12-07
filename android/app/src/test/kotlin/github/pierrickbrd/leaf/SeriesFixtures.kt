package github.pierrickbrd.leaf

/** What a server says of a series of three volumes with its sagas and its orders, for the two tests of the page of a series. */
object SeriesFixtures {
    fun info(medium: String = "bd", summary: String = "Un détective, des chats.") =
        """{"id":"s1","workId":"w1","name":"Blacksad","universe":"U","universeId":"U","authors":["Díaz Canales"],"artists":["Guarnido"],"medium":"$medium",
            "status":"ONGOING","publisher":"Dargaud","language":"fr","summary":"$summary","genres":["Polar"],"readingDirection":"LEFT_TO_RIGHT",
            "entryCount":3,"readEntries":1,"ownedVolumes":3}"""

    val entries = """[
        {"id":"e1","type":"VOLUME","number":1,"title":"Quelque part entre les ombres","pageCount":40,"publishedOn":"2000-11-01"},
        {"id":"e2","type":"VOLUME","number":2,"title":"Arctic-Nation","pageCount":40,"publishedOn":"2003-01-01","isbn":"9782070360024","summary":"Un conflit.","authors":["A"],"artists":["B"],"borrowedCover":true},
        {"id":"e3","type":"VOLUME","number":3,"pageCount":48}]"""
    val arcs = """[
        {"id":"a1","name":"Cycle un","unit":"VOLUME","from":1,"to":3,"position":0},
        {"id":"a2","name":"Partie deux","unit":"VOLUME","from":2,"to":3,"position":0,"parentId":"a1"}]"""
    val marks = """[{"entryId":"e1","page":40,"pageCount":40,"finished":true},{"entryId":"e2","page":10,"pageCount":40,"finished":false}]"""
    fun items(vararg rows: String) = """{"items":[${rows.joinToString(",")}],"total":${rows.size},"page":0,"size":50}"""
    val edition = """{"id":"s2","workId":"w1","name":"Blacksad Intégrale","entryCount":1,"edition":"deluxe"}"""
    val other = """{"id":"s3","workId":"w9","name":"Autre série","entryCount":4,"authors":["Moi"]}"""
    val orders = """[
        {"id":"o1","name":"Chronologique","default":true,"steps":[
            {"workId":"w1","work":"Blacksad","unit":"VOLUME","seriesId":"s1","from":1,"to":3},{"workId":"w9","work":"Autre série","seriesId":"s3"}]},
        {"id":"o2","name":"Publication","steps":[{"workId":"w1","work":"Blacksad","seriesId":"s1"}]}]"""
}
