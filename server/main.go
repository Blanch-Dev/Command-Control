package main

import (
	"encoding/json"
	"fmt"
	"net"
	"os"
	"sync"
)

// Mutex if 2 clients enter at the same time
type SafeFile struct {
	mu   sync.Mutex
	path string
}

var port = "2121"
var logFile = &SafeFile{}

// Style of struct to send the client
type Command struct {
	MessageType int8
	Command     string
}

// Data saved for each agent
type Agent struct {
	Id      int
	IsAlive bool
	Addr    string
}

// Use to save the connection of agents
func saveLog(agent Agent) {
	// The lock to see the logFile path
	logFile.mu.Lock()
	// Unlock for the next file, before the file.Close() because defer is a LIFO
	defer logFile.mu.Unlock()
	file, err := os.OpenFile(logFile.path, os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0600)
	if err != nil {
		fmt.Println("There was an error with the log file")
		return
	}
	// close the file when finish
	defer file.Close()
	encoder := json.NewEncoder(file)
	err = encoder.Encode(agent)
	if err != nil {
		fmt.Println("There was an error with the log file")
	}
}

func main() {
	// Agent variables not important now
	agentNumber := 0
	logFile.path = "agents.json"

	// Start TCP Server
	listener, err := net.Listen("tcp", ":"+port)
	if err != nil {
		fmt.Println("Error on the listener, port: ", err)
		return
	}

	defer listener.Close()
	fmt.Println("Server listening in " + port)

	// Listen loop
	for {
		conn, err := listener.Accept()
		if err != nil {
			fmt.Println("Error on the connection")
			return
		}

		// Start it as a thread so we can have more than 1 client same time
		go handleConnection(conn, agentNumber)
		agentNumber++
	}
}
