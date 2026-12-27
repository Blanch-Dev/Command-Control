package main

import (
	"bufio"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"os"
	"time"
)

// Getting the response of the client
func handleReading(connection net.Conn, reader *bufio.Reader, out chan<- error) {
	// Setup the timeout, we give 10 Seconds extra for the client to respond, normal client sould respond every 10 Seconds
	connection.SetDeadline(time.Now().Add(20 * time.Second))
	for {
		// How many bytes is the message
		buf := make([]byte, 4)
		_, err := io.ReadFull(reader, buf)
		if err != nil {
			out <- err
			return
		}

		// We use big endian for how to read the message
		lenght := binary.BigEndian.Uint32(buf)

		// crude data
		data := make([]byte, lenght)
		_, err = io.ReadFull(reader, data)
		if err != nil {
			out <- err
			return
		}

		// Response Type:
		// R - Normal response
		// E - Error
		// K - Keep alive
		// take the response type
		typeOfResponse := data[0]

		// if is just a keep alive (K) we dont show it just restart the SetDeadline
		if typeOfResponse == 'K' {
			connection.SetDeadline(time.Now().Add(20 * time.Second))
			continue
		}

		// Delete the response char
		data = data[1:]

		// Show the output
		fmt.Println(string(data[:]))
	}
}

// Write the command we want the client to execute
func handleWritting(connection net.Conn, agent Agent, out chan<- error) {
	for {
		// We are sending a Command for now always
		command := "C"
		userInput, err := bufio.NewReader(os.Stdin).ReadString('\n')

		// Add the input
		command += userInput

		// For now we dont do anything with this
		// MessageType:
		// A - Start connection
		// C - Normal command
		// D - Stop connection
		newCommand := command

		// We add first the length of the message
		buf := uint32(len([]byte(newCommand)))
		lengthBuf := make([]byte, 4)

		// We send big endian Style
		binary.BigEndian.PutUint32(lengthBuf, buf)

		// We send the lentgh of buffer
		_, err = connection.Write(lengthBuf)
		if err != nil {
			out <- err
			return
		}

		// We send the message
		_, err = connection.Write([]byte(newCommand))
		if err != nil {
			out <- err
			return
		}
	}
}

// Just the connection
func handleConnection(conn net.Conn, agentNumber int) {
	defer conn.Close()

	// Thing to make the thread dont die
	ch := make(chan error, 2)
	newAgent := Agent{agentNumber, true, conn.RemoteAddr().String()}
	saveLog(newAgent)
	reader := bufio.NewReader(conn)

	// start the threads to Read and Write
	go handleReading(conn, reader, ch)
	go handleWritting(conn, newAgent, ch)
	err := <-ch
	if err != nil {
		fmt.Println("Error during the reading/writting")
	}
}
